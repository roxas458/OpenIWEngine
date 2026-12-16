# OpenIWEngine

**Native engine research for classic Call of Duty games.**

![Version](https://img.shields.io/badge/version-0.27.0-blue)
![Language](https://img.shields.io/badge/C%2B%2B-20-blue)
![License](https://img.shields.io/badge/license-GPL--3.0-blue)
![Status](https://img.shields.io/badge/status-experimental-orange)

OpenIWEngine is an independent project targeting the 2007 PC release as its first compatibility milestone. It does not contain a playable game runtime yet.

## Version 0.27.0 — Advanced GPU Lifecycle & Cross-Platform Stability

- Bounded best-effort GPU preview recreation, foreground target invalidation and source-validated texture reload.
- Optional retained CPU snapshot, released on memory pressure; failure-stage diagnostics.
- Source-only release: current desktop and mobile builds and regression tests remain unverified.

### Earlier compatibility milestones

- Experimental PC32 MaterialTechniqueSet prefix traversal: 34 technique references, passes, vertex declarations, shader program bytes, argument arrays and literal constants.
- Logical virtual-block accounting and typed backward references to already parsed objects; top-level insert aliases for technique sets.
- Sequential supported prefix parsing and precise failure offsets. No D3D9 bytecode execution or shader conversion.
- 0.17.0 passed all four platform builds and 15 synthetic tests on each desktop OS. A local Windows test reported working navigation and wall collision.
- Retail Shipment FastFile inflation and catalog reading succeeded on 0.17.0 (540 records, including 164 technique sets); its world payload did not load. The current parser still requires retail validation.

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

Both Native build and Mobile build workflows are available from GitHub Actions via Run workflow. Pushes and pull requests no longer start a build automatically. Version 0.22.0 is unverified until manually compiled and tested.

## Validation checkpoint

Before adding more runtime features, run the manual Native build and Mobile build workflows and inspect the results. See [the validation checklist](docs/validation.md). No proprietary game data is needed for synthetic tests. Retail files, if available locally, should only be used as private read-only inputs.

0.22.0 adds bounded reference-name storage, transactional prefix failure reporting, graphics reference and shader-byte diagnostics, and systematic truncation/mutation checks. Original world loading is not validated.

## 0.19.0 graphics compatibility

IWI6 bitmap RGB, luminance-alpha, luminance and alpha decode to RGBA8 alongside BGRA/DXT. Decoders reject over-budget output before allocating. Resolved material metadata includes ordinary 2D bindings, texture semantic, sampler bits, name hash and technique-set name; normal/specular maps are metadata only. Unsupported unions remain untouched. Lightmap lookup uses remaining texture budget and moves the final copy where possible. GPU target allocation and copy-pass failure paths are hardened. No new build was started at the user's request; retail loading remains unverified.

## 0.20.0 texture runtime

Unsigned BC5/DXN (IWI6 format 14) decodes both channels to RGBA8. Optional positive-Z reconstruction and `--texture <file.iwi> --normal-preview` provide diagnostic diffuse lighting for BC5 normal maps, not full material normal mapping. Mip selection validates the entire file and may choose a lower existing level for budget-constrained material loading. GPU uploads deduplicate byte-identical textures within one scene using a hash plus exact equality. No persistent disk cache, full GPU mip chains or original game shader execution. No CI dispatched.

## 0.21.0 material preview

Shared Vulkan and Metal preview shaders use four texture samplers (albedo, lightmap, normal and reflection contribution). Normal maps use fixed tangent-space diagnostic lighting; reflection is a 2D RGB contribution map, not a cubemap or physically based reflection. Missing maps have neutral fallbacks and touch UI uses neutral maps. The generated `--material-demo` uses synthetic textures only; the mobile startup dialog offers Material test. Explicit `--normal-map` accepts BC5 IWI6, `--reflection-map` accepts supported IWI6. Auxiliary texture budget is 32 MiB on mobile, 64 MiB on desktop; only referenced material/lightmap slots are uploaded. Build and device tests not executed. No automatic builds.

## 0.22.0 preview quality

Low 50% / 30 FPS, Medium 75% / 30 FPS, High 100% / 60 FPS. Mobile startup offers a quality dialog (Medium default); desktop defaults High. `--quality low|medium|high`, `--render-scale 50..100`, `--fps 15..120`. Internal GPU color/depth targets are scaled and blitted to the swapchain; the touch overlay shares the scaled target. Unsupported target formats fall back to native resolution; allocation failures report an error. Frame pacing uses elapsed time, foreground resume invalidates size-dependent targets and resets timing/input. Auxiliary texture budget on mobile is 16/24/32 MiB, desktop 32/48/64 MiB. No measured power or FPS claims; no full device-loss recovery. Source only, manual builds unchanged.

## 0.23.0 adaptive preview

Mobile defaults to adaptive resolution, desktop to fixed. `--adaptive` / `--fixed-scale`, `--stats` for timing logs and desktop window title. Resolution changes by five percentage points after sustained frame work pressure, bounded at 50% and the selected profile ceiling; three fast windows are required for an increase. Timing is CPU/submission/wait elapsed time, not measured GPU execution. Mobile Graphics settings in the scene picker saves quality and adaptive mode in a small local graphics.cfg; CLI overrides are session-only. Loose image lookup is indexed and archive mounting deferred until necessary. Render-target allocation retries at reduced scale, and resume resets metrics/input/targets. No full GPU device-loss recovery; no hardware measurements or builds run.

## 0.24.0 startup texture streaming

For ordinary imported static previews, external material textures are resolved/decompressed on one background CPU worker after the GPU scene is initialized with fallback textures. A single decoded result is queued (up to 4 MiB), with at most 128 names and the remaining auxiliary budget. Main thread consumes at most one result per frame and owns GPU uploads. Embedded textures, explicit maps and lightmaps remain synchronous. `--no-stream` retains synchronous lookup; smoke runs remain deterministic. Backgrounding pauses new jobs; low-memory notification stops the optional stream and releases its GPU textures, switching to fallback until restart. This is initial scene-load streaming, not camera-distance mip residency or full device-loss recovery. Source-only; no build or runtime tests performed.

## 0.25.0 progressive residency

Static preview texture requests are ordered by aggregate index count, with deterministic name tie-breaking. The worker first tries compact decoded images up to 256 KiB using half its remaining budget, then attempts larger mip levels (up to 4 MiB) with the remaining budget. The main thread swaps in successful larger textures and releases replaced GPU handles. Accounting is conservative: the worker charges both decoded generations and the renderer requires room for a replacement before releasing the old one. Unreferenced streamed textures can be evicted during statistics collection; static batches normally keep their textures referenced. Low-memory cleanup still drops all optional streamed textures. Diagnostics report nominal decoded RGBA bytes, not driver VRAM or total memory. This is progressive startup residency, not a persistent disk cache, view-dependent streaming, full GPU mip chains or device-loss recovery. Source-only; no builds or tests executed.

## 0.26.0 disk texture cache

The optional static-preview texture worker stores decoded RGBA images in the local app preference directory (`texture-cache-v1`). Entries are keyed by source-content fingerprints, source length, decoder format version and requested output budget. Source bytes still have to be read; cache hits avoid decoding. Header, dimensions, payload size and non-cryptographic checksum are validated; malformed entries are discarded. The cache prunes oldest completed entries before writing, targeting 32 MiB on mobile / 128 MiB desktop and at most 256 completed entries. Writes publish by rename from unique temporary directories. This is a best-effort local cache, not a security boundary or multi-process hard quota; interrupted temporary writes may remain. `--no-cache` bypasses it. Nothing is uploaded or bundled with the project. Streamed GPU uploads reuse a cyclic transfer buffer with a nominal capacity of up to 4 MiB; memory-pressure handling releases optional textures, staging and targets, and requests a smaller render scale. Diagnostics count cache results and upload outcomes. Full GPU device recovery is not implemented. Source-only; no builds or tests executed.

## 0.27.0 — Advanced GPU Lifecycle & Cross-Platform Stability

Shared SDL GPU preview lifecycle now has a bounded, best-effort recreation path after rendering failures. Vulkan and Metal use the existing device/mesh initialization path; transient render targets and upload staging are invalidated on foreground resume. Existing CPU mesh and texture allocations may be retained, without duplication, within an estimated 16 MiB mobile / 32 MiB desktop snapshot budget. Larger previews drop the snapshot and cannot recreate their mesh device in this path. At most two recreation attempts per session; failed initialization stops the preview. Streaming restarts after successful initialization, using the existing source-validated disk cache when enabled. Memory pressure disables recreation and releases the optional CPU snapshot, streamed textures, staging and targets. Empty swapchains count as skipped frames, and logs identify the failure stage. This is not a guarantee of recovery from actual device loss, especially if the driver blocks during idle wait. No device tests or builds performed.
