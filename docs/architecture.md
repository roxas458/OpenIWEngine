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
