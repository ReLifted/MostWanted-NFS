#!/usr/bin/env python3
"""Build an edition-specific source tree outside Git for the Windows Vulkan port.

EU, USA, and JPN use the verified piecewise shift tables below (confirmed
against their respective default.xex images). ES, FR, DE and IT share the ES
address layout. USA and JPN also accept an optional --address-table override.
"""

from __future__ import annotations

import argparse
import hashlib
import json
import os
import pathlib
import re
import shutil
import stat
import struct
import subprocess
import sys

# Verified piecewise ES -> EU virtual address map (confirmed against EU default.xex):
#   .rdata:    [0x82000600, 0x82080000) -> +0x00
#              [0x82080000, 0x820B2000) -> +0x10
#   .text:     [0x820E0000, 0x82250000) -> +0x00
#              [0x82250000, 0x823AF000) -> +0x10
#              [0x823AF000, 0x82540000) -> +0x28
#              [0x82540000, 0x82631000) -> +0x48
#              [0x82631000, 0x828AB400) -> +0x50
#   .embsec_*: [0x828AB400, 0x828D0000) -> +0x00
#   .data:     [0x828D0000, 0x82CD0000) -> +0x00
NON_ADDRESS_SENTINELS = {
    0x82000000, 0x82040000, 0x82050000, 0x82060000,
    0x82900000, 0x82A01234, 0x82A05678, 0x82A30000, 0x82A40000,
}

PAT_ADDR = re.compile(r"(?<![0-9A-Fa-f])(82[0-9A-Fa-f]{6})(?![0-9A-Fa-f])")
PAT_SPLIT = re.compile(r"(sub_)(82[0-9A-Fa-f]{2})(\s*,\s*)([0-9A-Fa-f]{4})(?![0-9A-Fa-f])")
BINARY_HEADERS = ("_spirv.h", "_ps.h", "_vs.h")

# Proven multi-thunk gaps from app/huecos.toml (ES start, count, step=8)
PROVEN_SPLIT_GAPS_ES = [
    (0x8212F610, 0x8212F6B8),  # 176-byte thunk table (+0x00 in EU)
    (0x823EB7F0, 0x823EB820),  # 56-byte thunk table  (+0x28 in EU)
    (0x824B1600, 0x824B16C0),  # 200-byte thunk table (+0x28 in EU)
]


def _rm_readonly(func, path, _exc):
    os.chmod(path, stat.S_IWRITE)
    func(path)


def map_es_to_eu(va: int) -> int:
    if va in NON_ADDRESS_SENTINELS:
        return va
    if 0x82000600 <= va < 0x82080000:
        return va
    if 0x82080000 <= va < 0x820B2000:
        return va + 0x10
    if 0x820E0000 <= va < 0x82250000:
        return va
    if 0x82250000 <= va < 0x823AF000:
        return va + 0x10
    if 0x823AF000 <= va < 0x82540000:
        return va + 0x28
    if 0x82540000 <= va < 0x82631000:
        return va + 0x48
    if 0x82631000 <= va < 0x828AB400:
        return va + 0x50
    return va


_USA_PAREJAS_CACHE: dict[int, int] | None = None


def _usa_parejas() -> dict[int, int]:
    global _USA_PAREJAS_CACHE
    if _USA_PAREJAS_CACHE is None:
        fixes = pathlib.Path(__file__).parents[1] / "editions" / "usa" / "parejas_corregidas.json"
        corrections = json.loads(fixes.read_text(encoding="utf-8"))
        out: dict[int, int] = {}
        for group in ("parejas", "huecos"):
            out.update({int(k, 16): int(v, 16) for k, v in corrections.get(group, {}).items()})
        _USA_PAREJAS_CACHE = out
    return _USA_PAREJAS_CACHE


