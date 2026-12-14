// SPDX-License-Identifier: GPL-3.0-only
#pragma once
#include "openiw/formats.hpp"
#include <istream>
#include <array>
namespace openiw {
struct Vertex { float x,y,z,r,g,b; float u{},v{}; float light_u{},light_v{}; };
struct MeshRange { std::uint32_t first{},count{}; std::string material; std::uint8_t lightmap{255}; };
struct Mesh { std::vector<Vertex> vertices; std::vector<std::uint32_t> indices; std::string texture_name; std::vector<MeshRange> ranges; };
Mesh sample_mesh();
// Validate the full indexed draw contract before allocating graphics resources.
bool validate_mesh(const Mesh& mesh);
std::optional<Mesh> read_obj(std::istream& in);
void add_mesh_range(Mesh& mesh,std::uint32_t first,std::string material);
struct PreviewTransform {
    std::array<float,3> center{};
    float scale{1.f};
    std::array<float,3> apply(std::array<float,3> p)const;
    bool apply_to(Mesh& mesh)const;
};
bool normalize_mesh(Mesh& mesh,PreviewTransform* transform=nullptr);
std::optional<Mesh> read_xmodel_export(std::istream& in);
std::optional<Mesh> read_iw3_bsp(std::span<const std::uint8_t> bytes);
enum class NativeGeometryKind { xsurface, gfxworld };
// Already resolved native little-endian arrays, not a zone pointer walker.
std::optional<Mesh> read_native_geometry_raw(NativeGeometryKind kind,std::span<const std::uint8_t> vertices,std::span<const std::uint8_t> indices);
std::optional<Mesh> read_native_geometry(NativeGeometryKind kind,std::span<const std::uint8_t> vertices,std::span<const std::uint8_t> indices);
void tint_mesh(Mesh& mesh,const Texture& texture);
std::array<float,16> orbit_matrix(float yaw,float pitch,float aspect,float distance);
struct OrbitInput {
    bool active=false;
    float x=0,y=0;
    void set(float dx,float dy);
    void reset(){active=false;x=y=0;}
};
}
