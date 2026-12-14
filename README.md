# OpenIWEngine

**Native engine research for classic Call of Duty games.**

![Version](https://img.shields.io/badge/version-0.6.0-blue)
![Language](https://img.shields.io/badge/C%2B%2B-20-blue)
![License](https://img.shields.io/badge/license-GPL--3.0-blue)
![Status](https://img.shields.io/badge/status-experimental-orange)

OpenIWEngine is an independent project targeting the 2007 PC release as its first compatibility milestone. It does not contain a playable game runtime yet.

## Version 0.6.0

- Indexed hardware mesh pipeline with vertex/fragment shaders, GPU buffers and depth testing using SDL GPU Vulkan/Metal.
- Neutral test cube and bounded OBJ loader for locally exported static XModel geometry; no direct XModel parser.
- Orbit camera, touch joystick zone and texture-derived vertex tint (not original material/UV rendering).
- Bounded complete FastFile zlib-stream decoder API; no asset relocation or zone parser.
- Previous CPU textured preview is retained as a fallback and via --texture-preview.
- Android OBJ import and iOS Documents support. See [model preview](docs/models.md).

## Build the native foundation

```sh
git clone https://github.com/roxas458/OpenIWEngine.git
cd OpenIWEngine
cmake -S . -B build
cmake --build build --config Release
ctest --test-dir build -C Release --output-on-failure
```

The executable is named `openiw-inspect`. Run with a local installation directory and optional `--list` to enumerate files. This is a diagnostic only; it does not load or run the game.

## Native prototypes

- `openiw-resources iwd <file.iwd> [virtual-path]` lists or reads local archive entries and attempts supported IWI decoding.
- `openiw-resources fastfile <file.ff>` recognizes the unsigned IW3 PC header and attempts bounded zlib-prefix inflation.
- `openiw-window` opens a diagnostic SDL3 window. `--smoke` renders one hidden frame; `--vulkan` and `--metal` request the SDL GPU backend. The default GPU path draws indexed geometry; --model <file.obj> loads local exported static geometry. --texture-preview retains the previous CPU texture preview. Add --data <installation-root> to select local resources.
- Configure `-DOPENIW_BUILD_WINDOW=OFF` for a CLI-only build. Git/network access is required for pinned build dependencies.

## Optional asset tooling

```sh
git submodule update --init --recursive
```

OpenAssetTools has its own build system and license. Build it separately or use its official release. To inspect a locally supplied FastFile:

```sh
cmake -S . -B build -DOPENIW_OAT_UNLINKER=/path/to/Unlinker -DOPENIW_OAT_ZONE=/path/to/example.ff
cmake --build build --target openiw-oat-list
```

See [architecture notes](docs/architecture.md). The native foundation does not link to OAT.

## Roadmap

| Component | Status |
| --- | --- |
| Native build foundation | Implemented; see Actions for build results |
| Data-directory inspection | Implemented |
| Asset-format tooling | Pinned dependency; optional list-mode adapter |
| Asset catalog | Implemented; metadata only |
| VFS / IWD | Implemented, file-backed mounts |
| IWI / FastFile | Limited decoding / header recognition |
| Rendering | Indexed GPU geometry and CPU texture-preview fallback |
| Audio | Not implemented |
| Scripting and gameplay runtime | Not implemented |
| Original campaign compatibility | Not implemented |
| Windows/Linux CLI | CI configured; see Actions |

## License and credits

Original OpenIWEngine code is GPL-3.0-only. Separate dependencies retain their own licenses and authorship. See [THIRD_PARTY.md](THIRD_PARTY.md) and [NOTICE.md](NOTICE.md).

Maintained by [roxas458](https://github.com/roxas458). No original game assets or proprietary engine sources are distributed. Unofficial project, unaffiliated with Activision or its studios.
