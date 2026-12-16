# Changelog

## 0.27.0 — Advanced GPU Lifecycle & Cross-Platform Stability

- Centralize SDL GPU creation and teardown; allow bounded recreation for small static previews.
- Retain a limited CPU snapshot without duplicating geometry or texture vectors; release it under memory pressure.
- Restart texture streaming with the existing local cache after successful GPU initialization.
- Invalidate transient targets and staging on foreground resume; distinguish skipped swapchains and report failure stages.
- Add synthetic recovery policy and snapshot budget regression assertions. No CI dispatched or tests run.

## 0.26.0 — Advanced Graphics Cache & Memory Stability

- Add a versioned, bounded best-effort disk cache for streamed static-preview RGBA images.
- Validate entry headers, content fingerprints, size, budget and payload checksum; recover from corrupt entries.
- Prune older completed cache entries, reuse a bounded cyclic GPU transfer buffer, and release it on memory pressure.
- Request reduced resolution after memory pressure; report cache and GPU upload counters.
- Add synthetic persistent-cache, invalidation, corruption and quota regression tests. No CI dispatched or tests run.

## 0.25.0 — Advanced Texture Residency & Resource Cache

- Rank static preview texture requests by index coverage and deterministic name order.
- Two-stage budgeted mip loading, larger-image replacement with single ownership and conservative transient allocation limits.
- Track resident, pinned and peak nominal texture bytes, upgrades and evictions in logs.
- Release replaced and unreferenced streamed textures and preserve low-memory fallback.
- Add synthetic priority and progressive queue regression tests. No CI dispatched or tests run.

## 0.24.0 — Advanced Resource Streaming & Memory Management

- Add single-worker texture decoding with one pending result, per-image/cumulative limits and cancellation.
- Defer external material loading in ordinary imported previews; upload on the main thread and patch matching draw batches.
- Separate streamed texture ownership, release optional textures on low-memory notification, retain fallback materials.
- Pause queue on backgrounding, join worker before GPU teardown; retain synchronous mode for deterministic smoke checks.
- Add synthetic stream budget, duplicate, malformed and cancellation tests. No automatic builds or tests executed.

## 0.23.0 — Advanced Mobile Graphics & Runtime Stability

- Add bounded adaptive resolution with 30-frame sampling and slower quality recovery.
- Log frame intervals, submitted preview FPS and CPU/wait duration; optional desktop title statistics.
- Save mobile quality and adaptive mode in local versioned preferences; graphics settings accessible from scene selector.
- Retry failed render-target allocations at lower scale, reset timing and target state after foreground resume.
- Index loose texture names and defer archive mounting until a lookup needs it.
- Add synthetic preference, scale-controller and timing regression assertions. Manual CI only; no build or runtime tests performed.

## 0.22.0 — Mobile Rendering & Resource Optimization

- Add shared quality profiles, mobile startup quality chooser and explicit FPS/render-scale overrides.
- Scale offscreen color/depth targets on SDL GPU Vulkan/Metal, blit to swapchain, fall back on unsupported target formats.
- Limit auxiliary textures by platform and quality; use elapsed-time frame pacing and release transient render targets on foreground resume.
- Reset touch state and frame delta across lifecycle transitions; count actual submitted mesh frames in smoke mode.
- Add quality/extent/pacing assertions and configure a future manual scaled-material smoke test. No build or test run.

## 0.21.0 — Advanced Material & Shader Runtime

- Add shared four-sampler diagnostic shader paths for Vulkan/SPIR-V and Metal/MSL, neutral fallback maps and a generated material test scene.
- Optional BC5 normal maps and 2D reflection contribution maps with fixed tangent-space diffuse lighting; no retail shader execution or physically based reflections.
- Offer Material test in the native mobile startup selector.
- Apply 32 MiB mobile / 64 MiB desktop auxiliary texture limits and upload only referenced material and lightmap slots.
- Preserve single ownership for cached GPU textures and neutral touch UI rendering; honor selected GPU backend in smoke mode.
- Update mobile package versions and synthetic regression assertions. No CI dispatched or tests executed.

## 0.20.0 — Advanced Texture & Rendering Runtime

