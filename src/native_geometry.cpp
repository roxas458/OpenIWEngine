// SPDX-License-Identifier: GPL-3.0-only
#include "openiw/mesh.hpp"
#include <bit>
#include <cmath>
#include <algorithm>
namespace openiw {
namespace {
using Span=std::span<const std::uint8_t>;
std::uint16_t u16(Span b,std::size_t p){return std::uint16_t(b[p])|(std::uint16_t(b[p+1])<<8);}
std::uint32_t u32(Span b,std::size_t p){return std::uint32_t(u16(b,p))|(std::uint32_t(u16(b,p+2))<<16);}
float f32(Span b,std::size_t p){return std::bit_cast<float>(u32(b,p));}
float half(std::uint16_t h){
    unsigned exponent=(h>>10)&31,mantissa=h&1023;
    float value=exponent==31?std::bit_cast<float>(0x7f800000u|(mantissa<<13)):
        exponent==0?std::ldexp(float(mantissa),-24):std::ldexp(float(1024+mantissa),int(exponent)-25);
    return h&0x8000?-value:value;
}
}
std::optional<Mesh> read_native_geometry_raw(NativeGeometryKind kind,Span vertices,Span indices){
    const bool world=kind==NativeGeometryKind::gfxworld;
    const std::size_t stride=world?44:32;
    if(vertices.empty()||vertices.size()%stride||indices.empty()||indices.size()%6||
       vertices.size()/stride>500000||indices.size()/2>1500000)return std::nullopt;
    Mesh out;out.vertices.reserve(vertices.size()/stride);out.indices.reserve(indices.size()/2);
    for(std::size_t p=0;p<vertices.size();p+=stride){
        // Native GfxPackedVertex and GfxWorldVertex share position and RGBA fields.
        Vertex v{f32(vertices,p),f32(vertices,p+8),-f32(vertices,p+4),
            vertices[p+16]/255.f,vertices[p+17]/255.f,vertices[p+18]/255.f};
        if(world){v.u=f32(vertices,p+20);v.v=f32(vertices,p+24);v.light_u=f32(vertices,p+28);v.light_v=f32(vertices,p+32);}
        else {v.u=half(u16(vertices,p+22));v.v=half(u16(vertices,p+20));}
        if(!std::isfinite(v.x)||!std::isfinite(v.y)||!std::isfinite(v.z)||!std::isfinite(v.u)||!std::isfinite(v.v)||!std::isfinite(v.light_u)||!std::isfinite(v.light_v))return std::nullopt;
        out.vertices.push_back(v);
    }
    for(std::size_t p=0;p<indices.size();p+=2){
        const auto index=u16(indices,p);if(index>=out.vertices.size())return std::nullopt;
        out.indices.push_back(index);
    }
    return out;
}
std::optional<Mesh> read_native_geometry(NativeGeometryKind kind,Span vertices,Span indices){
    auto out=read_native_geometry_raw(kind,vertices,indices);
    if(!out||!normalize_mesh(*out))return std::nullopt;
    return out;
}
}
