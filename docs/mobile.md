# Mobile foundation 0.27.0

This is a native asset-preview application, not a game. The default GPU path renders indexed mesh geometry with depth testing via Vulkan/Metal. CPU texture preview is a fallback. Touch drag and a logical left joystick rotate the camera. Hardware behavior and original game resources remain unverified.

Android: after installing the debug APK, launch the separate "Import OpenIWEngine assets" icon, choose a local IWD, IWI, FF, OBJ, XMODEL_EXPORT or D3DBSP file through the system picker, and restart the main app. Imports are copied into private storage with a 512 MiB file limit. FF files are stored but not rendered. iOS: after launching a signed build, place local IWD/IWI/OBJ files under Files > On My iPhone > OpenIWEngine > game-data/main, FF under zone, then restart. No original data is bundled.

## Android (ARM64)
Install JDK 17, Gradle 8.9, Android SDK 35, NDK 27.2.12479018 and CMake 3.22.1. From repository root:
```sh
mkdir -p platform/android/.deps/notices
git clone --branch release-3.2.10 --depth 1 https://github.com/libsdl-org/SDL.git platform/android/.deps/SDL
git -C platform/android/.deps/SDL rev-parse HEAD
# Expected 877399b2b2cf21e67554ed9046410f268ce1d1b2
cp LICENSE NOTICE.md THIRD_PARTY.md platform/android/.deps/notices/
cp platform/android/.deps/SDL/LICENSE.txt platform/android/.deps/notices/SDL3-LICENSE.txt
git clone --branch 3.0.2 --depth 1 https://github.com/richgel999/miniz.git /tmp/openiw-miniz
cp /tmp/openiw-miniz/LICENSE platform/android/.deps/notices/miniz-LICENSE
cd platform/android
gradle :app:assembleDebug
```
APK: app/build/outputs/apk/debug/app-debug.apk. Debug signature only. GitHub Actions verifies the ARM64 shared-library entries.

## iOS (ARM64)
On macOS with Xcode:
```sh
cmake -S . -B build-ios -G Xcode -DCMAKE_SYSTEM_NAME=iOS -DCMAKE_OSX_SYSROOT=iphoneos -DCMAKE_OSX_ARCHITECTURES=arm64 -DCMAKE_OSX_DEPLOYMENT_TARGET=15.0 -DCMAKE_XCODE_ATTRIBUTE_CODE_SIGNING_ALLOWED=NO
cmake --build build-ios --config Release --target openiw-window
```
CI packages an unsigned device IPA with source license notices. This is not installable on a normal iPhone without appropriate signing and provisioning. No signing bypass is implemented. No physical device testing is performed in CI.

For local builds prepare the shader header with Python 3 and glslangValidator on the host: `python3 tools/compile-shaders.py generated/mesh_shaders.hpp`. CI does this automatically before cross-compilation.

Version 0.17.0 fixes the IPA packaging architecture check. Multiple materials are supported for static previews, with a bounded 64 MiB texture budget. The native app still does not load a playable world from FastFile. No original game assets are bundled.

Automatic GitHub Actions builds are disabled. The Native build and Mobile build workflows can still be dispatched manually. No 0.17.0 mobile validation has been performed.

Version 0.17.0 merges adjacent same-texture draw ranges in the current single-albedo pipeline. New runtime helpers are shared C++ code; mobile builds and performance have not been checked. Direct FastFile preview is a desktop command-line experiment for now.

Version 0.17.0 introduces dual-sampler preview shaders and a shared auxiliary GPU texture budget. The scene command-line path is experimental desktop tooling. Android/iOS builds and physical devices have not been validated; no automatic build is triggered.

The mesh backend can use 16-bit index buffers for eligible geometry. The direct FastFile world preview is currently a desktop CLI experiment. No mobile build or device performance test was run.

The shared C++ core now fetches pinned Bullet 3.25 and builds its collision and linear math libraries only. Mobile build notices include the upstream license. Navigation is exposed through the desktop --explore option; touch movement code exists but no mobile mode selector or device validation is included. No mobile performance claims are made.

For supported imported world previews, mobile attempts the walking controller and falls back to orbit mode if the floor start or collision initialization is unavailable. The left touch region has a dead zone and the right region controls view. Audio preview pauses when the app is suspended. No mobile builds or on-device tests were performed; no memory/performance benchmarks are claimed.

Android import accepts OIWS files in addition to existing formats. iOS users may place an OIWS in the app's local main folder. With no explicit scene argument, the newest supported regular scene file is selected, with path order breaking timestamp ties. This is automatic file selection, not a graphical scene picker. Imported supported worlds may use the walking preview. No mobile build or device test was run.