- Decode unsigned BC5/DXN blocks, including non-multiple-of-four dimensions.
- Share BC4 interpolation with DXT5 alpha decoding.
- Validate complete IWI mip layout and select explicit or budget-fitting existing mip levels.
- Add optional normal-Z reconstruction and diagnostic diffuse normal-map preview.
- Deduplicate identical GPU texture uploads across material/lightmap slots; retain exact byte verification and single ownership.
- Extend synthetic texture regression assertions. No build or test run requested.

## 0.19.0 — Advanced Graphics Asset Compatibility

- Decode IWI6 BGR24, luminance-alpha, luminance and alpha with pre-allocation RGBA budget validation.
- Read resolved ordinary material texture binding metadata and technique-set names; retain existing albedo preview, skip unknown/water unions.
- Reduce duplicate lightmap buffers and constrain image decoding to remaining budget.
- Harden GPU texture support checks, depth replacement and software preview upload failures.
- Extend synthetic texture and material tests. No CI dispatched for this version.

## 0.18.1 — Asset Loader Stability & Diagnostics

- Bound cumulative name storage in prefix and dependency tables.
- Preserve the last fully decoded asset position when a simple asset fails.
- Report completed graphics reference reuse and shader-byte counts; distinguish world not reached from world decoder failure.
- Add systematic truncation, single-byte mutation and top-level alias regression checks.
- Desktop 0.18.0 validation succeeded (16/16 tests per OS); 0.18.1 requires its own validation.

## 0.18.0 — Retail Asset Dependency & TechniqueSet Runtime

- Add bounded MaterialTechniqueSet prefix traversal, nested graphics records, typed reusable offsets and insertion alias handling.
- Include exact decompressed failure offsets in zone-audit and supported record names in zone-prefix.
- Add synthetic technique traversal and malformed-reference tests.
- Address project compiler warnings from 0.17.0 (file opening, shadowed names, aggregate initialization, indentation and integer casts).
- Retail world support remains restricted; no original shader execution. Shipment retest requires the user's local installation.

## 0.17.0 — Native Engine Validation & First Experimental Build

- Validation candidate; update all platform package versions.
- Validate static-instance and final world mesh inputs, enforce three-frame GPU smoke completion.
- Preserve manual-only CI on main. Report platform build outcomes separately from device/retail testing.

## 0.16.0 — Retail Compatibility & Native Runtime Stabilization

- Validate indexed geometry, material ranges and finite attributes before GPU allocation; select a supported depth texture format.
- Bound script-string scan, reject duplicate MapEnts records and duplicate entity keys; add opt-in resolved clipMap MapEnts link reader.
- Clamp preview movement inputs and accumulated simulation time; validate pose-key topology across the entire clip.
- Add local scene-selection dialog, recognizable Android import filenames, optional audio volume and bounded SDL log file.
- Add staged FastFile audit command, negative test fixtures and manual-CI test reports.
- No compilation, device tests, original asset compatibility tests or benchmark results; automatic builds remain disabled.

## 0.15.0 — Native World Runtime & Entity Integration

- Shared scene normalization, resolved collision geometry and generic start metadata; OIWS v2 backward-compatible reader.
- Restricted leading inline MapEnts FastFile support, floor-checked initial placement and restart position.
- Local WAV distance gain and generated pose-key sampling; no retail animation or audio bank playback.
- OIWS import on Android and deterministic newest supported scene selection; avoid unnecessary copies of unshared embedded textures.
- Add synthetic scene and prefix tests. Manual-only CI; no compilation, tests or original level validation performed.

## 0.14.0 — Native Character Controller & World Simulation

- Experimental fixed-step capsule walking controller with gravity, slide contacts and floor start; generated neutral test room.
- Resolved clipMap triangle reader, MapEnts/entity parser and start-marker metadata; original collision/spawn integration unfinished.
- Read bounded resolved animation streams and tolerate validated inline world vertex-layer bytes without shading them.
- SDL3 local WAV preview with lifecycle pause/resume; mobile touch dead zone and conditional walking mode.
- Indexed Bullet collision mesh storage and synthetic regression tests. No compilation or retail validation; manual-only CI preserved.

## 0.13.0 — Advanced Retail World & Gameplay Foundation

- Restricted inline static XModel placement and single-level embedded BGRA8 image decode.
- Bullet 3.25 collision-only integration, first-person exploration camera and bounded sphere sweeps.
- Resolved XAnimParts clip metadata reader; no original compressed animation decoding or vertex deformation.
- Embedded material/lightmap lookup and extended synthetic regression fixtures.
- No new compilation, tests or original game validation; manual-only CI preserved.

