#!/usr/bin/env python3
"""
M7 Public Synthetic Test Suite (Most Wanted ReLifted).

Runs completely without an ISO, game assets, credentials, or network access.
Suitable for local pre-release checks and CI agents.
"""

from __future__ import annotations

import importlib.util
import pathlib
import re
import subprocess
import sys
import tempfile


REPO_ROOT = pathlib.Path(__file__).resolve().parents[2]


def run_cmd(args: list[str], cwd: pathlib.Path = REPO_ROOT, input_bytes: bytes | None = None) -> subprocess.CompletedProcess:
    return subprocess.run(
        args,
        cwd=str(cwd),
        input=input_bytes,
        capture_output=True,
        check=False,
    )


def test_repo_hygiene() -> None:
    print("[M7.1] Checking tracked repository hygiene...")
    r = run_cmd([sys.executable, str(REPO_ROOT / "tools" / "relifted" / "check_repo_hygiene.py"), "--working-tree"])
    if r.returncode != 0:
        raise AssertionError(f"check_repo_hygiene failed:\n{r.stdout.decode(errors='replace')}\n{r.stderr.decode(errors='replace')}")

    print("[M7.2] Running hygiene unit tests...")
    r2 = run_cmd([sys.executable, str(REPO_ROOT / "tools" / "relifted" / "test_repo_hygiene.py")])
    if r2.returncode != 0:
        raise AssertionError(f"test_repo_hygiene failed:\n{r2.stdout.decode(errors='replace')}\n{r2.stderr.decode(errors='replace')}")


def test_gitignore_policy() -> None:
    print("[M7.3] Verifying .gitignore exclusion policy on synthetic restricted paths...")
    restricted = [
        "dummy.iso",
        "disc/GAME.ISO",
        "assets/game_root/default.xex",
        "user/default.xex",
        "Movies/intro.wmv",
        "NFS/ZZDATA0.BIN",
        "app/generated/default/main.cpp",
        "app_eu/generated/source.cpp",
        "app/src/copias_literales/literal.h",
        "nfsmw_shaders_eu.nfsp",
        "nfsmw_eu.dll",
        "nfsmw.exe",
        "build/out.sln",
        "saves/madamani/actual/madamani",
        "profiles/p1/save.sav",
        "logs/run.log",
        "crash.dmp",
        "game.7z",
        "game.zip",
        "config.local.json",
    ]
    payload = ("\0".join(restricted) + "\0").encode("utf-8")
    r = run_cmd(["git", "check-ignore", "--no-index", "--stdin", "-z"], input_bytes=payload)
    if r.returncode != 0:
        raise AssertionError(f"git check-ignore failed (rc={r.returncode}): {r.stderr.decode(errors='replace')}")
    ignored = r.stdout.decode("utf-8").split("\0")[:-1]
    missing = set(restricted) - set(ignored)
    if missing:
        raise AssertionError(f".gitignore failed to ignore restricted paths: {sorted(missing)}")


