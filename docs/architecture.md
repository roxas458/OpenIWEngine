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

## 0.5.0 preview and resource runtime

IWD is now file-backed (512 MiB per archive, 128 mounts, 64 MiB per asset); entries are indexed, archive size/timestamp and entry names rechecked on read. IWI v6 supports BGRA8 and DXT1/3/5 for 2D textures with validated mip lengths; only the highest-resolution mip is decoded. The CPU ray-cast cube uses a neutral generated checker or a supported local image. SDL GPU uploads the composed RGBA frame to a reusable texture and blits it to Vulkan/Metal; this is not GPU mesh rendering. The original model loader will require independently documented vertex/index layout, material references and zone relocation parsing. FastFile prefix inspection is limited to 4 KiB decompressed from at most 64 KiB input. It does not validate or parse a complete zone. Mobile import is a file-copy workflow, not a full game import or verified game compatibility.

## 0.6.0 hardware mesh path

Static geometry is normalized to a bounded unit-scale preview, uploaded once into vertex/index GPU buffers, and rendered with a depth target recreated on resize. The matrix is passed as a vertex uniform. SDL sample shaders render vertex colors, with a texture-derived tint only. OBJ parsing is a conversion bridge for upstream XModel exporters, not a native XModel loader. Bounded FastFile inflation validates a complete zlib stream but does not parse game-specific zone data. No original models or physical GPU tests are included in CI. A separate Linux software Vulkan smoke runs the indexed pipeline with a synthetic OBJ.

## 0.7.0 textured preview

Project GLSL is compiled to SPIR-V by glslangValidator, while SDL GPU compiles MSL on Metal. Static vertex/index buffers and one sampled texture are uploaded once. OBJ and XMODEL_EXPORT retain UVs, basic normal-derived vertex lighting and a single texture hint. D3DBSP reads bounded layered/simple triangle soup geometry; standalone files only. Raw IW3 XModel and XSurface are embedded in zones and require relocations and asset resolution, which are not implemented. References: https://wiki.zeroy.com/index.php?title=Call_of_Duty_4:_d3dbsp and https://snake-biscuits.github.io/bsp_tool/supported/cod_mw.html . Format facts only, no source code copied.

The mobile orbit control is rendered in a separate GPU pass using a small static circle mesh and white texture. The 3D model and albedo are uploaded once; no per-frame mesh upload is required.

## 0.8.0 zone metadata and material batching

Unsigned IW3 PC FastFiles can be inspected with `openiw-resources zone <file.ff>`. The catalog consumes a bounded decompressed prefix (16 MiB), parses the zone header, nine block sizes, script string entries and the serialized type/reference table. It validates reference descriptors (null, inline, insertion or in-bounds block offset), not actual pointed-to objects. The catalog does not validate the rest of the compressed stream or reconstruct its virtual blocks. Asset types 3, 4, 6 and 16 identify XModel, Material, Image and GfxWorld respectively. XSurface is nested in XModel and requires a field-level loader. This step is deliberately separate from actual deserialization, alias fixup, and asset dependency resolution. No original FastFile was used for tests. Research: pinned OpenAssetTools `ZoneLoaderFactoryIW3.cpp`, `ContentLoaderIW3.cpp`, `ZoneInputStream.cpp` and `IW3.h`.

Static previews have material ranges, independent texture bindings, per-mesh resource budgets and one archive index per load. The renderer avoids rebinding consecutive identical textures. Original GfxWorld, static model placement, lightmaps, and physical GPU profiling remain future work.

## 0.9.0 native binary geometry and deserialization

The new RawFile prefix reader consumes only leading inline records with inline name and buffer. Unknown asset types and unsupported reference variants stop traversal instead of guessing layout. Offset resolution works against caller-provided, already populated block spans; it does not recreate the original zone blocks. The new geometry decoder reads 32-byte packed XSurface vertices or 44-byte GfxWorld vertices and a separate little-endian 16-bit index array. It validates vertex counts, triangle counts, indices and finite position/UV values, retains vertex RGB and converts positions to preview coordinates. It does not resolve GfxWorld surface batches, static model placements, lightmap bindings or original materials. Reference layouts researched from the pinned OpenAssetTools IW3_Assets.h, RawFile.txt and CommonIW3.cpp. Synthetic fixtures are not proof of retail compatibility.

## 0.10.0 runtime boundaries

