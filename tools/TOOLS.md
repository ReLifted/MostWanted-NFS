# Tools

Scripts used by the build ([docs/windows-build.md](../docs/windows-build.md)):

| File | What it does |
|---|---|
| `sync_thirdparty.py` | Fetches the third-party sources of the SDK into `sdk/thirdparty`. The repository only keeps the files this project changed. |
| `extract_iso.py` | Extracts the Xbox 360 ISO into `assets/game_root` and prints the XEX information. |
| `run_codegen.sh` | Runs the code generator, then `rewrite_direct_calls.py` and `literal_guards.py`. |
| `rewrite_direct_calls.py` | Turns calls between recompiled functions into direct calls, except calls to hooked functions. Run after every code generation. |
| `literal_guards.py` | Writes literal copies of five game functions; the guards of their native versions compare against them. Run after every code generation. |
| `find_gaps.py`, `gaps_exclude.txt` | Finds code the analysis left without a function and writes it to `app/huecos.toml`. |
| `scan_uninit_reads.py` | Lists, per function, the non-volatile registers it reads before writing them. |
| `editions/` | Address matching and tree creation for porting the hooks to other editions of the game. |
| `relifted/` | ReLifted Windows build automation, copy verification, save protection tests, public packaging, and hygiene checks. |
