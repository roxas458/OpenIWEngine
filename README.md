# OpenIWEngine

**Native engine research for classic Call of Duty games.**

![Version](https://img.shields.io/badge/version-0.16.0-blue)
![Language](https://img.shields.io/badge/C%2B%2B-20-blue)
![License](https://img.shields.io/badge/license-GPL--3.0-blue)
![Status](https://img.shields.io/badge/status-experimental-orange)

OpenIWEngine is an independent project targeting the 2007 PC release as its first compatibility milestone. It does not contain a playable game runtime yet.

## Version 0.16.0

- Stabilization pass: bounded mesh validation, depth-format fallback, bounded entity parsing and input checks.
- Experimental local scene-selection dialog on mobile and optional desktop `--choose-scene`.
- FastFile stage diagnostics via `zone-audit`, optional bounded SDL log file and manual-CI test reports.
- Explicit resolved clipMap-to-MapEnts helper, animation pose topology checks, audio volume control.
- Manual-only builds. Retail compatibility, compilation and device behavior are not verified; full FastFile reconstruction, original collision brushes and XAnimParts playback remain unfinished.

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
- `openiw-resources zone-world <file.ff>` attempts restricted direct inline GfxWorld reconstruction.
- `openiw-resources scene <file.oiws>` reads an explicitly reconstructed scene container.
- `openiw-resources zone-model <file.ff>` attempts the strictly limited direct inline XModel decoder.
- `openiw-resources zone-prefix <file.ff>` attempts leading inline RawFile deserialization and stops at the first unsupported record.
- `openiw-resources zone <file.ff>` inspects IW3 zone metadata and counts asset types without loading their payloads.
- `openiw-resources fastfile <file.ff>` recognizes the unsigned IW3 PC header and attempts bounded zlib-prefix inflation.
- `openiw-window` opens a diagnostic SDL3 window. `--smoke` renders one hidden frame; `--vulkan` and `--metal` request the SDL GPU backend. The default GPU path draws textured indexed geometry; --model accepts OBJ, XMODEL_EXPORT v6 and standalone D3DBSP v22. --texture selects a local IWI. --texture-preview retains the previous CPU texture preview. Add --data <installation-root> to select local resources.
- Run `openiw-window --navigation-demo` for a generated neutral test room, or add `--walk` to an imported GPU scene. Add `--wav <local.wav>` for audio preview.
- `openiw-resources entities <file.ents>` validates entity text and counts start markers.
- Add `--explore` to the GPU scene preview for camera navigation with WASD, Q/E vertical movement, mouse drag or touch input and static triangle collision.
- Configure `-DOPENIW_BUILD_WINDOW=OFF` for a CLI-only build. Git/network access is required for pinned build dependencies. Install Python 3 and glslangValidator for local window builds, or supply the generated shader header.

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
| Scene navigation | Experimental Bullet collision, first-person camera and walking |
| Scripting and gameplay runtime | Not implemented |
| Original campaign compatibility | Not implemented |
| Windows/Linux CLI | CI configured; see Actions |

## License and credits

Original OpenIWEngine code is GPL-3.0-only. Separate dependencies retain their own licenses and authorship. See [THIRD_PARTY.md](THIRD_PARTY.md) and [NOTICE.md](NOTICE.md).

Maintained by [roxas458](https://github.com/roxas458). No original game assets or proprietary engine sources are distributed. Unofficial project, unaffiliated with Activision or its studios.

## Manual CI

Both Native build and Mobile build workflows are available from GitHub Actions via Run workflow. Pushes and pull requests no longer start a build automatically. Version 0.16.0 is unverified until manually compiled and tested.

## Validation checkpoint

Before adding more runtime features, run the manual Native build and Mobile build workflows and inspect the results. See [the validation checklist](docs/validation.md). No proprietary game data is needed for synthetic tests. Retail files, if available locally, should only be used as private read-only inputs.