# Verified piecewise ES -> USA virtual address map (confirmed against USA default.xex):
#   .rdata:    [0x82000600, 0x82080000) -> +0x00
#              [0x82080000, 0x820A0000) -> -0xD0
#              [0x820A0000, 0x820B2000) -> -0xC0
#   .text:     piecewise shifts below + tools/editions/usa/parejas_corregidas.json
#   .no_bbt / .embsec_*: [0x828AB400, 0x828D0000) -> -0x200
#   .data:     [0x828D0000, 0x82CD0000) -> +0x00
def map_es_to_usa(va: int) -> int:
    if va in NON_ADDRESS_SENTINELS:
        return va
    parejas = _usa_parejas()
    if va in parejas:
        return parejas[va]
    # .rdata
    if 0x82000600 <= va < 0x82080000:
        return va
    if 0x82080000 <= va < 0x820A0000:
        return va - 0xD0
    if 0x820A0000 <= va < 0x820B2000:
        return va - 0xC0
    # .text
    if 0x820E0000 <= va < 0x82250000:
        return va
    if 0x82250000 <= va < 0x822594A0:
        return va + 0x10
    if 0x822594A0 <= va < 0x82259520:
        return va + 0x14
    if 0x82259520 <= va < 0x8225B560:
        return va + 0x18
    if 0x8225B560 <= va < 0x822B8000:
        return va - 0x18
    if 0x822B8000 <= va < 0x822B8200:
        return va - 0xA4
    if 0x822B8200 <= va < 0x822B86A0:
        return va - 0x28
    if 0x822B86A0 <= va < 0x822E5820:
        return va - 0x8
    if 0x822E5820 <= va < 0x823AF000:
        return va + 0x28
    if 0x823AF000 <= va < 0x823B5760:
        return va - 0x160
    if 0x823B5760 <= va < 0x823B5A20:
        return va - 0x178
    if 0x823B5A20 <= va < 0x824D9D40:
        return va - 0x168
    if 0x824D9D40 <= va < 0x824DC000:
        return va - 0x170
    if 0x824DC000 <= va < 0x824DCC50:
        return va - 0x1BC
    if 0x824DCC50 <= va < 0x8253C860:
        return va - 0x1B8
    if 0x8253C860 <= va < 0x82540000:
        return va - 0x1D0
    if 0x82540000 <= va < 0x8254D480:
        return va - 0x1B0
    if 0x8254D480 <= va < 0x8254D9E0:
        return va - 0x1C8
    if 0x8254D9E0 <= va < 0x82631000:
        return va - 0x1F8
    if 0x82631000 <= va < 0x828AB400:
        return va - 0x1F0
    # .no_bbt + .embsec_*
    if 0x828AB400 <= va < 0x828D0000:
        return va - 0x200
    # .data + rest
    return va


_JPN_PAREJAS_CACHE: dict[int, int] | None = None


def _jpn_parejas() -> dict[int, int]:
    global _JPN_PAREJAS_CACHE
    if _JPN_PAREJAS_CACHE is None:
        fixes = pathlib.Path(__file__).parents[1] / "editions" / "jpn" / "parejas_corregidas.json"
        corrections = json.loads(fixes.read_text(encoding="utf-8"))
        out: dict[int, int] = {}
        for group in ("parejas", "huecos"):
            out.update({int(k, 16): int(v, 16) for k, v in corrections.get(group, {}).items()})
        _JPN_PAREJAS_CACHE = out
    return _JPN_PAREJAS_CACHE


