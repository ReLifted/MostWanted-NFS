#!/usr/bin/env python3
"""ReLifted repository hygiene & anti-leak auditor.

Blocks game copies, extracted disc data, generated C++, literal copies, derived
shaders, build artifacts, binaries, archives, saves, dumps, oversized blobs, and
personal paths before commit or push (even if force-added with `git add -f`).

Modes:
  --staged              Check staged entries in the Git index (pre-commit).
  --push-refs           Read pre-push ref lines from stdin and audit all new
                        commits/blobs not yet on the remote.
  --paths PATH [...]    Audit specific paths on disk (for synthetic tests).
  --working-tree        Audit all non-ignored files in the working tree.
"""

from __future__ import annotations

import argparse
import io
import os
import pathlib
import re
import subprocess
import sys
import zipfile

MAX_BLOB_BYTES = 2 * 1024 * 1024  # 2 MiB hard cap for tracked repo files

FORBIDDEN_EXTENSIONS = {
    ".iso", ".xiso", ".xex", ".xexp", ".xcp", ".dvd", ".img", ".bin",
    ".big", ".bun", ".viv", ".wmv", ".bik", ".nfsp", ".spv", ".cont",
    ".exe", ".dll", ".obj", ".o", ".a", ".lib", ".pdb", ".exp", ".ilk",
    ".dmp", ".zip", ".rar", ".7z", ".tar", ".gz", ".xz", ".bz2",
    ".sav", ".log", ".err",
}

FORBIDDEN_SUFFIXES = (
    ".local.json",
    ".local.toml",
    ".tar.gz",
    ".tar.xz",
)

FORBIDDEN_PATH_SEGMENTS = {
    "assets", "game", "roms", "nfs", "movies", "generated",
    "copias_literales", "mostwanted-local", "local", "private",
    "tools-local", "build", "out", "dist", "tmp", "cache",
    "logs", "saves", "profiles",
}

FORBIDDEN_PATH_REGEXES = [
    re.compile(r"(^|/)game_root[^/]*/", re.I),
    re.compile(r"(^|/)app_[^/]+/", re.I),
    re.compile(r"(^|/)cmake-build-[^/]+/", re.I),
    re.compile(r"(^|/)nfsmw_nativo_resplandor_.*_spirv\.h$", re.I),
    re.compile(r"(^|/)default\.xex$", re.I),
    re.compile(r"(^|/)zzdata\d+\.bin$", re.I),
    re.compile(r"(^|/)zdir\.bin$", re.I),
]

# Magic binary signatures that must never enter Git regardless of filename/extension.
BINARY_SIGNATURES: list[tuple[str, int, bytes]] = [
    ("Xbox 360 XEX2 executable", 0, b"XEX2"),
    ("Xbox 360 XEX1 executable", 0, b"XEX1"),
    ("NFSMW shader pack (NFSSPV)", 0, b"NFSSPV\x00\x00"),
    ("ASF/WMV cutscene container", 0, b"\x30\x26\xb2\x75\x8e\x66\xcf\x11"),
    ("Bink video (BIK)", 0, b"BIK"),
    ("SPIR-V little-endian binary", 0, b"\x03\x02\x23\x07"),
    ("SPIR-V big-endian binary", 0, b"\x07\x23\x02\x03"),
    ("Windows minidump (MDMP)", 0, b"MDMP"),
    ("ZIP archive", 0, b"PK\x03\x04"),
    ("7z archive", 0, b"7z\xbc\xaf\x27\x1c"),
    ("RAR archive", 0, b"Rar!\x1a\x07"),
    ("GZIP archive", 0, b"\x1f\x8b\x08"),
    ("XZ archive", 0, b"\xfd7zXZ\x00"),
    ("ISO9660 primary volume descriptor", 0x8001, b"CD001"),
    ("Xbox XDFS media signature", 0x10000, b"MICROSOFT*XBOX*MEDIA"),
]

