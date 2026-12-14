# OpenIWEngine

**Native engine research for classic Call of Duty games.**

![Version](https://img.shields.io/badge/version-0.2.0-blue)
![Language](https://img.shields.io/badge/C%2B%2B-20-blue)
![License](https://img.shields.io/badge/license-GPL--3.0-blue)
![Status](https://img.shields.io/badge/status-experimental-orange)

OpenIWEngine is an independent project targeting the 2007 PC release as its first compatibility milestone. It does not contain a playable game runtime yet.

## Version 0.2.0

- C++20 read-only asset catalog with path lookup, file sizes and extension classification.
- Optional OpenAssetTools Unlinker list-mode integration.
- CMake, CTest, native Windows/Linux CI configuration.
- IW3 format research and rendering-boundary architecture notes.

## Build the native foundation

```sh
git clone https://github.com/roxas458/OpenIWEngine.git
cd OpenIWEngine
cmake -S . -B build
cmake --build build --config Release
ctest --test-dir build -C Release --output-on-failure
```

The executable is named `openiw-inspect`. Run with a local installation directory and optional `--list` to enumerate files. This is a diagnostic only; it does not load or run the game.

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
| Rendering and audio | Architecture notes only |
| Scripting and gameplay runtime | Not implemented |
| Original campaign compatibility | Not implemented |
| Windows/Linux CLI | CI configured; see Actions |

## License and credits

Original OpenIWEngine code is GPL-3.0-only. Separate dependencies retain their own licenses and authorship. See [THIRD_PARTY.md](THIRD_PARTY.md) and [NOTICE.md](NOTICE.md).

Maintained by [roxas458](https://github.com/roxas458). No original game assets or proprietary engine sources are distributed. Unofficial project, unaffiliated with Activision or its studios.