# Verified piecewise ES -> JPN virtual address map (confirmed against Japan default.xex):
#   .rdata:    piecewise shifts below
#   .text:     piecewise shifts below + tools/editions/jpn/parejas_corregidas.json
#   .no_bbt / .embsec_*: [0x828AB400, 0x828D0000) -> -0x200
#   .data:     grows by +0x5A0 bytes in JPN (piecewise shifts below)
def map_es_to_jpn(va: int) -> int:
    if va in NON_ADDRESS_SENTINELS:
        return va
    parejas = _jpn_parejas()
    if va in parejas:
        return parejas[va]
    # .rdata
    if 0x82000600 <= va < 0x82077D00:
        return va
    if 0x82077D00 <= va < 0x82078000:
        return va - 0x1C
    if 0x82078000 <= va < 0x8207A8C0:
        return va - 0x18
    if 0x8207A8C0 <= va < 0x8207B600:
        return va - 0x20
    if 0x8207B600 <= va < 0x8207BE20:
        return va + 0x44
    if 0x8207BE20 <= va < 0x82080000:
        return va + 0x48
    if 0x82080000 <= va < 0x82080180:
        return va + 0x58
    if 0x82080180 <= va < 0x82086F00:
        return va + 0x60
    if 0x82086F00 <= va < 0x82089AA0:
        return va - 0x50
    if 0x82089AA0 <= va < 0x820B2000:
        return va - 0x70
    # .text
    if 0x820E0000 <= va < 0x82233200:
        return va
    if 0x82233200 <= va < 0x82237550:
        return va + 0x8
    if 0x82237550 <= va < 0x822378F0:
        return va + 0x28
    if 0x822378F0 <= va < 0x8224DF00:
        return va + 0x40
    if 0x8224DF00 <= va < 0x82250000:
        return va + 0x70
    if 0x82250000 <= va < 0x82259500:
        return va + 0x80
    if 0x82259500 <= va < 0x82268000:
        return va + 0x78
    if 0x82268000 <= va < 0x82268B70:
        return va - 0x1A4
    if 0x82268B70 <= va < 0x822AE0C0:
        return va - 0x1A0
    if 0x822AE0C0 <= va < 0x822B8000:
        return va - 0x198
    if 0x822B8000 <= va < 0x822BCE50:
        return va - 0x1A8
    if 0x822BCE50 <= va < 0x822D35C0:
        return va - 0x1A0
    if 0x822D35C0 <= va < 0x822E5820:
        return va - 0x198
    if 0x822E5820 <= va < 0x8230B0A0:
        return va - 0x168
    if 0x8230B0A0 <= va < 0x823AF000:
        return va - 0x160
    if 0x823AF000 <= va < 0x823AF1C0:
        return va - 0x150
    if 0x823AF1C0 <= va < 0x823B5A20:
        return va - 0x2F0
    if 0x823B5A20 <= va < 0x823B7D80:
        return va - 0x2E0
    if 0x823B7D80 <= va < 0x8245F000:
        return va - 0x2E8
    if 0x8245F000 <= va < 0x824D9D40:
        return va - 0xB8
    if 0x824D9D40 <= va < 0x824DC000:
        return va - 0xC0
    if 0x824DC000 <= va < 0x8253C860:
        return va - 0x108
    if 0x8253C860 <= va < 0x8254BA50:
        return va - 0x120
    if 0x8254BA50 <= va < 0x8254D480:
        return va - 0x118
    if 0x8254D480 <= va < 0x82572000:
        return va - 0x160
    if 0x82572000 <= va < 0x8257E000:
        return va - 0x148
    if 0x8257E000 <= va < 0x8262F2E8:
        return va - 0x130
    if 0x8262F2E8 <= va < 0x82631000:
        return va - 0x138
    if 0x82631000 <= va < 0x828AB400:
        return va - 0x130
    # .no_bbt + .embsec_*
    if 0x828AB400 <= va < 0x828D0000:
        return va - 0x200
    # .data
    if 0x828D0000 <= va < 0x828FD200:
        return va
    if 0x828FD200 <= va < 0x8290DEA0:
        return va + 0x190
    if 0x8290DEA0 <= va < 0x82918200:
        return va + 0x1A0
    if 0x82918200 <= va < 0x82A2CD40:
        return va + 0x5A0
    if 0x82A2CD40 <= va < 0x82A2DA40:
        return va + 0x5A4
    if 0x82A2DA40 <= va < 0x82C8D000:
        return va + 0x5A0
    return va


