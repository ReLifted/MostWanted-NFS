#!/usr/bin/env python3
"""ReLifted read-only verifier for Xbox 360 NFSMW ISO images and extracted folders.

Verifies:
- XGD2 / XISO partition signature (`MICROSOFT*XBOX*MEDIA`), header & bounds
- Truncated images (checks every required directory entry fits inside file size)
- `default.xex` XEX2 signature, Title ID (`454107D9`), SHA-256 and known edition
- Required data files (`NFS/ZDIR.BIN`, `NFS/ZZDATA0..9.BIN`, `Movies/*.wmv`)
- Free disk space and write permissions on the private workspace directory
- Optional local cache / shader pack compatibility check
- Never writes to or alters the original ISO or source folder
"""

from __future__ import annotations

import argparse
import hashlib
import json
import os
import pathlib
import shutil
import struct
import sys
import tempfile

SECTOR_SIZE = 2048
XDFS_MAGIC = b"MICROSOFT*XBOX*MEDIA"
XGD_OFFSETS = (0xFD90000, 0x0, 0x2080000, 0x18300000)
EXPECTED_TITLE_ID = 0x454107D9

KNOWN_EDITIONS = {
    "aad15fc218d034de3131f746e0b763dd8049a40dd676efc87667fcaf4fc72694": ("es", "PAL (Español)"),
    "229c5ed5dcc67871982000fb923acfd59494f21f30996b25f36b30a8d85c9b7b": ("fr", "PAL (Français)"),
    "23ece29d18724ea28971d52f936964d127148bd2359ff24795da7442b9069bf4": ("de", "PAL (Deutsch)"),
    "acb09332bcafc15e8e21dc15062f1963804a3176fa4db48fea7f6c8afbdff066": ("it", "PAL (Italiano)"),
    "aebdf3c14d1e4e4ed2c130d94bc1a0e97bd6d5bf39bdfdef33c3909c9cc4ba4c": ("usa", "USA"),
    "e2ea2ff11bf84cb30430d824d7bfe699a3acf3e7400d21b9a7c938e3d7a10474": ("eu", "PAL (Europa)"),
    "23af89d49a713ff948af7b9bc06557b06e94e8629adc40a29513ab6f5cafb33d": ("jpn", "Japan"),
}

REQUIRED_NFS_FILES = ["ZDIR.BIN"] + [f"ZZDATA{i}.BIN" for i in range(10)]


class VerifyError(Exception):
    def __init__(self, code: str, message: str):
        super().__init__(message)
        self.code = code
        self.message = message


def parse_xex2_info(xex: bytes) -> dict:
    if len(xex) < 0x100 or xex[:4] != b"XEX2":
        raise VerifyError("INVALID_XEX", "default.xex does not start with XEX2 signature.")
    opt_count = struct.unpack_from(">I", xex, 20)[0]
    title_id = None
    entry_point = None
    image_base = None
    for i in range(opt_count):
        off = 24 + 8 * i
        if off + 8 > len(xex):
            break
        key, val = struct.unpack_from(">II", xex, off)
        if key == 0x00040006 and val + 16 <= len(xex):
            title_id = struct.unpack_from(">I", xex, val + 12)[0]
        elif key == 0x00010100:
            entry_point = val
        elif key == 0x00010201:
            image_base = val
    sha256 = hashlib.sha256(xex).hexdigest()
    ed_code, ed_name = KNOWN_EDITIONS.get(sha256, ("unknown", "Unknown edition"))
    return {
        "size": len(xex),
        "sha256": sha256,
        "title_id": f"{title_id:08X}" if title_id is not None else None,
        "title_match": title_id == EXPECTED_TITLE_ID,
        "edition": ed_code,
        "edition_name": ed_name,
        "entry_point": f"0x{entry_point:08X}" if entry_point is not None else None,
        "image_base": f"0x{image_base:08X}" if image_base is not None else None,
    }


