# OpenIWEngine

**Native engine research for classic Call of Duty games.**

![Version](https://img.shields.io/badge/version-0.1.0-blue)
![Language](https://img.shields.io/badge/C%2B%2B-20-blue)
![License](https://img.shields.io/badge/license-GPL--3.0-blue)
![Status](https://img.shields.io/badge/status-experimental-orange)

OpenIWEngine is an independent project targeting the 2007 PC release as its first compatibility milestone. It does not contain a playable game runtime yet.

## Version 0.1.0

- Original C++20 filesystem inspection library and command-line utility.
- CMake configuration and CTest regression test.
- OpenAssetTools pinned as an independent Git submodule for future asset-format research.
- Project licensing, attribution, and dependency provenance.

## Build the native foundation

```sh
git clone https://github.com/roxas458/OpenIWEngine.git
cd OpenIWEngine
cmake -S . -B build
cmake --build build --config Release
ctest --test-dir build -C Release --output-on-failure
```

The executable is named `openiw-inspect`. Supply a directory containing a legally obtained local installation to inspect whether its expected data directories exist. This is a diagnostic only; it does not load or run the game.

## Optional asset tooling

```sh
git submodule update --init --recursive
```

OpenAssetTools has its own build system and license. Consult its upstream documentation before building it. The native foundation does not link to it yet.

## Roadmap

| Component | Status |
| --- | --- |
| Native build foundation | Implemented; build validation pending |
| Data-directory inspection | Implemented |
| Asset-format tooling | Pinned upstream dependency |
| Rendering and audio | Not implemented |
| Scripting and gameplay runtime | Not implemented |
| Original campaign compatibility | Not implemented |
| Windows/Linux runtime | Not validated |

## License and credits

Original OpenIWEngine code is GPL-3.0-only. Separate dependencies retain their own licenses and authorship. See [THIRD_PARTY.md](THIRD_PARTY.md) and [NOTICE.md](NOTICE.md).

Maintained by [roxas458](https://github.com/roxas458). No original game assets or proprietary engine sources are distributed. Unofficial project, unaffiliated with Activision or its studios.