def section_name(va: int) -> str:
    if va < 0x820E0000:
        return ".rdata"
    if va < 0x828AB400:
        return ".text"
    if va < 0x828D0000:
        return ".embsec"
    return ".data"


def extract_xex_from_source(source: pathlib.Path, dst_xex: pathlib.Path) -> None:
    dst_xex.parent.mkdir(parents=True, exist_ok=True)
    if source.is_dir():
        shutil.copy2(source / "default.xex", dst_xex)
        return
    with source.open("rb") as f:
        part = None
        for cand in (0xFD90000, 0x0, 0x2080000, 0x18300000):
            f.seek(cand + 32 * 2048)
            sec = f.read(2048)
            if len(sec) == 2048 and sec[:20] == b"MICROSOFT*XBOX*MEDIA":
                part = cand
                rsec, rlen = struct.unpack_from("<II", sec, 20)
                break
        if part is None:
            raise RuntimeError("No Xbox 360 XDFS partition found in ISO.")
        f.seek(part + rsec * 2048)
        buf = f.read(rlen)
        stack, seen = [0], set()
        while stack:
            pos = stack.pop()
            if pos in seen or pos + 14 > len(buf):
                continue
            seen.add(pos)
            l, r, s, sz, _attr, nl = struct.unpack_from("<HHIIBB", buf, pos)
            name = buf[pos + 14:pos + 14 + nl].decode("ascii", "replace")
            if name.lower() == "default.xex":
                f.seek(part + s * 2048)
                dst_xex.write_bytes(f.read(sz))
                return
            if l and l != 0xFFFF:
                stack.append(l * 4)
            if r and r != 0xFFFF:
                stack.append(r * 4)
    raise RuntimeError("default.xex not found in ISO.")


def edition_mapper(edition: str, table: pathlib.Path | None = None):
    if edition == "eu":
        return map_es_to_eu
    if edition in {"es", "de", "fr", "it"}:
        return lambda address: address
    if edition == "usa" and not table:
        return map_es_to_usa
    if edition == "jpn" and not table:
        return map_es_to_jpn
    if edition not in {"usa", "jpn"} or not table:
        raise ValueError(f"Unsupported edition '{edition}'")
    verified = {}
    for line in table.read_text(encoding="utf-8-sig").splitlines()[1:]:
        if not line.strip():
            continue
        old, _, new, status = line.split("\t")
        if new != "-" and status.startswith(("exacta", "misma direccion", "constante", "referencias")):
            verified[int(old, 16)] = int(new, 16)
    verified.update(_usa_parejas() if edition == "usa" else _jpn_parejas())

    def lookup(address: int) -> int:
        if address in NON_ADDRESS_SENTINELS:
            return address
        if address not in verified:
            raise ValueError(f"No verified ES -> {edition.upper()} translation for 0x{address:08X}")
        return verified[address]

    return lookup


def translate_text(text: str, recorded: dict[int, int], mapper=map_es_to_eu) -> str:
    def repl_split(m: re.Match) -> str:
        full_hex = m.group(2) + m.group(4)
        es_va = int(full_hex, 16)
        eu_va = mapper(es_va)
        recorded[es_va] = eu_va
        h = f"{eu_va:08x}" if full_hex.islower() else f"{eu_va:08X}"
        return f"{m.group(1)}{h[:4]}{m.group(3)}{h[4:]}"

    text = PAT_SPLIT.sub(repl_split, text)

    def repl_addr(m: re.Match) -> str:
        raw = m.group(1)
        es_va = int(raw, 16)
        eu_va = mapper(es_va)
        recorded[es_va] = eu_va
        if raw.islower():
            return f"{eu_va:08x}"
        return f"{eu_va:08X}"

    return PAT_ADDR.sub(repl_addr, text)


