#!/usr/bin/env python3
"""Assembles a private merged ReXGlue SDK tree outside Git using the offline thirdparty cache.

Copies the repository's `sdk/` into a private working directory and fills in any
missing third-party files from the cached ReXGlue SDK v0.10.0 checkout, keeping
all port-modified files in `sdk/thirdparty/` intact and resolving the libmspack
symlink cleanly on Windows.
"""

from __future__ import annotations

import argparse
import os
import pathlib
import shutil
import stat
import sys


def _rm_readonly(func, path, _exc):
    os.chmod(path, stat.S_IWRITE)
    func(path)


def copy_tree_skip_existing(src_root: pathlib.Path, dst_root: pathlib.Path) -> tuple[int, int]:
    copied = 0
    kept = 0
    for dirpath, dirnames, filenames in os.walk(src_root, followlinks=False):
        dirnames[:] = [d for d in dirnames if d not in (".git", "moltenvk")]
        rel_dir = pathlib.Path(dirpath).relative_to(src_root)
        target_dir = dst_root / rel_dir
        target_dir.mkdir(parents=True, exist_ok=True)
        for name in filenames:
            if name == ".git":
                continue
            src = pathlib.Path(dirpath) / name
            if not src.is_file():
                continue
            dst = target_dir / name
            if dst.exists():
                kept += 1
                continue
            shutil.copy2(src, dst)
            copied += 1
    return copied, kept


def ensure_libmspack(sdk_dir: pathlib.Path) -> None:
    cab_mspack = sdk_dir / "thirdparty" / "libmspack" / "cabextract" / "mspack"
    src_mspack = sdk_dir / "thirdparty" / "libmspack" / "libmspack" / "mspack"
    if not (cab_mspack / "lzxd.c").is_file() and src_mspack.is_dir():
        if cab_mspack.exists() or cab_mspack.is_symlink():
            if cab_mspack.is_dir() and not cab_mspack.is_symlink():
                shutil.rmtree(cab_mspack, onerror=_rm_readonly)
            else:
                cab_mspack.unlink()
        shutil.copytree(src_mspack, cab_mspack)


def main() -> int:
    parser = argparse.ArgumentParser(description="Assemble merged SDK tree in private workspace.")
    parser.add_argument("--repo", required=True, help="Path to MostWanted-recomp repository")
    parser.add_argument("--thirdparty-cache", required=True, help="Path to cached rexglue-sdk-v0.10.0 root")
    parser.add_argument("--dest", required=True, help="Destination private merged SDK directory")
    parser.add_argument("--clean", action="store_true", help="Rebuild destination from scratch")
    args = parser.parse_args()

    repo = pathlib.Path(args.repo).resolve()
    src_sdk = repo / "sdk"
    tp_src = pathlib.Path(args.thirdparty_cache).resolve() / "thirdparty"
    dest = pathlib.Path(args.dest).resolve()

    if not src_sdk.is_dir():
        sys.stderr.write(f"ERROR: sdk directory not found at {src_sdk}\n")
        return 1
    if not tp_src.is_dir():
        sys.stderr.write(f"ERROR: thirdparty cache not found at {tp_src}\n")
        return 1

    if args.clean and dest.exists():
        shutil.rmtree(dest, onerror=_rm_readonly)

    dest.mkdir(parents=True, exist_ok=True)
    # 1. Copy repo sdk/ (always overwrite repo-owned files so local edits take effect)
    repo_copied = 0
    for dirpath, dirnames, filenames in os.walk(src_sdk):
        dirnames[:] = [d for d in dirnames if d not in (".git", "out", "build")]
        rel_dir = pathlib.Path(dirpath).relative_to(src_sdk)
        (dest / rel_dir).mkdir(parents=True, exist_ok=True)
        for name in filenames:
            src = pathlib.Path(dirpath) / name
            dst = dest / rel_dir / name
            if not dst.exists() or src.stat().st_mtime_ns != dst.stat().st_mtime_ns or src.stat().st_size != dst.stat().st_size:
                shutil.copy2(src, dst)
                repo_copied += 1

    # 2. Fill missing thirdparty files from cache
    tp_copied, tp_kept = copy_tree_skip_existing(tp_src, dest / "thirdparty")
    ensure_libmspack(dest)

    # ReXGlue's thirdparty/CMakeLists.txt checks for `<submodule>/.git` to verify checkout.
    for sub in tp_src.iterdir():
        if sub.is_dir() and (sub / ".git").exists():
            marker = dest / "thirdparty" / sub.name / ".git"
            if not marker.exists():
                marker.write_text("relifted-offline-cache\n", encoding="utf-8")

    print(f"[prepare_sdk] OK: {repo_copied} repo SDK files synced, {tp_copied} thirdparty copied, {tp_kept} existing kept.")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