def _xdfs_read(fp, part_offset: int, file_size: int, sector: int, size: int) -> bytes:
    start = part_offset + sector * SECTOR_SIZE
    end = start + size
    if size < 0 or start < 0 or end > file_size:
        raise VerifyError(
            "TRUNCATED_IMAGE",
            f"XDFS read out of bounds (sector={sector}, size={size}, end={end}, file_size={file_size}).",
        )
    fp.seek(start)
    data = fp.read(size)
    if len(data) != size:
        raise VerifyError("TRUNCATED_IMAGE", f"Short read ({len(data)} of {size} bytes).")
    return data


def _xdfs_list_dir(fp, part_offset: int, file_size: int, sector: int, size: int) -> dict[str, tuple[int, int, bool]]:
    if size == 0:
        return {}
    if size > 16 * 1024 * 1024:
        raise VerifyError("CORRUPT_DIRECTORY", f"Unreasonable directory table size: {size}")
    buf = _xdfs_read(fp, part_offset, file_size, sector, size)
    entries: dict[str, tuple[int, int, bool]] = {}
    stack = [0]
    visited: set[int] = set()
    while stack:
        pos = stack.pop()
        if pos in visited or pos + 14 > len(buf):
            continue
        visited.add(pos)
        left, right, ent_sector, ent_size, attr, name_len = struct.unpack_from("<HHIIBB", buf, pos)
        if pos + 14 + name_len > len(buf):
            raise VerifyError("CORRUPT_DIRECTORY", f"Directory entry overflows table at offset {pos}.")
        name = buf[pos + 14:pos + 14 + name_len].decode("ascii", "replace")
        is_dir = bool(attr & 0x10)
        end_byte = part_offset + ent_sector * SECTOR_SIZE + ent_size
        if ent_size > 0 and end_byte > file_size:
            raise VerifyError(
                "TRUNCATED_IMAGE",
                f"Entry '{name}' extends past end of image ({end_byte} > {file_size}).",
            )
        entries[name] = (ent_sector, ent_size, is_dir)
        if left and left != 0xFFFF:
            stack.append(left * 4)
        if right and right != 0xFFFF:
            stack.append(right * 4)
    return entries


def verify_iso(iso_path: pathlib.Path, deep_bounds: bool = True) -> dict:
    file_size = iso_path.stat().st_size
    with iso_path.open("rb") as fp:
        part_offset = None
        for cand in XGD_OFFSETS:
            header_pos = cand + 32 * SECTOR_SIZE
            if header_pos + SECTOR_SIZE > file_size:
                continue
            fp.seek(header_pos)
            sec = fp.read(SECTOR_SIZE)
            if sec[:20] == XDFS_MAGIC and sec[0x7EC:0x800] == XDFS_MAGIC:
                part_offset = cand
                root_sector, root_size = struct.unpack_from("<II", sec, 20)
                break
        if part_offset is None:
            raise VerifyError(
                "INVALID_IMAGE",
                "No valid Xbox 360 XDFS partition (MICROSOFT*XBOX*MEDIA) found in ISO.",
            )

        root = _xdfs_list_dir(fp, part_offset, file_size, root_sector, root_size)
        root_ci = {k.lower(): (k, v) for k, v in root.items()}

        if "default.xex" not in root_ci:
            raise VerifyError("MISSING_XEX", "default.xex not found at XDFS root.")
        _, (xex_sec, xex_len, xex_dir) = root_ci["default.xex"]
        if xex_dir or xex_len == 0:
            raise VerifyError("INVALID_XEX", "default.xex entry is empty or a directory.")
        xex_bytes = _xdfs_read(fp, part_offset, file_size, xex_sec, xex_len)
        xex_info = parse_xex2_info(xex_bytes)

        missing: list[str] = []
        nfs_count = 0
        movie_count = 0
        movie_languages: set[str] = set()

        if "nfs" not in root_ci or not root_ci["nfs"][1][2]:
            missing.append("NFS/")
        else:
            nfs_dir = _xdfs_list_dir(fp, part_offset, file_size, *root_ci["nfs"][1][:2])
            nfs_ci = {k.lower() for k in nfs_dir}
            nfs_count = len(nfs_dir)
            for req in REQUIRED_NFS_FILES:
                if req.lower() not in nfs_ci:
                    missing.append(f"NFS/{req}")
            if deep_bounds:
                # Spot-read first and last 4 KiB of each required file to detect unreadable/sparse truncation
                for name, (sec, sz, is_d) in nfs_dir.items():
                    if not is_d and sz > 0:
                        _xdfs_read(fp, part_offset, file_size, sec, min(4096, sz))
                        tail_off = part_offset + sec * SECTOR_SIZE + max(0, sz - 4096)
                        fp.seek(tail_off)
                        if len(fp.read(min(4096, sz))) != min(4096, sz):
                            raise VerifyError("TRUNCATED_IMAGE", f"Short tail read on NFS/{name}")

        if "movies" not in root_ci or not root_ci["movies"][1][2]:
            missing.append("Movies/")
        else:
            mov_dir = _xdfs_list_dir(fp, part_offset, file_size, *root_ci["movies"][1][:2])
            wmv_names = [k for k in mov_dir if k.lower().endswith(".wmv")]
            movie_count = len(wmv_names)
            if movie_count == 0:
                missing.append("Movies/*.wmv")
            for k in wmv_names:
                stem = k.lower().removesuffix(".wmv")
                for lang in ("english", "spanish", "french", "german", "italian", "polish", "russian", "japanese"):
                    if lang in stem:
                        movie_languages.add(lang)

        return {
            "source_type": "iso",
            "file_size_bytes": file_size,
            "partition_offset": f"0x{part_offset:X}",
            "xex": xex_info,
            "nfs_file_count": nfs_count,
            "movie_count": movie_count,
            "movie_languages": sorted(movie_languages),
            "missing_files": missing,
        }