def run_cmd(cmd: list[str], cwd: pathlib.Path, log_path: pathlib.Path | None = None) -> str:
    proc = subprocess.run(cmd, cwd=str(cwd), capture_output=True, text=True)
    out = (proc.stdout or "") + (proc.stderr or "")
    if log_path:
        log_path.write_text(out, encoding="utf-8", errors="replace")
    if proc.returncode != 0:
        tail = "\n".join(out.splitlines()[-40:])
        raise RuntimeError(f"Command failed ({proc.returncode}): {' '.join(cmd)}\n{tail}")
    return out


def generate_rexglue_cmake(rexglue: pathlib.Path, worktree: pathlib.Path) -> None:
    tmp_init = worktree / "_tmp_init"
    if tmp_init.exists():
        shutil.rmtree(tmp_init, onerror=_rm_readonly)
    tmp_init.mkdir(parents=True)
    xex = worktree / "assets" / "game_root" / "default.xex"
    run_cmd([
        str(rexglue), "init",
        "--project-name", "nfsmw",
        "--xex-path", str(xex),
        "--game-root", str(xex.parent),
        "--project-root", str(tmp_init),
        "--force",
    ], cwd=worktree)
    src_cmake = tmp_init / "generated" / "rexglue.cmake"
    if not src_cmake.is_file():
        # Check alternate location
        cands = list(tmp_init.rglob("rexglue.cmake"))
        if not cands:
            raise RuntimeError("rexglue init did not generate rexglue.cmake")
        src_cmake = cands[0]
    dst_cmake = worktree / "app" / "generated" / "rexglue.cmake"
    dst_cmake.parent.mkdir(parents=True, exist_ok=True)
    shutil.copy2(src_cmake, dst_cmake)
    shutil.rmtree(tmp_init, onerror=_rm_readonly)
    print(f"[prepare_eu] Generated {dst_cmake} via rexglue init.")


def build_eu_huecos(
    app_dir: pathlib.Path,
    repo_root: pathlib.Path,
    overrides_eu_addrs: set[int],
    min_gap: int = 8,
    extra_excludes: set[int] | None = None,
) -> tuple[pathlib.Path, set[int]]:
    gen_dir = app_dir / "generated" / "default"
    part = json.loads((gen_dir / "codegen.partition.json").read_text(encoding="utf-8"))
    starts = sorted(int(k, 16) for k in part["assignments"])

    # Count instructions per generated function (same logic as tools/find_gaps.py)
    re_func = re.compile(r"^DEFINE_REX_FUNC\((?:sub_)?([0-9A-Fa-f]{8})\)")
    sizes: dict[int, int] = {}
    for cpp in sorted(gen_dir.glob("*.cpp")):
        cur = None
        cnt = 0
        with cpp.open("r", encoding="utf-8", errors="replace") as fh:
            for line in fh:
                if line.startswith("DEFINE_REX_FUNC("):
                    m = re_func.match(line)
                    if m:
                        cur = int(m.group(1), 16)
                        cnt = 0
                elif cur is not None:
                    if line.startswith("\t// "):
                        cnt += 1
                    elif line.startswith("}"):
                        sizes[cur] = cnt
                        cur = None

    # Map upstream gaps_exclude.txt to EU
    excluded: set[int] = set(extra_excludes or set())
    excl_file = repo_root / "tools" / "gaps_exclude.txt"
    if excl_file.is_file():
        for line in excl_file.read_text(encoding="utf-8").splitlines():
            line = line.split("#", 1)[0].strip()
            if line:
                excluded.add(map_es_to_eu(int(line, 16)))

    entries: dict[int, str] = {}
    for i in range(len(starts) - 1):
        a = starts[i]
        b = starts[i + 1]
        n = sizes.get(a)
        if not n:
            continue
        end = a + 4 * n
        gap = b - end
        if gap >= min_gap and end not in excluded and end not in overrides_eu_addrs:
            entries[end] = f"# {gap} bytes, after 0x{a:08X}"

    # Add proven multi-thunk splits (mapped to EU)
    for es_lo, es_hi in PROVEN_SPLIT_GAPS_ES:
        eu_lo, eu_hi = map_es_to_eu(es_lo), map_es_to_eu(es_hi)
        for addr in range(eu_lo, eu_hi + 1, 8):
            if addr not in excluded and addr not in overrides_eu_addrs and addr not in sizes:
                entries.setdefault(addr, "# split multi-thunk gap")

    huecos_path = app_dir / "huecos.toml"
    lines = [
        "# Auto-generated native EU gap declarations for ReLifted MostWanted-NFS",
        "[functions]",
        "",
    ]
    for addr in sorted(entries):
        lines.append(f'"0x{addr:08X}" = {{ }}   {entries[addr]}')
    lines.append("")
    huecos_path.write_text("\n".join(lines), encoding="utf-8")
    return huecos_path, set(entries.keys())


