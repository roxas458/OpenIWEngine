# Changelog

## 0.4.0 — Cross-Platform Engine & Mobile Foundation

- Android ARM64 Gradle/NDK native target and iOS ARM64 Xcode device bundle.
- SDL GPU Vulkan and Metal clear/present prototype with renderer fallback.
- Touch input diagnostics, basic lifecycle and private data paths.
- Mobile CI APK and unsigned IPA packaging; hardware validation pending.

## 0.3.0 — Native Archive Loading & Graphics Foundation

- ZIP/IWD mounting, path normalization, bounded memory reads and VFS override order.
- IW3 unsigned PC FastFile header recognition; limited IWI v6 BGRA8 decode.
- SDL3 native window and optional Vulkan extension probe.
- Synthetic resource and headless rendering tests; packaged CI builds.
- Not a playable runtime; original game data and physical GPU behavior unverified.

## 0.2.0 — Native Filesystem & Asset Integration

- Read-only asset catalog with deterministic paths, extension classification and byte sizes.
- Optional Unlinker list-mode CMake target; no binary linkage.
- CTest asset catalog regression test.
- Windows x64 and Linux native build workflow.
- IW3 and rendering architecture documentation. No playable runtime.

## 0.1.0 — Native Engine Foundation & Source Integration

- Established independent repository and original C++20 build foundation.
- Added read-only installation layout inspection and regression test.
- Pinned optional OpenAssetTools source dependency.
- Added licensing and source provenance documentation.
- No playable engine or verified original game compatibility in this milestone.
