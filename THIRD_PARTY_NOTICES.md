# Third-party notices

Third-party libraries and components used by Most Wanted ReLifted are listed below along with their respective licenses.

The runtime and kernel components in `sdk/` are licensed under BSD-3-Clause, the shader translation components in `shaders/` ([XenosRecomp](https://github.com/hedge-dev/XenosRecomp) by hedge-dev and contributors) are licensed under MIT, and the rest of this repository (including portions derived from `nfsmw-nx` by StevensND) is distributed under the GNU General Public License v3.0 ([LICENSE](LICENSE)).

## Libraries

| Library | License |
|---|---|
| FFmpeg (libavcodec, libavutil: WMV3 decoder for cutscenes) | LGPL-2.1-or-later |
| libmspack (LZX decompression) | LGPL-2.1 |
| SDL3 (input and audio) | Zlib |
| glslang | BSD-3-Clause |
| SPIRV-Tools | Apache-2.0 |
| SPIRV-Headers, Vulkan-Headers | MIT, Apache-2.0 |
| Vulkan Memory Allocator | MIT |
| fmt, spdlog | MIT |
| xxHash | BSD-2-Clause |
| SIMDe | MIT |
| toml++ | MIT |
| Dear ImGui | MIT |
| o1heap | MIT |
| utfcpp | BSL-1.0 |
| CLI11 | BSD-3-Clause |
| AES-128 (`thirdparty/aes_128`) | MIT |

The launcher's shader generator translates the game's shaders straight to SPIR-V with glslang's SPIR-V builder.
DirectXShaderCompiler is no longer used or distributed.

### FFmpeg and libmspack (LGPL)

The modified FFmpeg files are in `sdk/thirdparty`; the rest of FFmpeg and libmspack uses the pinned upstream source versions. Everything needed to rebuild and relink the executable with a modified version of either library is in this repository and in [docs/windows-build.md](docs/windows-build.md).

## Trademarks

Need for Speed and Need for Speed: Most Wanted are trademarks of Electronic Arts Inc. Xbox 360 is a trademark of Microsoft. This project is not affiliated with or endorsed by any of them.