def apply_share_registers(app_dir: pathlib.Path, share_addrs: set[int]) -> int:
    """Marks EU addresses with `share_registers = true` in huecos.toml or overrides.toml."""
    added = 0
    huecos_path = app_dir / "huecos.toml"
    overrides_path = app_dir / "overrides.toml"

    h_text = huecos_path.read_text(encoding="utf-8")
    o_text = overrides_path.read_text(encoding="utf-8")

    missing_from_both: list[int] = []
    for addr in sorted(share_addrs):
        key = f'"0x{addr:08X}"'
        pat = re.compile(rf'^({re.escape(key)}\s*=\s*)\{{\s*\}}', re.M)
        if re.search(rf'^{re.escape(key)}\s*=\s*\{{[^}}]*share_registers\s*=\s*true', h_text, re.M) or \
           re.search(rf'^{re.escape(key)}\s*=\s*\{{[^}}]*share_registers\s*=\s*true', o_text, re.M):
            continue
        if pat.search(h_text):
            h_text = pat.sub(r'\1{ share_registers = true }', h_text, count=1)
            added += 1
        elif pat.search(o_text):
            o_text = pat.sub(r'\1{ share_registers = true }', o_text, count=1)
            added += 1
        else:
            missing_from_both.append(addr)

    if missing_from_both:
        extra = ["", "# EU chunks detected by scan_uninit_reads.py requiring share_registers"]
        for addr in missing_from_both:
            extra.append(f'"0x{addr:08X}" = {{ share_registers = true }}')
            added += 1
        h_text = h_text.rstrip() + "\n" + "\n".join(extra) + "\n"

    huecos_path.write_text(h_text, encoding="utf-8")
    overrides_path.write_text(o_text, encoding="utf-8")
    return added


