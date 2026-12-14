// SPDX-License-Identifier: GPL-3.0-only
#pragma once
#include "openiw/formats.hpp"
#include <istream>
#include <array>
namespace openiw {
struct Vertex { float x,y,z,r,g,b; float u{},v{}; };
struct Mesh { std::vector<Vertex> vertices; std::vector<std::uint32_t> indices; std::string texture_name; };
Mesh sample_mesh();
std::optional<Mesh> read_obj(std::istream& in);
bool normalize_mesh(Mesh& mesh);
std::optional<Mesh> read_xmodel_export(std::istream& in);
std::optional<Mesh> read_iw3_bsp(std::span<const std::uint8_t> bytes);
void tint_mesh(Mesh& mesh,const Texture& texture);
std::array<float,16> orbit_matrix(float yaw,float pitch,float aspect,float distance);
struct OrbitInput {
    bool active=false;
    float x=0,y=0;
    void set(float dx,float dy);
    void reset(){active=false;x=y=0;}
};
}
