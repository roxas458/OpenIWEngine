# 0.17.0 validation checkpoint

## Current state

The last reported successful complete build is 0.8.0. Versions 0.9.0–0.17.0 have accumulated uncompiled source changes. The current review is static, not evidence that the project compiles. Do not mark a feature as working until its build and relevant runtime checks pass.

## 1. Compile and run the synthetic suite

Open GitHub Actions, choose **Native build**, select main and Run workflow. It runs Windows/Linux compilation and CTest, plus Mesa software Vulkan smoke tests on Linux. Download the test report even if the run fails. Fix the earliest real error before adding features. Run **Mobile build** manually for Android/iOS after the native code is stable. Android APK and unsigned iOS IPA must be installed and tested separately; a successful compile is not a hardware test. iOS requires signing.

## 2. Verify neutral preview behavior

Use the generated navigation test room, ordinary static preview and synthetic material fixture. Check depth targets, resizing, input, camera restart, application suspension, local WAV playback and scene selection. No original data is necessary. Save the optional runtime log to a new .log path.

## 3. Private retail compatibility diagnostics

Use only legally obtained local files as read-only inputs. Run openiw-resources zone-audit on a local FastFile and save its console output. A failure at a stage is useful evidence of missing format support. It is not a reason to bypass file restrictions or pretend that the fallback preview is a real level. No original assets, binary game code, or extracted private resources should be uploaded to the repository.

## Exit criteria

- Native builds and all synthetic tests pass.
- Android and iOS build/package checks pass, and on-device preview behavior is recorded.
- Any first retail asset test has a reproducible diagnostic and explicitly reports supported/unsupported stages.
- Original world playback is not declared complete until actual files are validated.

Current checkpoint: validation candidate. Consult GitHub Actions for run results. Build success is not a retail or device test.

## 0.18.0 checkpoint

0.17.0 native CI: Windows and Linux 15/15 tests each, both Mesa Vulkan smoke checks passed. Android APK and unsigned ARM64 iOS IPA packaged. Local user reported successful Windows test room rendering, movement and wall collision. Local Shipment audit on 0.17.0: inflate OK (47,551,332 bytes), catalog OK (540 assets), prefix 0, first unsupported type 5. The 0.18.0 synthetic technique parser tests do not establish retail compatibility. Repeat the read-only zone-audit command on the same local file using the new binary and report the decoded count, offset and reason. No retail file is included in this repository.

## 0.18.1 checkpoint

0.18.0 Windows and Linux builds succeeded (16/16 CTest each); both Linux Vulkan smoke checks passed. Run: https://github.com/roxas458/OpenIWEngine/actions/runs/49364635351 . 0.18.1 adds parser hardening and tests. No retail retest has been received; no retail rendering claim is made. Mobile builds are not part of this checkpoint.

## 0.19.0 checkpoint

Source-only change. Build workflows remain workflow_dispatch-only on main; no new run requested. Added synthetic IWI bitmap and material metadata regression assertions; not executed. Vulkan/Metal runtime changes not verified on hardware. Original retail loading remains unverified.

## 0.20.0 checkpoint

Source-only change. Added BC5 endpoint/interpolation, edge crop, normal preview and mip selection regression assertions. No new builds or tests executed; hardware and retail compatibility unverified. Main workflows remain manual-only.

## 0.21.0 checkpoint

Source-only change. Four-sampler GLSL/MSL bindings and neutral fallback reviewed; added generated-map, budget and reference-lighting assertions. No shaders compiled, no tests run, no Android/iOS device validation. Original game material compatibility remains unverified.
A generated material-test Vulkan smoke step is configured for a future manual Native build run; it has not been dispatched.

## 0.22.0 checkpoint

Source-only change. Profile, extent, pacing and parsing assertions added. Manual Native build includes a scaled material preview smoke step. No builds dispatched, tests executed or device benchmarks collected. Mobile performance, energy savings and lifecycle behavior require real-device validation.

## 0.23.0 checkpoint

Source-only change. Added synthetic preferences, adaptive resolution bounds/hysteresis and frame metric assertions. No builds or tests executed; no actual FPS, GPU time, memory or power measurements. Vulkan/Metal and mobile lifecycle remain unverified on devices. Main workflow dispatch only.

## 0.24.0 checkpoint

Source-only change. Added deterministic CPU queue tests for cumulative limits, duplicate names, malformed output, cancellation. Synchronous smoke runs remain unchanged. Asynchronous uploads, background resume and low-memory cleanup require device validation. No CI dispatched or tests executed.

## 0.25.0 checkpoint

Source-only change. Added deterministic priority and progressive decoding tests. Existing manual build workflows remain workflow_dispatch-only. No tests, builds, driver memory measurements or performance benchmarks performed. Runtime mip replacements and low-memory cleanup need hardware validation.

## 0.26.0 checkpoint

Source-only change. Added synthetic disk-cache test covering persistence, content invalidation, corrupted-payload recovery and bounded completed-file pruning. Cache fingerprints and checksums are not cryptographic. No compilation, test execution, device benchmarking or actual GPU memory measurements. Main workflow dispatch only.

## 0.27.0 checkpoint

Source-only change. Added policy assertions for bounded snapshot accounting, suspended-state gating, attempt limits and memory-pressure disable. GPU device recreation, backgrounding and cached reload have not been tested on hardware. No compilation or tests executed. Main workflows remain workflow_dispatch-only.