def main() -> int:
    parser = argparse.ArgumentParser(description="Prepare a private edition tree and run ReXGlue codegen.")
    parser.add_argument("--repo", required=True, help="Path to MostWanted-NFS repository")
    parser.add_argument("--source", required=True, help="Path to Xbox 360 .iso or extracted folder (read-only)")
    parser.add_argument("--rexglue", required=True, help="Path to compiled rexglue.exe")
    parser.add_argument("--worktree", required=True, help="Private worktree output directory (outside Git)")
    parser.add_argument("--clean", action="store_true", help="Remove existing worktree first")
    parser.add_argument("--edition", choices=("eu","es","fr","de","it","usa","jpn"), default="eu")
    parser.add_argument("--address-table", type=pathlib.Path)
    args = parser.parse_args()

    repo = pathlib.Path(args.repo).resolve()
    source = pathlib.Path(args.source).resolve()
    rexglue = pathlib.Path(args.rexglue).resolve()
    worktree = pathlib.Path(args.worktree).resolve()

    if worktree == repo or worktree in repo.parents or repo in worktree.parents or worktree == source or worktree in source.parents or source in worktree.parents:
        raise SystemExit("Use a private build directory separate from the repository and game source.")
    mapper = edition_mapper(args.edition, args.address_table)
    # 1. Verify copy read-only
    ver_out = run_cmd([
        sys.executable, "-B", "-X", "utf8",
        str(repo / "tools" / "relifted" / "verify_game_copy.py"),
        str(source), "--workspace", str(worktree.parent), "--json",
    ], cwd=repo)
    ver = json.loads(ver_out)
    if ver["xex"]["edition"] != args.edition:
        raise SystemExit(f"Expected {args.edition} copy, got '{ver['xex']['edition']}'")
    print(f"[prepare_eu] Verified ISO read-only: edition={ver['xex']['edition']} entry={ver['xex']['entry_point']}")

    (worktree / "edition.txt").unlink(missing_ok=True)
    if args.clean and worktree.exists():
        shutil.rmtree(worktree, onerror=_rm_readonly)
    worktree.mkdir(parents=True, exist_ok=True)

    # 2. Extract default.xex into private worktree
    xex_dst = worktree / "assets" / "game_root" / "default.xex"
    # Refresh the executable even when reusing an existing worktree.
    extract_xex_from_source(source, xex_dst)
    if hashlib.sha256(xex_dst.read_bytes()).hexdigest() != ver["xex"]["sha256"]:
        raise RuntimeError("The extracted executable does not match the verified copy.")

    # 3. Copy app/ and shaders/ into private worktree
    for sub in ("app", "shaders"):
        dst_sub = worktree / sub
        if dst_sub.exists():
            shutil.rmtree(dst_sub, onerror=_rm_readonly)
        shutil.copytree(repo / sub, dst_sub)

    app_dir = worktree / "app"

    # 4. Generate rexglue.cmake from compiled rexglue.exe
    generate_rexglue_cmake(rexglue, worktree)

    # 5. Translate all ES addresses in app/src, overrides.toml, orden_funciones.ld
    recorded: dict[int, int] = {}
    for p in sorted((app_dir / "src").rglob("*")):
        if not p.is_file() or p.suffix not in (".cpp", ".h", ".c", ".inl"):
            continue
        if p.name.endswith(BINARY_HEADERS):
            continue
        orig = p.read_text(encoding="utf-8", errors="replace")
        new = translate_text(orig, recorded, mapper)
        if new != orig:
            p.write_text(new, encoding="utf-8", newline="\n")

    for fname in ("overrides.toml", "huecos.toml", "orden_funciones.ld"):
        fp = app_dir / fname
        orig = fp.read_text(encoding="utf-8")
        fp.write_text(translate_text(orig, recorded, mapper), encoding="utf-8", newline="\n")

    # Ensure literal_guards.py target addresses are also in tabla.tsv
    for es_va in (
        0x82448E80, 0x8259B9B8, 0x8259C150, 0x8259BDC0,
        0x82452690, 0x8258D968, 0x8258DA60,
        0x8244ED58, 0x826992F0, 0x82593C50, 0x8244EDF8,
        0x82452730, 0x8244EA48, 0x82453E20, 0x82453D60,
        0x82454B50,
    ):
        recorded[es_va] = mapper(es_va)

    tabla_lines = ["pal\tseccion\totra\testado"]
    for es_va in sorted(recorded):
        tabla_lines.append(f"0x{es_va:08X}\t{section_name(es_va)}\t0x{recorded[es_va]:08X}\texacta")
    (app_dir / "tabla.tsv").write_text("\n".join(tabla_lines) + "\n", encoding="utf-8")
    print(f"[prepare_eu] Translated {len(recorded)} unique ES->{args.edition} addresses and wrote tabla.tsv.")

    # 6. Run rexglue codegen with curated translated overrides.toml + huecos.toml;
    #    prune any padding/data/import entry flagged by rexglue and converge.
    huecos_path = app_dir / "huecos.toml"
    for attempt in range(1, 4):
        print(f"[prepare_eu] Running rexglue codegen (attempt {attempt})...")
        log_file = worktree / f"codegen_attempt_{attempt}.log"
        out = run_cmd([str(rexglue), "codegen", "nfsmw_manifest.toml"], cwd=app_dir, log_path=log_file)
        bad_addrs: set[str] = set()
        for rx in (
            r"0x(82[0-9A-Fa-f]{6}).*(?:not in any code region|has no blocks|outranked by import)",
            r"(?:not in any code region|has no blocks|outranked by import).*0x(82[0-9A-Fa-f]{6})",
            r"sub_(82[0-9A-Fa-f]{6}).*(?:not in any code region|has no blocks|outranked by import)",
        ):
            for m in re.findall(rx, out, re.I):
                bad_addrs.add("0x" + m.upper())
        if not bad_addrs:
            break
        print(f"[prepare_eu] Pruning {len(bad_addrs)} non-code/padding EU huecos entry(s): {sorted(bad_addrs)}")
        h_lines = huecos_path.read_text(encoding="utf-8").splitlines()
        kept = [ln for ln in h_lines if not any(ln.upper().startswith(f'"{a}"') for a in bad_addrs)]
        huecos_path.write_text("\n".join(kept) + "\n", encoding="utf-8")

    # Verify zero unresolved bl/b calls
    unres_bl = re.findall(r"Unresolved bl target 0x([0-9A-Fa-f]+)", out)
    unres_b = re.findall(r"Unresolved b target 0x([0-9A-Fa-f]+)", out)
    print(f"[prepare_eu] Codegen check: unresolved bl={len(unres_bl)}, unresolved b={len(unres_b)}")
    if unres_bl or unres_b:
        raise RuntimeError(f"Unresolved direct calls remain: bl={unres_bl[:5]}, b={unres_b[:5]}")

    # 8. Build enganchadas.txt from translated worktree app/src + toml files and run rewrite_direct_calls.py
    eng = set()
    for target_p in [app_dir / "src", app_dir / "overrides.toml", app_dir / "huecos.toml", app_dir / "nfsmw_manifest.toml", app_dir / "CMakeLists.txt"]:
        files = [target_p] if target_p.is_file() else [f for f in target_p.rglob("*") if f.is_file() and f.suffix in (".cpp", ".h", ".c", ".inl")]
        for f in files:
            txt = f.read_text(encoding="utf-8", errors="ignore")
            for m in PAT_ADDR.findall(txt):
                eng.add("sub_" + m.upper())
    eng_path = app_dir / "enganchadas.txt"
    eng_path.write_text("\n".join(sorted(eng)) + "\n", encoding="utf-8")

    print("[prepare_eu] Running rewrite_direct_calls.py...")
    out_ld = run_cmd([
        sys.executable, "-B", "-X", "utf8",
        str(repo / "tools" / "rewrite_direct_calls.py"),
        "--gen", str(app_dir / "generated" / "default"),
        "--enganchadas", str(eng_path),
    ], cwd=worktree)
    print(" ", out_ld.strip())

    # 9. Run literal_guards.py (self-verifies all 5 native-guard copies & 14 callees!)
    print("[prepare_eu] Running literal_guards.py (self-verifying EU native guards)...")
    out_cl = run_cmd([
        sys.executable, "-B", "-X", "utf8",
        str(repo / "tools" / "literal_guards.py"),
        str(app_dir / "generated" / "default"),
        str(app_dir / "src" / "copias_literales"),
        "--tabla", str(app_dir / "tabla.tsv"),
    ], cwd=worktree)
    print(" ", out_cl.strip())

    (worktree / "edition.txt").write_text(args.edition, encoding="ascii")
    print(f"[prepare_eu] {args.edition} generated C++ tree is ready for compilation.")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