def test_eu_address_translation() -> None:
    print("[M7.4] Verifying EU edition address translator (prepare_eu_tree.py)...")
    spec = importlib.util.spec_from_file_location(
        "prepare_eu_tree", str(REPO_ROOT / "tools" / "relifted" / "prepare_eu_tree.py")
    )
    assert spec and spec.loader
    mod = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(mod)

    # Verify verified shift table invariants
    assert mod.map_es_to_eu(0x82001000) == 0x82001000, ".rdata low shift must be +0x00"
    assert mod.map_es_to_eu(0x82080000) == 0x82080010, ".rdata high shift must be +0x10"
    assert mod.map_es_to_eu(0x820E0000) == 0x820E0000, ".text[0] shift must be +0x00"
    assert mod.map_es_to_eu(0x82367128) == 0x82367138, ".text[1] shift must be +0x10"
    assert mod.map_es_to_eu(0x824411B8) == 0x824411E0, ".text[2] shift must be +0x28"
    assert mod.map_es_to_eu(0x8259BDC0) == 0x8259BE08, ".text[3] shift must be +0x48"
    assert mod.map_es_to_eu(0x82631000) == 0x82631050, ".text[4] shift must be +0x50"
    assert mod.map_es_to_eu(0x82A39AD8) == 0x82A39AD8, ".data GameFlowState shift must be +0x00"
    assert mod.map_es_to_eu(0x82A2C5C4) == 0x82A2C5C4, ".data cFEng::mInstance shift must be +0x00"

    # Verify verified ES -> USA shift table invariants
    assert mod.map_es_to_usa(0x8200FCF8) == 0x8200FCF8, "USA .rdata low shift must be +0x00"
    assert mod.map_es_to_usa(0x8208F7C0) == 0x8208F6F0, "USA .rdata mid shift must be -0xD0"
    assert mod.map_es_to_usa(0x820AFD18) == 0x820AFC58, "USA .rdata high shift must be -0xC0"
    assert mod.map_es_to_usa(0x820E0ED0) == 0x820E0ED0, "USA .text[0] shift must be +0x00"
    assert mod.map_es_to_usa(0x82367128) == 0x82367150, "USA .text shift must be +0x28"
    assert mod.map_es_to_usa(0x824411B8) == 0x82441050, "USA .text shift must be -0x168"
    assert mod.map_es_to_usa(0x8259BDC0) == 0x8259BBC8, "USA .text shift must be -0x1F8"
    assert mod.map_es_to_usa(0x82631C10) == 0x82631A20, "USA .text high shift must be -0x1F0"
    assert mod.map_es_to_usa(0x828B9950) == 0x828B9750, "USA .embsec shift must be -0x200"
    assert mod.map_es_to_usa(0x82A39AD8) == 0x82A39AD8, "USA .data GameFlowState shift must be +0x00"
    assert mod.map_es_to_usa(0x8225B568) == 0x8225B550, "USA parejas_corregidas override must apply"

    # Verify verified ES -> JPN shift table invariants
    assert mod.map_es_to_jpn(0x8200FCF8) == 0x8200FCF8, "JPN .rdata low shift must be +0x00"
    assert mod.map_es_to_jpn(0x8208F7C0) == 0x8208F750, "JPN .rdata high shift must be -0x70"
    assert mod.map_es_to_jpn(0x820E0ED0) == 0x820E0ED0, "JPN .text[0] shift must be +0x00"
    assert mod.map_es_to_jpn(0x82367128) == 0x82366FC8, "JPN .text shift must be -0x160"
    assert mod.map_es_to_jpn(0x824411B8) == 0x82440ED0, "JPN .text shift must be -0x2E8"
    assert mod.map_es_to_jpn(0x8245FD70) == 0x8245FCB8, "JPN .text language func shift must be -0xB8"
    assert mod.map_es_to_jpn(0x8259BDC0) == 0x8259BC90, "JPN .text shift must be -0x130"
    assert mod.map_es_to_jpn(0x82631C10) == 0x82631AE0, "JPN .text high shift must be -0x130"
    assert mod.map_es_to_jpn(0x828B9950) == 0x828B9750, "JPN .embsec shift must be -0x200"
    assert mod.map_es_to_jpn(0x82909650) == 0x829097E0, "JPN .data low-mid shift must be +0x190"
    assert mod.map_es_to_jpn(0x82A2C5C4) == 0x82A2CB64, "JPN .data cFEng::mInstance shift must be +0x5A0"
    assert mod.map_es_to_jpn(0x82A2CF60) == 0x82A2D504, "JPN .data mid shift must be +0x5A4"
    assert mod.map_es_to_jpn(0x82A39AD8) == 0x82A3A078, "JPN .data GameFlowState shift must be +0x5A0"
    assert mod.map_es_to_jpn(0x82268B70) == 0x822689D0, "JPN parejas_corregidas override must apply"


def test_edition_maps_and_launcher() -> None:
    print("[ReLifted] Checking edition maps and launcher strings...")
    spec = importlib.util.spec_from_file_location("edition_build", REPO_ROOT / "tools/relifted/prepare_eu_tree.py")
    assert spec and spec.loader
    build = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(build)
    source = "sub_82367128 sub_8244, 11B8"
    for edition in ("es", "de", "fr", "it"):
        assert build.translate_text(source, {}, build.edition_mapper(edition)) == source
    assert build.translate_text(source, {}, build.edition_mapper("eu")) == "sub_82367138 sub_8244, 11E0"
    assert build.translate_text(source, {}, build.edition_mapper("usa")) == "sub_82367150 sub_8244, 1050"
    assert build.translate_text(source, {}, build.edition_mapper("jpn")) == "sub_82366FC8 sub_8244, 0ED0"
    with tempfile.TemporaryDirectory() as tmp:
        table = pathlib.Path(tmp) / "table.tsv"
        table.write_text("pal\tseccion\totra\testado\n"
                         "0x82111110\t.text\t0x82111120\texacta\n"
                         "0x82111130\t.text\t0x82111140\tdudosa\n", encoding="utf-8")
        mapper = build.edition_mapper("usa", table)
        assert mapper(0x82111110) == 0x82111120
        for address in (0x82111130, 0x82111150):
            try:
                mapper(address)
            except ValueError:
                continue
            raise AssertionError("USA map silently accepted an unverified address")

    root = REPO_ROOT / "app/src/lanzador"
    ui = (root / "lanzador.cpp").read_text(encoding="utf-8")
    translations = (root / "idioma.cpp").read_text(encoding="utf-8")
    assert 'REXCVAR_DEFINE_STRING(nfsmw_idioma, "en"' in translations
    keys = set(re.findall(r'^\s*\{"([^"]+)",\s*\{', translations, re.M))
    ui = re.sub(r"//[^\n]*", "", ui)
    references = set(re.findall(r'(?:T\("|"@)([a-zA-Z0-9._]+)"', ui))
    for key in references:
        assert key in keys, f"Missing launcher string {key}"


