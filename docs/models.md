# Static model preview

OpenIWEngine 0.6.0 implements an indexed SDL GPU mesh renderer (Vulkan or Metal) with depth testing and orbit projection. Shader binaries are the pinned SDL3 test cube shaders. The default mesh is synthetic; an imported OBJ uses only positions and face indices, with fan triangulation for convex polygons. Normals, UVs, animation, materials and original XModel binary structures are not parsed. The preview uses a vertex tint derived from an available supported IWI texture, not the original model material mapping.

OpenAssetTools independently supports exporting IW3 XModel to OBJ. Using a locally obtained game installation and the documented upstream Unlinker, export a static environmental prop to OBJ (see upstream model-format documentation). Select the local OBJ:

```sh
openiw-window --vulkan --model /path/to/prop.obj
```

On iOS select Metal, on Android use the separate asset-import activity for an OBJ file. On iOS place the OBJ in Documents/game-data/main before restarting the app. A model preview needs a working GPU backend; the CPU fallback does not render OBJ models. No original game models are distributed or included in test fixtures. Device and original resource compatibility are unverified.

Left touch zone is a logical (not drawn) orbit joystick. Drag on the right to rotate. Desktop mouse drag rotates and wheel zooms.

Linux CI additionally runs --gpu-smoke against a synthetic OBJ under Xvfb with Mesa's software Vulkan implementation, without silently falling back to the CPU preview. This is a pipeline execution check, not a physical GPU performance test.

## 0.7.0

The new pipeline replaces the sample color shaders with project-owned textured GLSL/MSL shaders. OBJ supports UV and normal indices. Static XMODEL_EXPORT v6 text is read directly, including per-corner normals/colors/UV and the first referenced material image name. Standalone D3DBSP v22 layered/simple draw geometry is parsed experimentally; no original FastFile world extraction, collision, entities or lighting simulation. Bounds and local indices are validated, and geometry is normalized for orbit preview. Only one texture is applied per mesh; it is selected from a matching IWD image when available or by --texture <local.iwi>. Unresolved imported materials use a generated checker, not an arbitrary game texture. It is not a full material system. Mobile imports accept .obj, .xmodel_export and .d3dbsp. A visible GPU-rendered orbit joystick is enabled on mobile and can be requested on desktop with --touch-ui. No original game fixtures are distributed.

## 0.8.0

OBJ `usemtl` groups and XMODEL_EXPORT v6 material IDs now create contiguous draw ranges. Each range can bind a separate IWI texture, using the material or exported texture basename for lookup in local loose images and IWD archives. OBJ MTL files are not parsed; full material semantics, blending, original lighting, and multi-layer maps are not implemented. A missing texture uses the checker fallback. An explicit `--texture` overrides all ranges. Standalone BSP retains a single fallback texture because its surface material mapping is not resolved. GPU texture upload is bounded to 64 MiB of material textures plus the fallback; CPU copies are released after successful GPU initialization. The CI fixture is generated geometry with two original synthetic 1x1 textures, not game data.

## 0.9.0

The experimental native-geometry preview accepts already-resolved IW3 binary vertex and index arrays. Use `openiw-window --native-vertices <local-buffer> --native-indices <local-buffer>` for XSurface data, or add `--world-vertices` for a GfxWorld vertex array. The arrays must already be correctly identified and resolved; these options do not locate the buffers in a FastFile. Indices must refer to the supplied vertex array. An optional local IWI texture can be selected with `--texture`. The native buffer path uses a single preview texture; original material links and lightmaps are not yet reconstructed. No game data is shipped.

## 0.10.0 direct binary experiment

`openiw-resources zone-model <local.ff>` attempts the restricted direct XModel loader. `openiw-window --zone-model <local.ff>` attempts to render the resulting mesh without an OBJ conversion. Unsupported layouts fail explicitly, rather than silently showing a test cube. This path is not a general retail XModel loader. Resolved GfxWorld and static instance APIs are separate building blocks, not a complete FastFile-to-world workflow. Material names remain hints to the existing IWI resolver; lightmap metadata is not rendered. No original game fixtures or new builds have been tested.

## 0.11.0 scene preview

`openiw-window --scene <local.oiws> --data <installation-root>` assembles a scene from already reconstructed logical blocks. Optional `--lightmap <local.iwi>` overrides the primary lightmap for all draw ranges for diagnostics. The OIWS format is project-specific, not supplied by the game. It requires external reconstruction of the blocks and the scene references; no general exporter from retail FastFile is implemented. See docs/resolved-scene.md. Original textures are resolved by local IWI names where available. Skinning, secondary lightmaps, original material state and full world traversal remain unsupported.

## 0.12.0

`openiw-resources zone-world <local.ff>` attempts the restricted direct world loader and prints its diagnostic. `openiw-window --zone-world <local.ff> --data <installation-root>` attempts preview without OIWS or OBJ when supported. The first unhandled top-level asset or unsupported nested field stops the loader. Do not interpret success on the synthetic test layout as proof of retail compatibility. Full original world placement, technique sets, XAnimParts, skinning, and embedded texture pixels remain unsupported. The primary lightmap path uses local IWI lookup and a white fallback. OIWS remains available as a separate diagnostic path.

## 0.13.0 exploration preview

Add `--explore` to a supported GPU preview. On desktop WASD moves the free camera, Q/E changes height, and mouse drag changes view. On touch devices the left control translates and right drag rotates. The camera starts at a fixed preview location outside the normalized geometry; no original spawn points, walking physics or gravity. Collision uses the visible triangle mesh, not original clipMap data. Unsupported direct zone records still fail explicitly. Embedded single-mip BGRA8 images and limited static inline models are supported by the experimental direct loader; no retail world has been verified.

## 0.14.0 walking preview

Use `openiw-window --navigation-demo` for the generated room, or add `--walk` to a supported imported scene. WASD and left touch move; mouse drag and right touch rotate the view. Gravity applies in preview units and vertical free flight is disabled in walking mode. Start selection uses a floor ray at the preview center and fails explicitly if unavailable. `--explore` retains free camera movement. `--wav <local.wav>` previews a user-provided WAV file. No original player, campaign logic or retail level validation is available.

## 0.15.0

The walking preview can use optional resolved collision triangles and generic scene start metadata from OIWS v2. Direct restricted FastFile loading can retain leading MapEnts metadata but does not automatically load retail clipMap. If no valid nearby floor exists for a start, the preview uses the existing center-floor check. Use `--orbit` to force orbit preview instead of automatic mobile walking; `--wav <file.wav> --spatial-audio` applies distance-based volume to a local WAV preview during exploration. This is not a full spatial audio system. Generated pose keys can be sampled by the internal animation API, but original XAnimParts playback and skinned deformation are not implemented.

## 0.16.0

Use `--choose-scene` to open a native SDL dialog listing up to six recent supported local imports under the selected data root (main and zone folders). FastFiles are explicitly experimental; selecting an unsupported one reports a diagnostic. The generated test room is also selectable. `--log <new-file.log>` captures up to roughly 1 MiB of SDL messages without truncating an existing file. `openiw-resources zone-audit <local.ff>` reports inflate, catalog, prefix, world and mesh stages, and exits nonzero at an unsupported or invalid stage. These commands are not proof of retail compatibility. Local WAV volume can be muted with M and restored with N in the preview.