ZoneArena models nine logical blocks with per-block capacity, aligned appends, a combined memory budget and direct aliases. It is not a full replay of the original stream allocator, and its span views are invalidated by mutation. The resolved XModel reader uses the PC 32-bit 220-byte header and 56-byte XSurface layout, selects LOD0, follows references to already populated vertex/index arrays and resolves material name hints. GfxWorld surface assembly uses the leading world header and an explicitly supplied resolved surface array; automatic DPVS discovery and full GfxWorld deserialization are absent. Static model placement uses explicitly supplied resolved draw-instance records, before world normalization. Lightmap slots, UVs and image-name references are retained for later rendering; no lightmap GPU binding exists. The direct FastFile path is intentionally narrow: optional leading supported RawFile entries followed by one inline XModel without bones, deformed surfaces, collision records, external materials or other unsupported nested records. It rejects other layouts. No retail FastFile is supplied or validated. Format research: pinned OpenAssetTools IW3_Assets.h, XModel.txt, GfxWorld.txt and ZoneInputStream.cpp. New tests are synthetic and not executed in this revision.

## 0.11.0 asset relationships and scene assembly

The resolved asset readers consume explicit PC32 references in populated ZoneArena blocks. Material texture entries with color-map semantic 2 resolve ordinary 2D GfxImage names and dimensions; other material stages, water unions and embedded image pixel buffers are not decoded. XModel bone metadata includes script string IDs, relative parent indices and base-pose quaternion/translation. No animation evaluation or skinned vertex deformation is implemented. The restricted direct unsigned FastFile reader now accepts a single root bone and an inline array of null material handles, but still rejects unsupported nested layouts. Resolved GfxWorld, static model records and primary lightmap names can be assembled in one operation. This does not discover those records automatically in retail FastFiles. The renderer samples primary lightmap RGB via a second UV channel, multiplying the base color; this is a preview approximation, not an IW3 lighting reproduction. Missing maps bind white. Combined auxiliary material/lightmap GPU storage is capped at 64 MiB (fallback textures and geometry excluded). No performance benchmarks or new builds performed.

## 0.12.0 direct static-world experiment

The unsigned IW3 PC FastFile reader now inflates in 32 KiB chunks without keeping a second full compressed input buffer. It retains bounded decompressed bytes. The new restricted world traversal accepts optional leading supported RawFile entries followed by one inline PC32 GfxWorld. It consumes only the supported names, index array, inline lightmap references, surface headers, simple nested color-map materials/images and vertex array. The implementation uses researched 732-byte world layout assumptions, checked scratch-block allocations and patched internal logical offsets, not a byte-for-byte reconstruction of every original block or alias. It explicitly rejects unsupported branches such as cells, static model arrays, complex techniques, embedded image pixels and external aliases. GfxWorld root discovery is also available for already reconstructed blocks, including the static instance array; the direct inline path cannot yet load it. Lightmap primary names feed the existing local IWI texture lookup. Skeleton reading retains multiple inline bone records; pose interpolation is independent of retail XAnimParts and does not deform meshes. GPU indices use 16 bits when all indices fit. No compile, original FastFile validation or performance benchmarks performed. Layout references: pinned OpenAssetTools GfxWorld.txt, GfxImage.txt, Material.txt, XModel.txt, IW3_Assets.h and ZoneLoaderFactoryIW3.cpp.

## 0.13.0 scene exploration and direct resource extensions

The direct GfxWorld subset now accepts a bounded inline static draw-instance array with separately inline, supported XModel payloads, optional static bounds, and per-instance transforms. It rejects external aliases, unsupported nested models and unsupported world branches. It combines model geometry before world normalization. Embedded GfxImageLoadDef decoding is restricted to single-mip 2D D3DFMT_A8R8G8B8 (21), flags zero, depth one, exact payload size; no compressed embedded textures yet. Decoded images are keyed by name, capped at 32 MiB, and used in material/lightmap lookup. Resolved XAnimParts header reading validates name, frame rate and bone ID array; no packed animation stream playback or skinning. The navigation module links only BulletCollision and LinearMath, builds a static triangle BVH in normalized scene units and sweeps a small camera sphere. There is no gravity, ground controller, original collision map, gameplay simulation or spawn discovery. Camera exploration is a neutral scene inspection feature. New tests are synthetic and unexecuted. Format facts researched from pinned OpenAssetTools GfxWorld.txt, XModel.txt, XAnimParts.txt and IW3_Assets.h.