def fnv1a_64(data: bytes) -> int:
    h = 14695981039346656037
    for b in data:
        h ^= b
        h = (h * 1099511628211) & 0xFFFFFFFFFFFFFFFF
    return h


def test_synthetic_save_manifest_and_rollback() -> None:
    print("[M7.5] Verifying synthetic atomic save manifest (FNV-1a) and rollback...")
    with tempfile.TemporaryDirectory(prefix="relifted_m7_save_") as td:
        root = pathlib.Path(td)
        actual = root / "madamani" / "actual"
        anterior = root / "madamani" / "anterior"
        actual.mkdir(parents=True)
        anterior.mkdir(parents=True)

        v1 = b"NFSMW_SYNTHETIC_SAVE_V1_" + bytes(range(64))
        v2 = b"NFSMW_SYNTHETIC_SAVE_V2_" + bytes(range(64, 128))

        def write_slot(slot: pathlib.Path, payload: bytes) -> None:
            tmp = slot.parent / (slot.name + ".tmp")
            tmp.mkdir(parents=True, exist_ok=True)
            (tmp / "madamani").write_bytes(payload)
            digest = fnv1a_64(payload)
            (tmp / ".relifted_manifest.txt").write_text(f"madamani|{len(payload)}|{digest:016x}\n", encoding="utf-8")
            for f in list(slot.iterdir()):
                f.unlink()
            for f in list(tmp.iterdir()):
                f.replace(slot / f.name)
            tmp.rmdir()

        def verify_slot(slot: pathlib.Path) -> bool:
            mf = slot / ".relifted_manifest.txt"
            if not mf.exists():
                return False
            for line in mf.read_text(encoding="utf-8").splitlines():
                name, sz, hx = line.split("|")
                fp = slot / name
                if not fp.exists():
                    return False
                raw = fp.read_bytes()
                if len(raw) != int(sz) or f"{fnv1a_64(raw):016x}" != hx:
                    return False
            return True

        write_slot(anterior, v1)
        write_slot(actual, v2)
        assert verify_slot(anterior) and verify_slot(actual)

        # Simulate corruption in actual -> must fail verification and allow rollback from anterior
        (actual / "madamani").write_bytes(b"CORRUPTED_PARTIAL_WRITE")
        assert not verify_slot(actual), "Corrupted save must fail manifest verification"
        assert verify_slot(anterior), "Previous backup must remain intact"

        # Rollback
        write_slot(actual, (anterior / "madamani").read_bytes())
        assert verify_slot(actual) and (actual / "madamani").read_bytes() == v1


def test_public_docs_cleanliness() -> None:
    print("[M7.6] Auditing public README and docs for personal paths or leaked signatures...")
    forbidden_patterns = [
        re.compile(r"C:\\Users\\", re.IGNORECASE),
        re.compile(r"e2ea2ff11bf84cb3", re.IGNORECASE),
        re.compile(r"english_pal\.wmv", re.IGNORECASE),
    ]
    files = [REPO_ROOT / "README.md", REPO_ROOT / "THIRD_PARTY_NOTICES.md"] + sorted(
        (REPO_ROOT / "docs").glob("*.md")
    )
    for fp in files:
        if not fp.exists():
            continue
        text = fp.read_text(encoding="utf-8")
        for pat in forbidden_patterns:
            if pat.search(text):
                raise AssertionError(f"Forbidden signature {pat.pattern!r} found in {fp.relative_to(REPO_ROOT)}")


def main() -> int:
    tests = [
        test_repo_hygiene,
        test_gitignore_policy,
        test_eu_address_translation,
        test_edition_maps_and_launcher,
        test_synthetic_save_manifest_and_rollback,
        test_public_docs_cleanliness,
    ]
    for fn in tests:
        fn()
    print(f"M7 public synthetic test suite: ALL {len(tests)}/{len(tests)} PASSED.")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
