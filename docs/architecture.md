# Native architecture — 0.2.0

The core is an original C++20 implementation. Asset discovery traverses main/ and zone/ without following symbolic links, indexes relative paths and file sizes, and classifies extensions. Classification is not format validation; entries are sorted and searched by exact path. The current catalog is a metadata-only snapshot, not an archive reader or virtual mount system.

## IW3 formats
- .ff: FastFile zone container. Use the pinned OpenAssetTools Unlinker in list mode to inspect the contents of a locally supplied file.
- .iwd: archive container; recognition only. Future work: ZIP directory parsing, bounded decompression and virtual path resolution.
- .iwi: image container; recognition only. Future work: documented header parsing and texture conversion.

## Rendering boundary
Future rendering backends will consume engine-owned texture and mesh descriptors rather than proprietary packed structures. The resource layer will validate dimensions, formats and buffer sizes before a renderer accepts them. Renderer initialization, GPU upload, shaders and draw submission are future implementation tasks. No renderer is implemented in this release.

## Asset tooling
The separately compiled OpenAssetTools CLI is optional. Configure the CMake cache variables OPENIW_OAT_UNLINKER and OPENIW_OAT_ZONE and build target openiw-oat-list to run its documented --list mode. No extraction is requested. Upstream documentation and the pinned revision define supported formats; see THIRD_PARTY.md. Real game files are not included in CI.

## 0.3.0 implementation

VFS mounts ZIP-compatible IWD archives read-only, with 512 MiB per archive, 1 GiB total, 64 MiB per asset and entry-count caps. Later mounts override earlier ones. Paths use ASCII case folding, slash normalization, and rejection of absolute, empty, dot and parent components. Nothing is extracted to disk. Memory backing is intentionally simple and not suitable for a complete installation yet. Encrypted entries are rejected. Loose-file mounts are not implemented.

FastFile recognizes only IWffu100 + little-endian version 5, not payloads. IWI v6 decode accepts only 2D BGRA8, no mipmaps, no streaming, depth 1, exact size and bounded dimensions. DXT, wavelet, cube and volume images are not decoded. Synthetic fixtures validate behavior, not compatibility with shipped game archives.

SDL3 provides an ordinary window and renderer clear/present loop; the Vulkan probe requests a Vulkan-capable window and required instance extensions but creates no instance, device, swapchain or pipelines. CI exercises a hidden software frame with the dummy video driver; physical display and Vulkan are not tested.

## 0.4.0 mobile layer

The shared application links the native core, SDL3 and miniz. Android uses SDLActivity with a native shared entry library; iOS uses a statically linked SDL3 app bundle. SDL GPU manages the Vulkan/Metal device and swapchain, with a clear-only render pass. Touch and lifecycle handling are diagnostic. See mobile.md for limitations.
