# Third-party notices

## Included API headers

- QTR-Modding, SKSE-MCP, `f95f2689a8eadc21d0e4926924a82675494e9377`. See [MIT license](include/SKSEMCP/LICENSE).
- Fuzzlesz, FLICK API 11 (`FUCK_API`), `0e11e88c4c3ae2f013a1235356b3c3f57e896d4a`. See [GPLv3](include/FLICK/LICENSE.md).
- ersh1, TrueHUD API, `727e051f5b1935c2981e858d8145752a3e688675`. [Header and author's usage note](include/TrueHUDAPI.h).
- ersh1, Precision, `9ef45e0d8d9e3cf8b2df444f05142c1e7bf41cd4`. [API header and usage note](include/PrecisionAPI.h). AGGRO requests V1 for optional post-hit evidence. See upstream `COPYING` and `EXCEPTIONS`.

## External dependencies

- [CommonLibSSE-NG v22.1.0](https://github.com/alandtse/CommonLibSSE-NG/tree/cc802484c42374f9e014e8558b2cfaee878acdfb), statically linked. GPL-3.0-or-later with the [upstream exceptions](licenses/CommonLibSSE-EXCEPTIONS.md). See the [GPLv3 text](include/FLICK/LICENSE.md). The Skyrim exception does not exempt plugin code.
- SimpleIni and Dear ImGui headers from vcpkg, tested baseline `00c5775211f45cd08b37fce0484b4cb940e422ab`.
- SKSE, Address Library and the UI providers are installed separately. TrueHUD and Precision are optional. No third-party plugin binaries or interface assets are included.

The diamond movie is generated from [AGGRO artwork](skin/build.py). Native rendering does not require it.

Thanks to Akryllic's Provenance for the actor-relative placement reference.

## Source for the RC1 build dependencies

Use the linked CommonLibSSE-NG commit, including its [OpenVR submodule](https://github.com/ValveSoftware/openvr/tree/60eb187801956ad277f1cae6680e3a410ee0873b). Its `cmake/ports` overlay pins [commonlib-shared](https://github.com/libxse/commonlib-shared/tree/def5f6c93db28d20307d8e55a62118fc1c4f0b6c) and applies the build adjustments. Use the [vcpkg baseline and port recipes](https://github.com/microsoft/vcpkg/tree/00c5775211f45cd08b37fce0484b4cb940e422ab/ports) with the [RC1 dependency manifest](sdk/vcpkg.json). The recipes identify the source archives and patches. These are external source dependencies, not part of the plugin ZIP.

The SDK used the static-md x64 triplet, Release, C++23, `BUILD_TESTS=OFF`, `COMMONLIB_ENABLE_IPO=OFF` and SE, AE and VR enabled at SDK build time. SDK options do not imply runtime support in AGGRO.

[Dependency copyright and permission notices](licenses/DEPENDENCIES.txt) include historical CommonLib attribution, the commonlib-shared exception, OpenVR and the installed vcpkg dependencies. These notices apply to the respective upstream components, not to AGGRO as a whole.