At ordinary mobile startup the native SDL message dialog offers recent imported scenes and a generated test room. If the dialog fails, the previous preview selection is used for supported non-FastFile imports. Android import filenames keep a sanitized readable basename and random suffix; previously imported UUID filenames remain accepted. The experimental FastFile choice reports unsupported input rather than silently substituting geometry. No physical mobile device validation has been performed.

0.17.0 is a validation candidate. Android and iOS hardware testing remains separate from package creation.

## 0.21.0 material test

Android arm64 (API 26+, Vulkan) and iOS arm64 (iOS 15+, Metal) share the C++ resource path. The native startup selector now offers Material test, which generates its textures locally without game files. Four-sampler shader paths use fixed tangent-space diagnostic lighting and an approximate 2D reflection contribution; they are not original material shaders. The auxiliary texture budget is 32 MiB on mobile (64 MiB desktop), excluding base texture, depth buffer, geometry, staging and other overhead. Touch overlay uses neutral maps. Android versionCode 22 and iOS bundle version 22. Neither platform was compiled or device-tested for 0.21.0. Manual-only workflows are retained.

## 0.22.0 quality profiles

Startup quality chooser: Low (50%, 30 FPS, 16 MiB auxiliary textures), Medium (75%, 30 FPS, 24 MiB, default), High (100%, 60 FPS, 32 MiB). Shared Vulkan/Metal color and depth target scaling, GPU blit, elapsed-time pacing, foreground target recreation and touch/timing reset. UI is scaled with scene. Actual refresh rate and device memory/power depend on the platform. This does not rebuild a lost GPU device. Android versionCode 23 and iOS bundle version 23. No compilation or hardware test performed.

## 0.23.0 adaptive preview

Quality and adaptive/fixed mode are saved locally using SDL's app preferences directory. Graphics settings is available in the startup scene picker; invalid or missing configuration uses defaults. Default mobile Medium, adaptive enabled. 50% minimum and selected profile ceiling, five-point steps; CPU/wait timing is a heuristic, not GPU profiling. Frame interval, FPS and work-time logs are emitted approximately once per second on mobile. Resume clears timing and invalidates transient targets. Allocation retries reduce scale; complete device-loss recovery and real-device validation are pending. Android versionCode 24 and iOS bundle version 24. No new builds.

## 0.24.0 streaming

Android and iOS share one CPU decoding worker and main-thread GPU upload. At most one ready decoded result (4 MiB maximum), up to 128 names and remaining auxiliary budget. Embedded and explicit resources still load synchronously. Pause new jobs in background, stop optional loading on low memory and restore fallback materials. The current read may complete before pause/stop. No full Vulkan/Metal device recreation or view-dependent eviction; no measured startup or memory results. Android versionCode 25, iOS bundle version 25. Manual-only builds.

## 0.25.0 residency

Shared Vulkan/Metal preview path uses prioritized coarse-to-fine texture loading within existing quality budgets. GPU swaps/releases occur on the main thread. Texture statistics report logical RGBA allocation sizes only, excluding driver overhead, geometry, staging and deferred destruction. Static scene textures stay pinned while referenced by batches; replaced or unreferenced streamed images are released. No view-dependent eviction or device profiling. Android versionCode 26 and iOS bundle version 26. No compilation or device testing.

## 0.26.0 cache and memory pressure

Local decoded texture cache targets 32 MiB of completed files on Android/iOS (128 MiB desktop), at most 256 completed entries, with version/content/budget keys. It is an optional cache of locally supplied images; source reads remain necessary. Streaming reuses up to 4 MiB nominal transfer-buffer capacity with SDL cycling; actual driver allocations can be larger. On memory pressure, stop streaming, release optional GPU textures and transfer buffer, recreate transient targets at reduced requested scale if supported. Fixed-scale users can also receive this emergency reduction; adaptive users can subsequently recover quality. Android versionCode 27 and iOS bundle version 27. No new builds or device tests.

## 0.27.0 — Advanced GPU Lifecycle & Cross-Platform Stability

Shared SDL GPU preview lifecycle now has a bounded, best-effort recreation path after rendering failures. Vulkan and Metal use the existing device/mesh initialization path; transient render targets and upload staging are invalidated on foreground resume. Existing CPU mesh and texture allocations may be retained, without duplication, within an estimated 16 MiB mobile / 32 MiB desktop snapshot budget. Larger previews drop the snapshot and cannot recreate their mesh device in this path. At most two recreation attempts per session; failed initialization stops the preview. Streaming restarts after successful initialization, using the existing source-validated disk cache when enabled. Memory pressure disables recreation and releases the optional CPU snapshot, streamed textures, staging and targets. Empty swapchains count as skipped frames, and logs identify the failure stage. This is not a guarantee of recovery from actual device loss, especially if the driver blocks during idle wait. No device tests or builds performed.
Android versionCode 28, iOS bundle version 28. Manual-only builds.