def verify_folder(folder: pathlib.Path) -> dict:
    xex_path = folder / "default.xex"
    if not xex_path.is_file():
        raise VerifyError("MISSING_XEX", "default.xex not found in extracted folder.")
    xex_info = parse_xex2_info(xex_path.read_bytes())

    missing: list[str] = []
    nfs_dir = folder / "NFS"
    nfs_count = 0
    if not nfs_dir.is_dir():
        missing.append("NFS/")
    else:
        existing = {p.name.lower() for p in nfs_dir.iterdir() if p.is_file()}
        nfs_count = len(existing)
        for req in REQUIRED_NFS_FILES:
            if req.lower() not in existing:
                missing.append(f"NFS/{req}")

    mov_dir = folder / "Movies"
    movie_count = 0
    movie_languages: set[str] = set()
    if not mov_dir.is_dir():
        missing.append("Movies/")
    else:
        wmvs = [p.name for p in mov_dir.iterdir() if p.is_file() and p.suffix.lower() == ".wmv"]
        movie_count = len(wmvs)
        if movie_count == 0:
            missing.append("Movies/*.wmv")
        for k in wmvs:
            stem = k.lower().removesuffix(".wmv")
            for lang in ("english", "spanish", "french", "german", "italian", "polish", "russian", "japanese"):
                if lang in stem:
                    movie_languages.add(lang)

    return {
        "source_type": "folder",
        "xex": xex_info,
        "nfs_file_count": nfs_count,
        "movie_count": movie_count,
        "movie_languages": sorted(movie_languages),
        "missing_files": missing,
    }


def check_workspace(workspace_dir: pathlib.Path, min_free_gib: float) -> dict:
    workspace_dir.mkdir(parents=True, exist_ok=True)
    usage = shutil.disk_usage(workspace_dir)
    free_gib = round(usage.free / (1024 ** 3), 2)
    writable = False
    probe_error = None
    try:
        fd, tmp_name = tempfile.mkstemp(prefix=".relifted-write-probe-", dir=str(workspace_dir))
        os.close(fd)
        os.unlink(tmp_name)
        writable = True
    except OSError as exc:
        probe_error = str(exc)

    return {
        "writable": writable,
        "free_gib": free_gib,
        "min_required_gib": min_free_gib,
        "space_ok": free_gib >= min_free_gib,
        "error": probe_error,
    }


