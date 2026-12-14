# Mobile foundation 0.4.0

This is a native diagnostic application, not a game. It links the shared C++ asset catalog and miniz, uses SDL3 for lifecycle, input and rendering, and initializes a writable private game-data/main and game-data/zone directory through SDL_GetPrefPath. Game files are not included; no document picker or full import flow exists. Touches change the frame color. Background events pause the frame loop; device behavior is unverified.

SDL GPU requests Vulkan on Android and Metal on iOS, acquires a swapchain texture, clears it and submits a frame. If GPU initialization fails, SDL_Renderer is tried. No 3D geometry, shaders, game rendering or campaign support. Desktop can use --vulkan or --metal explicitly; CI smoke is software-only.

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