PERSONAL_PATH_PATTERNS = [
    re.compile(r"[A-Za-z]:\\Users\\(?!\.\.\.|<|user\b|username\b|name\b)[^\\\s\"'`]+", re.I),
    re.compile(r"[A-Za-z]:/Users/(?!\.\.\.|<|user\b|username\b|name\b)[^/\s\"'`]+", re.I),
    re.compile(r"(?<![A-Za-z0-9_])/Users/(?!\.\.\.|<|user\b|username\b)[A-Za-z0-9._-]+/"),
    re.compile(r"(?<![A-Za-z0-9_])/home/(?!\.\.\.|<|user\b|username\b)[A-Za-z0-9._-]+/"),
]

# Files allowed to mention generic path patterns (this auditor itself).
PERSONAL_PATH_ALLOWLIST = {
    "tools/relifted/check_repo_hygiene.py",
}


def check_path_rules(rel_posix: str) -> list[str]:
    issues: list[str] = []
    norm = rel_posix.replace("\\", "/").lstrip("./")
    low = norm.lower()
    parts = low.split("/")

    for seg in parts[:-1]:
        if seg in FORBIDDEN_PATH_SEGMENTS:
            issues.append(f"forbidden directory segment '{seg}'")

    for rx in FORBIDDEN_PATH_REGEXES:
        if rx.search(norm):
            issues.append(f"forbidden path pattern '{rx.pattern}'")

    ext = pathlib.PurePosixPath(low).suffix
    if ext in FORBIDDEN_EXTENSIONS:
        issues.append(f"forbidden extension '{ext}'")

    for suf in FORBIDDEN_SUFFIXES:
        if low.endswith(suf):
            issues.append(f"forbidden suffix '{suf}'")

    return issues


def check_content_rules(rel_posix: str, data: bytes) -> list[str]:
    issues: list[str] = []
    norm = rel_posix.replace("\\", "/").lstrip("./")

    if len(data) > MAX_BLOB_BYTES:
        issues.append(f"blob size {len(data)} bytes exceeds limit {MAX_BLOB_BYTES}")

    # Windows PE executable/DLL check (MZ + PE\0\0 header)
    if len(data) >= 0x40 and data[:2] == b"MZ":
        pe_off = int.from_bytes(data[0x3C:0x40], "little")
        if 0 < pe_off <= len(data) - 4 and data[pe_off:pe_off + 4] == b"PE\x00\x00":
            issues.append("Windows PE executable/DLL binary signature")

    for label, offset, magic in BINARY_SIGNATURES:
        if len(data) >= offset + len(magic) and data[offset:offset + len(magic)] == magic:
            issues.append(f"forbidden binary signature: {label}")

    if b"\x00" in data[:8192] and b"MICROSOFT*XBOX*MEDIA" in data[:131072]:
        issues.append("Xbox media header signature detected")

    # Inspect ZIP members if a ZIP header somehow slipped in
    if data[:4] == b"PK\x03\x04":
        try:
            with zipfile.ZipFile(io.BytesIO(data)) as zf:
                bad_members = [m for m in zf.namelist() if check_path_rules(m)]
                if bad_members:
                    issues.append(f"archive contains restricted paths: {bad_members[:3]}")
        except zipfile.BadZipFile:
            pass

    # Detect generated ReXGlue C++ files even if moved outside generated/
    head = data[:4096]
    if b"PPC_FUNC_IMPL(__imp__sub_" in head or b"// Generated by ReXGlue" in head:
        if norm.endswith((".c", ".cc", ".cpp", ".h", ".hpp", ".inl")):
            issues.append("appears to be ReXGlue-generated game C++ code")

    # Personal path check on UTF-8/ASCII text blobs (skip binary files)
    if norm not in PERSONAL_PATH_ALLOWLIST and b"\x00" not in data[:8192]:
        try:
            text = data.decode("utf-8", errors="ignore")
        except Exception:
            text = ""
        for rx in PERSONAL_PATH_PATTERNS:
            m = rx.search(text)
            if m:
                issues.append(f"personal local path detected: '{m.group(0)}'")
                break

    return issues


def git_out(args: list[str], repo_root: pathlib.Path) -> bytes:
    return subprocess.check_output(["git", *args], cwd=str(repo_root))