def check_shader_cache(cache_file: pathlib.Path, expected_edition: str) -> dict:
    if not cache_file.exists():
        return {"present": False, "compatible": True, "reason": "No existing shader cache."}
    data = cache_file.read_bytes()
    if len(data) < 16 or data[:8] != b"NFSSPV\x00\x00":
        return {"present": True, "compatible": False, "reason": "Invalid NFSSPV header."}
    expected_name = "nfsmw_shaders.nfsp" if expected_edition == "es" else f"nfsmw_shaders_{expected_edition}.nfsp"
    if cache_file.name.lower() != expected_name.lower():
        return {
            "present": True,
            "compatible": False,
            "reason": f"Cache filename '{cache_file.name}' does not match edition '{expected_edition}'.",
        }
    return {"present": True, "compatible": True, "size_bytes": len(data)}


def main() -> int:
    parser = argparse.ArgumentParser(description="Verify Xbox 360 NFSMW ISO or extracted folder (read-only).")
    parser.add_argument("source", help="Path to .iso image or extracted game folder")
    parser.add_argument("--workspace", help="Private local workspace directory to check free space & permissions")
    parser.add_argument("--min-free-gib", type=float, default=15.0)
    parser.add_argument("--shader-cache", help="Optional path to existing .nfsp shader cache to validate")
    parser.add_argument("--json", action="store_true", help="Print machine-readable JSON summary")
    args = parser.parse_args()

    src = pathlib.Path(args.source)
    status = "OK"
    errors: list[dict] = []
    report: dict = {}

    try:
        if not src.exists():
            raise VerifyError("NOT_FOUND", "Source path does not exist.")
        if src.is_dir():
            report = verify_folder(src)
        elif src.is_file():
            report = verify_iso(src)
        else:
            raise VerifyError("INVALID_SOURCE", "Source is neither a file nor a directory.")

        if not report["xex"]["title_match"]:
            errors.append({"code": "WRONG_TITLE_ID", "message": f"Expected Title ID 454107D9, got {report['xex']['title_id']}."})
        if report["xex"]["edition"] == "unknown":
            errors.append({"code": "UNKNOWN_EDITION", "message": f"Unrecognized default.xex SHA-256: {report['xex']['sha256']}."})
        if report["missing_files"]:
            errors.append({"code": "MISSING_FILES", "message": f"Missing required game files: {report['missing_files']}"})

        if args.workspace:
            ws = check_workspace(pathlib.Path(args.workspace), args.min_free_gib)
            report["workspace"] = ws
            if not ws["writable"]:
                errors.append({"code": "WORKSPACE_NOT_WRITABLE", "message": ws["error"] or "Workspace not writable."})
            if not ws["space_ok"]:
                errors.append({"code": "INSUFFICIENT_SPACE", "message": f"Only {ws['free_gib']} GiB free, need {ws['min_required_gib']} GiB."})

        if args.shader_cache:
            sc = check_shader_cache(pathlib.Path(args.shader_cache), report["xex"]["edition"])
            report["shader_cache"] = sc
            if not sc["compatible"]:
                errors.append({"code": "INCOMPATIBLE_CACHE", "message": sc["reason"]})

    except VerifyError as ve:
        status = "ERROR"
        errors.append({"code": ve.code, "message": ve.message})

    if errors:
        status = "ERROR"
    report["status"] = status
    report["errors"] = errors

    if args.json:
        print(json.dumps(report, indent=2, ensure_ascii=False))
    else:
        print(f"Status: {status}")
        if "xex" in report:
            x = report["xex"]
            print(f"  Edition:     {x['edition']} ({x['edition_name']})")
            print(f"  Title ID:    {x['title_id']} (match={x['title_match']})")
            print(f"  Entry point: {x['entry_point']}  Image base: {x['image_base']}")
            print(f"  NFS files:   {report['nfs_file_count']}  Movies: {report['movie_count']} ({', '.join(report['movie_languages'])})")
        if "workspace" in report:
            w = report["workspace"]
            print(f"  Workspace:   writable={w['writable']} free={w['free_gib']} GiB (min {w['min_required_gib']} GiB)")
        for e in errors:
            print(f"  ERROR [{e['code']}]: {e['message']}")

    return 0 if status == "OK" else 1


if __name__ == "__main__":
    raise SystemExit(main())
