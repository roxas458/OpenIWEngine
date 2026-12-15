// SPDX-License-Identifier: GPL-3.0-only
#pragma once
#include "openiw/mesh.hpp"
#include "openiw/zone.hpp"
#include <map>
namespace openiw {
struct ZoneAddress { unsigned block{}; std::uint32_t offset{}; };
// Bounded, lazily populated logical IW3 blocks. Serialized offsets are not host pointers.
class ZoneArena {
    std::array<std::uint32_t,9> sizes_{};
    std::array<Bytes,9> data_;
    std::map<std::uint32_t,std::uint32_t> aliases_;
    std::size_t budget_{},used_{};
public:
    explicit ZoneArena(std::array<std::uint32_t,9> sizes,std::size_t budget=128u*1024u*1024u):sizes_(sizes),budget_(budget){}
    std::optional<ZoneAddress> append(unsigned block,std::size_t alignment,std::span<const std::uint8_t> bytes);
    std::optional<std::span<const std::uint8_t>> resolve(std::uint32_t serialized,std::size_t length) const;
    bool patch_word(ZoneAddress address,std::size_t relative,std::uint32_t value);
    bool alias(std::uint32_t from,std::uint32_t to);
    [[nodiscard]] ZoneBlocks views() const;
    static std::uint32_t encode(ZoneAddress address);
};
struct Bone { std::uint16_t script_name{}; int parent{-1}; std::array<float,4> rotation{}; std::array<float,3> translation{}; };
struct NativeModel { std::string name; Mesh mesh; std::vector<Bone> bones; };
struct NativeImage { std::string name; std::uint16_t width{},height{},depth{}; unsigned semantic{},category{}; };
struct MaterialImageBinding { std::string name; std::uint32_t name_hash{}; std::uint8_t semantic{},sampler_state{}; };
struct NativeMaterial { std::string name,albedo; std::vector<std::string> images; std::vector<MaterialImageBinding> bindings; std::string technique_set; unsigned unsupported_bindings{}; };
struct AnimInfo { std::string name; unsigned frames{},bones{}; float fps{}; bool loop{}; };
struct AnimStreams { AnimInfo info; std::array<Bytes,7> arrays; std::vector<std::uint16_t> bone_ids; };
std::optional<AnimStreams> read_resolved_animation_streams(const ZoneArena&,std::uint32_t);
std::optional<AnimInfo> read_resolved_animation(const ZoneArena&,std::uint32_t);
std::optional<Texture> decode_embedded_image(std::span<const std::uint8_t> header,std::span<const std::uint8_t> payload);
std::optional<NativeImage> read_resolved_image(const ZoneArena&,std::uint32_t);
std::optional<NativeMaterial> read_resolved_material(const ZoneArena&,std::uint32_t);
std::optional<std::vector<Bone>> read_resolved_skeleton(const ZoneArena&,std::uint32_t);
struct WorldSurface { std::uint32_t first_vertex{},vertex_count{},first_index{},index_count{},material_ref{}; std::uint8_t lightmap{}; };
// Resolved block interface. No layout guessing or host ABI reinterpret_cast.
std::optional<NativeModel> read_resolved_xmodel(const ZoneArena& arena,std::uint32_t model_ref,bool normalize=true);
struct LightmapNames { std::string primary,secondary; };
std::optional<std::vector<LightmapNames>> read_resolved_lightmaps(const ZoneArena& arena,std::uint32_t array_ref,std::uint32_t count);
// Explicit resolved static placement records; caller is responsible for identifying the array.
bool append_static_instance(Mesh& world,NativeModel model,std::span<const std::uint8_t> placement);
std::optional<NativeModel> read_inline_model_payload(std::span<const std::uint8_t> payload,const std::array<std::uint32_t,9>& blocks,std::size_t& consumed,bool normalize=true);
bool append_resolved_static_instance(Mesh& world,const ZoneArena& arena,std::uint32_t instance_ref);
std::optional<Mesh> read_resolved_gfxworld(const ZoneArena& arena,std::uint32_t world_ref,std::uint32_t surfaces_ref,bool normalize=true);
struct SceneEntity { std::uint32_t id{}; std::map<std::string,std::string> properties; };
struct SceneStart { std::uint32_t entity{}; std::array<float,3> origin{}; float yaw{}; };
struct SceneSpec {
    std::uint32_t world{},surfaces{},instances{},instance_count{},lightmaps{},lightmap_count{};
    std::uint32_t clipmap{},map_entities{};
};
struct NativeScene { Mesh mesh; std::vector<LightmapNames> lightmaps; std::map<std::string,Texture> embedded; std::optional<Mesh> collision; std::vector<SceneEntity> entities; std::vector<SceneStart> starts; };
std::optional<NativeScene> assemble_resolved_scene(const ZoneArena&,const SceneSpec&);
// Experimental PC32 layout-based discovery from an already reconstructed root.
std::optional<NativeScene> assemble_resolved_world(const ZoneArena&,std::uint32_t world);
struct WorldReadResult { std::optional<NativeScene> scene; std::string diagnostic; };
WorldReadResult read_inline_world_zone(std::span<const std::uint8_t> zone);
WorldReadResult read_inline_world_fastfile(const std::filesystem::path& file);
std::optional<Bytes> read_fastfile_stream(const std::filesystem::path& file,std::size_t limit=128u*1024u*1024u);
std::optional<NativeScene> read_resolved_scene_file(const std::filesystem::path& file);
std::optional<NativeModel> read_inline_xmodel_fastfile(const std::filesystem::path& file);
std::optional<NativeModel> read_inline_xmodel_zone(std::span<const std::uint8_t> zone);
}