## 0.12.0 — Retail FastFile Compatibility & Native World Reconstruction

- Chunked bounded FastFile inflation and experimental restricted inline GfxWorld traversal.
- Reconstruct selected logical blocks, patch nested simple material/image and lightmap references.
- Discover surface, instance and lightmap arrays from an already resolved PC32 GfxWorld root.
- Expand inline skeleton metadata and add pose interpolation; no XAnimParts decoder or skinning.
- Compact GPU indices where supported by geometry range.
- Add synthetic world regression fixtures and diagnostic commands. Manual-only builds; no retail validation or compilation performed.

## 0.11.0 — Advanced Native Asset Deserialization & World Assembly

- Resolved skeleton and base-pose metadata; limited inline XModel root-bone support.
- Material/GfxImage albedo dependency reader and resolved scene assembly with static instances.
- OIWS diagnostic container and CLI preview.
- Two-sampler Vulkan/Metal shaders with primary lightmap UV and white fallback.
- Add synthetic scene tests; builds remain manual-only and unverified.
- No complete retail zone traversal, animation/skinning or verified original level load.

## 0.10.0 — Native XModel & GfxWorld Runtime

- Bounded aligned zone block arena and direct serialized-reference alias resolution.
- Resolved XModel/XSurface LOD and GfxWorld surface readers with material name hints.
- Strict experimental direct FastFile decoder for leading inline skeleton-free/material-free XModel records.
- Explicit static instance transforms and lightmap image name / UV metadata.
- Adjacent same-texture GPU draw-batch coalescing; modding SDK architecture notes.
- Add synthetic runtime tests; automatic builds remain disabled, retail assets and all platforms unverified for this version.

## 0.9.0 — Native Zone Deserialization & World Geometry

- Decode leading inline RawFile records, validate reference spans in caller-supplied blocks.
- Decode already-resolved IW3 XSurface and GfxWorld vertex/index buffers and preview them with SDL GPU.
- Incremental bounded inflation and BSP vertex color integration.
- Disable automatic CI triggers, preserve manual workflow dispatch.
- Add synthetic unit fixtures; no new build or original FastFile validation performed.

## 0.8.0 — Native FastFile Runtime & Original World Integration

- Bounded streaming FastFile metadata catalog with block sizes, script strings and serialized reference classification.
- Multi-material static OBJ and XMODEL_EXPORT draw batches with local IWI lookup and texture fallback.
- Shared VFS mount index, 64 MiB material texture budget and release of CPU copies after GPU initialization.
- Fix iOS IPA architecture check and bundle identifier build setting.
- New zone/catalog regression tests and synthetic two-material Vulkan smoke fixture.
- No raw FastFile payload relocation, XModel/XSurface/GfxWorld reconstruction, or original world loading yet.

## 0.7.0 — Advanced IW3 Asset Runtime & World Rendering

- Original textured SPIR-V/MSL shaders, UV/normal-aware OBJ, GPU texture sampling.
- Static XMODEL_EXPORT v6 parser and experimental standalone IBSP v22 draw surfaces.
- Single material texture selection, directional vertex lighting, expanded mobile import and visible GPU orbit joystick.
- Fix iOS SDL_GetUserFolder ownership/type; shader generation and regression tests in CI.
- No raw FastFile XModel/XSurface/GfxWorld relocation or original campaign rendering yet.

## 0.6.0 — Native Hardware Rendering & Original Model Integration

- SDL GPU indexed mesh rendering, upstream SDL sample shaders, depth buffer and orbit projection.
- Static OBJ model import for externally converted XModel geometry; material tint prototype.
- Bounded complete zlib FastFile stream API; no direct XModel or zone parser.
- Touch orbit control, OBJ mobile import and new synthetic regression tests.
- Cancel superseded builds on the same branch.

## 0.5.0 — Advanced Cross-Platform Rendering & Resource Runtime

- File-backed IWD mounts, bounded reads, DXT1/3/5 and mip-aware IWI decode.
- CPU ray-cast cube, GPU texture upload/blit and software presentation fallback.
- Bounded FastFile zlib prefix diagnostic; no zone parser.
- Android document picker import; iOS Documents layout; touch-drag preview.
- Fix obsolete Android SDK tools setup. Add synthetic regression tests.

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
