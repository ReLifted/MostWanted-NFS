# Contributing to Most Wanted ReLifted

Thank you for your interest in contributing to **Most Wanted ReLifted**. This project is an independent, clean-room static recompilation runtime and toolchain for the Xbox 360 version of *Need for Speed: Most Wanted (2005)*.

---

## Legal & Clean-Room Rules (Mandatory)

This repository contains **original source code and tooling only**. Any Pull Request or Issue containing copyrighted or derived game material will be closed and purged.

**Never commit, attach, or link to:**
- Game disc images (`.iso`), extracted game files (`default.xex`, `NFS/*.BIN`, `Movies/*.wmv`, `MUS`, `ABK`, etc.)
- Generated PPC-to-C++ source files produced by `rexglue`
- Compiled game binaries (`nfsmw.exe`, `nfsmw_*.dll`) or generated shader packs (`*.nfsp`)
- Save files or private user configuration files (`config.local.json`, `settings.ini`, `disc.txt`)
- Piracy sites, ROM/ISO links, or instructions on obtaining game copies

Always keep your game copy, private workspace, generated code, and builds **outside** the Git working tree.

---

## Getting Started

1. Follow the [Windows build guide](docs/windows-build.md) to set up your local toolchain (LLVM/Clang 20, Visual Studio C++ Build Tools, CMake, Ninja, Python 3.10+) and private workspace.
2. **Enable the local anti-leak Git hooks** right after cloning:
   ```powershell
   git config core.hooksPath .githooks
   ```
   These `pre-commit` and `pre-push` hooks run `tools/relifted/check_repo_hygiene.py` to prevent accidental commits of game data or generated artifacts.

---

## Verification Before Opening a PR

Run the public synthetic test suite and repository hygiene tests (neither requires a game ISO or network access):

```powershell
python -B -X utf8 tools/relifted/test_m7_public.py
python -B -X utf8 tools/relifted/test_repo_hygiene.py
```

If your changes touch C++ runtime, shaders, or Windows packaging, please also verify a local build against your own copy and note what you tested in the PR description.

---

## High-Impact Areas to Contribute

- **Edition testing & support:** PAL Europe (`eu`) and USA (`usa`) are verified out of the box. Help testing PAL `es`, `fr`, `de`, `it`, or adding other regions under `tools/editions/` with your own legal disc is very welcome.
- **Bug reports & graphics diagnostics:** Include your OS version, GPU + driver version, active backend (`Vulkan` or `D3D12`), game edition (`eu`, `es`, etc.), steps to reproduce, and relevant log excerpts (without private paths or game data).
- **Native x64 plugins:** See [docs/plugin-sdk.md](docs/plugin-sdk.md) for building `.asi`/`.dll` plugins.
- **Translations & UI polish:** Improvements to the 6-language launcher strings, overlays, and input prompt mappings.
- **Documentation & tests:** Expanding public synthetic tests and keeping docs accurate.

---

## Pull Request & Commit Guidelines

- Keep PRs focused on a single feature, fix, or documentation improvement.
- Use [Conventional Commits](https://www.conventionalcommits.org/) for commit messages and PR titles, matching the repository history:
  - `feat(scope): short summary`
  - `fix(scope): short summary`
  - `docs(scope): short summary`
  - `chore(scope): short summary`
- Do not include unrelated formatting churn in files you did not otherwise modify.
- Clearly describe the motivation, what changed, and how it was tested.

---

## License

By contributing to Most Wanted ReLifted, you agree that your contributions will be licensed under the [GNU General Public License v3.0](LICENSE).