def audit_staged(repo_root: pathlib.Path) -> list[tuple[str, list[str]]]:
    findings: list[tuple[str, list[str]]] = []
    raw = git_out(["diff", "--cached", "--name-status", "-z", "--diff-filter=ACMR"], repo_root)
    tokens = raw.decode("utf-8", errors="surrogateescape").split("\0")
    i = 0
    while i < len(tokens):
        status = tokens[i]
        if not status:
            i += 1
            continue
        if status.startswith(("R", "C")):
            rel = tokens[i + 2]
            i += 3
        else:
            rel = tokens[i + 1]
            i += 2
        blob = git_out(["show", f":{rel}"], repo_root)
        issues = check_path_rules(rel) + check_content_rules(rel, blob)
        if issues:
            findings.append((rel, issues))
    return findings


def audit_push_refs(repo_root: pathlib.Path) -> list[tuple[str, list[str]]]:
    findings: list[tuple[str, list[str]]] = []
    zero = "0" * 40
    ranges: list[str] = []
    for line in sys.stdin.read().splitlines():
        parts = line.strip().split()
        if len(parts) != 4:
            continue
        local_ref, local_sha, remote_ref, remote_sha = parts
        if local_sha == zero:
            continue
        if remote_sha == zero:
            ranges.append(local_sha)
        else:
            ranges.append(f"{remote_sha}..{local_sha}")

    if not ranges:
        return findings

    rev_args = ["rev-list", "--objects", *ranges]
    if any(".." not in r for r in ranges):
        rev_args = ["rev-list", "--objects", *ranges, "--not", "--remotes"]

    obj_lines = git_out(rev_args, repo_root).decode("utf-8", errors="surrogateescape").splitlines()
    seen_oids: set[str] = set()
    for entry in obj_lines:
        if " " not in entry:
            continue
        oid, rel = entry.split(" ", 1)
        if oid in seen_oids:
            continue
        seen_oids.add(oid)
        obj_type = git_out(["cat-file", "-t", oid], repo_root).decode().strip()
        if obj_type != "blob":
            continue
        blob = git_out(["cat-file", "-p", oid], repo_root)
        issues = check_path_rules(rel) + check_content_rules(rel, blob)
        if issues:
            findings.append((f"{rel} ({oid[:10]})", issues))
    return findings


def audit_paths(repo_root: pathlib.Path, paths: list[str]) -> list[tuple[str, list[str]]]:
    findings: list[tuple[str, list[str]]] = []
    for raw in paths:
        p = pathlib.Path(raw)
        if not p.is_absolute():
            p = repo_root / p
        if not p.is_file():
            continue
        try:
            rel = p.resolve().relative_to(repo_root.resolve()).as_posix()
        except ValueError:
            rel = p.name
        data = p.read_bytes()
        issues = check_path_rules(rel) + check_content_rules(rel, data)
        if issues:
            findings.append((rel, issues))
    return findings


def audit_working_tree(repo_root: pathlib.Path) -> list[tuple[str, list[str]]]:
    files = git_out(["ls-files", "-z", "--cached", "--others", "--exclude-standard"], repo_root)
    rel_paths = [p for p in files.decode("utf-8", errors="surrogateescape").split("\0") if p]
    return audit_paths(repo_root, rel_paths)


def main() -> int:
    parser = argparse.ArgumentParser(description="Audit repository against restricted game/local files.")
    group = parser.add_mutually_exclusive_group(required=True)
    group.add_argument("--staged", action="store_true")
    group.add_argument("--push-refs", action="store_true")
    group.add_argument("--working-tree", action="store_true")
    group.add_argument("--paths", nargs="+")
    parser.add_argument("--repo", default=".")
    args = parser.parse_args()

    repo_root = pathlib.Path(args.repo).resolve()
    if args.staged:
        findings = audit_staged(repo_root)
    elif args.push_refs:
        findings = audit_push_refs(repo_root)
    elif args.working_tree:
        findings = audit_working_tree(repo_root)
    else:
        findings = audit_paths(repo_root, args.paths)

    if findings:
        sys.stderr.write("[ReLifted hygiene] BLOCKED: restricted content detected:\n")
        for path, issues in findings:
            sys.stderr.write(f"  - {path}: {'; '.join(issues)}\n")
        return 1

    print("[ReLifted hygiene] OK: zero restricted files or signatures detected.")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
