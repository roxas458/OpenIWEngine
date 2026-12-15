# Third-party source provenance

## OpenAssetTools
- Upstream: https://github.com/Laupetin/OpenAssetTools
- Maintainers: Laupetin and upstream contributors
- Revision: e1e410b13757eaf7eb5fa8fce69d08928da4bab1
- License: GPL-3.0 (see upstream LICENSE and component notices)
- Integration: Git submodule at third_party/OpenAssetTools; no upstream history imported into this repository.
- Purpose: optional asset-format tooling; not linked to the runtime foundation.

All upstream copyright and license notices remain intact in their respective repositories. A full dependency and license audit is required before distributing combined binaries.

## Excluded engine source

KisakCOD is not imported: upstream access returned HTTP 451 with a DMCA block. No mirrors or alternate copies are used. Other reconstructed engines remain excluded pending provenance and license review.

## Native build dependencies

- miniz 3.0.2: https://github.com/richgel999/miniz/tree/293d4db1b7d0ffee9756d035b9ac6f7431ef8492 — upstream MIT license and notices, retained; used for ZIP reads and synthetic ZIP fixtures.
- SDL 3.2.10: https://github.com/libsdl-org/SDL/tree/877399b2b2cf21e67554ed9046410f268ce1d1b2 — zlib license, retained; static window and renderer dependency.
- Format research: OpenAssetTools pinned revision, src/ObjImage/Image/IwiTypes.h and IwiLoader.cpp; src/ZoneCommon/Game/IW3/ZoneConstantsIW3.h. Original byte-wise implementation limited to the documented fields and subset; no upstream code history rewritten.

CI packages include the project license and upstream license files. Corresponding source and build instructions are available through this repository and the pinned dependency revisions.

## GPU shaders

The build uses the pinned SDL3 test/testgpu/testgpu_spirv.h and testgpu_metallib.h shaders directly from SDL's dependency checkout. The corresponding upstream cube.glsl, cube.metal and license are retained at that revision. These shaders implement vertex-color rendering, not game material shaders.

## 0.7.0

The current mesh shaders are original project code in shaders/ and src/hardware.cpp. Earlier SDL example shader usage is retained in history. glslangValidator is a build-time tool, not linked to the application. IW3 BSP format research references are recorded in docs/architecture.md; XMODEL_EXPORT layout researched from the pinned OpenAssetTools writer. No upstream source copied into the new parsers.

## 0.8.0

IW3 zone metadata layout and reference categories researched from the pinned OpenAssetTools source files documented in docs/architecture.md. New parsing and rendering code is independently written; upstream authorship and licenses remain unchanged.

## 0.9.0

The native binary geometry field layout and packed UV representation were researched using the pinned OpenAssetTools IW3_Assets.h and CommonIW3.cpp. RawFile layout was researched using IW3_Assets.h and the corresponding zone code definition. The project implements its own bounded byte-wise decoders; all upstream notices are preserved.

## 0.10.0

PC IW3 layout facts and serialized traversal order were researched from the pinned OpenAssetTools IW3_Assets.h, XModel.txt, GfxWorld.txt and ZoneInputStream.cpp. No upstream source files were imported into the new runtime; existing submodule provenance and licenses remain intact.

## 0.11.0

Resolved asset layout research uses the pinned OpenAssetTools IW3_Assets.h and XModel zone schema. The new scene container, parsers and dual-sampler shaders are project code. Upstream attribution remains intact.

## 0.12.0

Restricted world, material and image traversal researched from the pinned OpenAssetTools schemas and PC32 layout. No third-party commit history, notices or license terms changed. Synthetic fixtures contain no game data.

## 0.13.0

- Bullet Physics 3.25, https://github.com/bulletphysics/bullet3/tree/2c204c49e56ed15ec5fcfa71d199ab6d6570b3f5 — zlib license for BulletCollision and LinearMath. Original notices retained; no Extras or examples are linked. The source is fetched by CMake at the pinned revision and its LICENSE.txt is included with packages.
- Embedded image and animation header layout facts researched from the pinned OpenAssetTools schemas and headers. New project code and synthetic fixtures do not contain original game assets.

## 0.14.0

The new preview controller uses the existing pinned Bullet Collision/LinearMath and SDL3 dependencies. Resolved clipMap, MapEnts and XAnimParts layout facts were researched from the pinned OpenAssetTools headers and schemas; original assets are not included. No third-party history or licensing changes.

## 0.15.0

MapEnts prefix and resolved clipMap metadata facts were researched from the pinned OpenAssetTools schema and IW3 headers. No upstream notices or dependency versions were changed. Tests use synthetic data only.

## 0.16.0

No dependency version or licensing change. The optional resolved clipMap MapEnts reference follows the PC32 layout in the pinned OpenAssetTools IW3_Assets.h. SDL3 graphics format and message-box APIs follow the already pinned SDL 3.2.10 headers.

## 0.18.0

PC32 graphics layout and stream allocation facts researched from pinned OpenAssetTools MaterialTechniqueSet.txt, IW3_Assets.h and zone loader sources. New bounded traversal code and synthetic fixtures are independently authored; no game shader bytecode is distributed.

0.19.0 IWI6 format and material semantic facts reference pinned OpenAssetTools IwiTypes.h, IwiLoader.cpp and IW3_Assets.h. No original assets or shader programs included.
