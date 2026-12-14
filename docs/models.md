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
