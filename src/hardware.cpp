// SPDX-License-Identifier: GPL-3.0-only
#include "openiw/hardware.hpp"
#include <SDL3/SDL.h>
#include <cstring>
#include <cstddef>
#include "testgpu/testgpu_spirv.h"
#if defined(SDL_PLATFORM_APPLE)
#include <TargetConditionals.h>
#include "testgpu/testgpu_metallib.h"
#endif
namespace {
SDL_GPUShader* shader(SDL_GPUDevice* gpu,bool vertex){
    SDL_GPUShaderCreateInfo info{};
    info.stage=vertex?SDL_GPU_SHADERSTAGE_VERTEX:SDL_GPU_SHADERSTAGE_FRAGMENT;
    info.num_uniform_buffers=vertex?1:0;
#if defined(SDL_PLATFORM_APPLE)
    if(SDL_GetGPUShaderFormats(gpu)&SDL_GPU_SHADERFORMAT_METALLIB){
        info.format=SDL_GPU_SHADERFORMAT_METALLIB;
        info.code=vertex?cube_vert_metallib:cube_frag_metallib;
        info.code_size=vertex?cube_vert_metallib_len:cube_frag_metallib_len;
        info.entrypoint=vertex?"vs_main":"fs_main";
    }else
#endif
    {info.format=SDL_GPU_SHADERFORMAT_SPIRV;info.code=vertex?cube_vert_spv:cube_frag_spv;
     info.code_size=vertex?cube_vert_spv_len:cube_frag_spv_len;info.entrypoint="main";}
    return SDL_CreateGPUShader(gpu,&info);
}
bool upload(SDL_GPUDevice* gpu,SDL_GPUBuffer* dst,const void* bytes,Uint32 size){
    SDL_GPUTransferBufferCreateInfo ti{};ti.usage=SDL_GPU_TRANSFERBUFFERUSAGE_UPLOAD;ti.size=size;
    auto* transfer=SDL_CreateGPUTransferBuffer(gpu,&ti);if(!transfer)return false;
    void* mapped=SDL_MapGPUTransferBuffer(gpu,transfer,false);
    if(!mapped){SDL_ReleaseGPUTransferBuffer(gpu,transfer);return false;}
    std::memcpy(mapped,bytes,size);SDL_UnmapGPUTransferBuffer(gpu,transfer);
    auto* cmd=SDL_AcquireGPUCommandBuffer(gpu);
    if(!cmd){SDL_ReleaseGPUTransferBuffer(gpu,transfer);return false;}
    auto* pass=SDL_BeginGPUCopyPass(cmd);
    if(!pass){SDL_CancelGPUCommandBuffer(cmd);SDL_ReleaseGPUTransferBuffer(gpu,transfer);return false;}
    SDL_GPUTransferBufferLocation src{};src.transfer_buffer=transfer;
    SDL_GPUBufferRegion region{};region.buffer=dst;region.size=size;
    SDL_UploadToGPUBuffer(pass,&src,&region,false);SDL_EndGPUCopyPass(pass);
    bool ok=SDL_SubmitGPUCommandBuffer(cmd);SDL_ReleaseGPUTransferBuffer(gpu,transfer);return ok;
}
}
bool HardwareMesh::init(SDL_GPUDevice* device,SDL_Window* window,const openiw::Mesh& mesh){
    gpu=device;if(mesh.vertices.empty()||mesh.indices.empty())return false;
    count=static_cast<Uint32>(mesh.indices.size());
    SDL_GPUBufferCreateInfo vb{};vb.usage=SDL_GPU_BUFFERUSAGE_VERTEX;vb.size=static_cast<Uint32>(mesh.vertices.size()*sizeof(openiw::Vertex));
    SDL_GPUBufferCreateInfo ib{};ib.usage=SDL_GPU_BUFFERUSAGE_INDEX;ib.size=count*sizeof(std::uint32_t);
    vertices=SDL_CreateGPUBuffer(gpu,&vb);indices=SDL_CreateGPUBuffer(gpu,&ib);
    if(!vertices||!indices||!upload(gpu,vertices,mesh.vertices.data(),vb.size)||!upload(gpu,indices,mesh.indices.data(),ib.size))return false;
    auto* vs=shader(gpu,true);auto* fs=shader(gpu,false);
    if(!vs||!fs){if(vs)SDL_ReleaseGPUShader(gpu,vs);if(fs)SDL_ReleaseGPUShader(gpu,fs);return false;}
    SDL_GPUVertexBufferDescription desc{};desc.pitch=sizeof(openiw::Vertex);desc.input_rate=SDL_GPU_VERTEXINPUTRATE_VERTEX;
    SDL_GPUVertexAttribute attrs[2]{};
    attrs[0].format=SDL_GPU_VERTEXELEMENTFORMAT_FLOAT3;
    attrs[1].location=1;attrs[1].format=SDL_GPU_VERTEXELEMENTFORMAT_FLOAT3;attrs[1].offset=offsetof(openiw::Vertex,r);
    SDL_GPUColorTargetDescription color{};color.format=SDL_GetGPUSwapchainTextureFormat(gpu,window);
    SDL_GPUGraphicsPipelineCreateInfo p{};p.vertex_shader=vs;p.fragment_shader=fs;
    p.vertex_input_state={&desc,1,attrs,2};p.primitive_type=SDL_GPU_PRIMITIVETYPE_TRIANGLELIST;
    p.rasterizer_state.cull_mode=SDL_GPU_CULLMODE_NONE;p.multisample_state.sample_count=SDL_GPU_SAMPLECOUNT_1;
    p.depth_stencil_state.enable_depth_test=true;p.depth_stencil_state.enable_depth_write=true;
    p.depth_stencil_state.compare_op=SDL_GPU_COMPAREOP_LESS_OR_EQUAL;
    p.target_info.color_target_descriptions=&color;p.target_info.num_color_targets=1;
    p.target_info.has_depth_stencil_target=true;p.target_info.depth_stencil_format=SDL_GPU_TEXTUREFORMAT_D16_UNORM;
    pipeline=SDL_CreateGPUGraphicsPipeline(gpu,&p);
    SDL_ReleaseGPUShader(gpu,vs);SDL_ReleaseGPUShader(gpu,fs);return pipeline!=nullptr;
}
bool HardwareMesh::draw(SDL_Window* window,float yaw,float pitch,float distance){
    auto* cmd=SDL_AcquireGPUCommandBuffer(gpu);if(!cmd)return false;
    SDL_GPUTexture* swap=nullptr;Uint32 w=0,h=0;
    if(!SDL_WaitAndAcquireGPUSwapchainTexture(cmd,window,&swap,&w,&h)){SDL_CancelGPUCommandBuffer(cmd);return false;}
    if(!swap)return SDL_SubmitGPUCommandBuffer(cmd);
    if(!depth||width!=w||height!=h){
        if(depth)SDL_ReleaseGPUTexture(gpu,depth);
        SDL_GPUTextureCreateInfo d{};d.type=SDL_GPU_TEXTURETYPE_2D;d.format=SDL_GPU_TEXTUREFORMAT_D16_UNORM;
        d.usage=SDL_GPU_TEXTUREUSAGE_DEPTH_STENCIL_TARGET;d.width=w;d.height=h;d.layer_count_or_depth=1;
        d.num_levels=1;d.sample_count=SDL_GPU_SAMPLECOUNT_1;
        depth=SDL_CreateGPUTexture(gpu,&d);width=w;height=h;
    }
    if(!depth){SDL_SubmitGPUCommandBuffer(cmd);return false;}
    SDL_GPUColorTargetInfo color{};color.texture=swap;color.clear_color={.06f,.09f,.13f,1.f};
    color.load_op=SDL_GPU_LOADOP_CLEAR;color.store_op=SDL_GPU_STOREOP_STORE;
    SDL_GPUDepthStencilTargetInfo d{};d.texture=depth;d.clear_depth=1.f;d.cycle=true;
    d.load_op=SDL_GPU_LOADOP_CLEAR;d.store_op=SDL_GPU_STOREOP_DONT_CARE;
    d.stencil_load_op=SDL_GPU_LOADOP_DONT_CARE;d.stencil_store_op=SDL_GPU_STOREOP_DONT_CARE;
    auto m=openiw::orbit_matrix(yaw,pitch,float(w)/float(h?h:1),distance);
    SDL_PushGPUVertexUniformData(cmd,0,m.data(),sizeof(m));
    auto* pass=SDL_BeginGPURenderPass(cmd,&color,1,&d);
    if(!pass){SDL_SubmitGPUCommandBuffer(cmd);return false;}
    SDL_GPUBufferBinding vb{vertices,0},ib{indices,0};
    SDL_BindGPUGraphicsPipeline(pass,pipeline);SDL_BindGPUVertexBuffers(pass,0,&vb,1);
    SDL_BindGPUIndexBuffer(pass,&ib,SDL_GPU_INDEXELEMENTSIZE_32BIT);
    SDL_DrawGPUIndexedPrimitives(pass,count,1,0,0,0);SDL_EndGPURenderPass(pass);
    return SDL_SubmitGPUCommandBuffer(cmd);
}
void HardwareMesh::release(){
    if(!gpu)return;
    if(depth)SDL_ReleaseGPUTexture(gpu,depth);
    if(vertices)SDL_ReleaseGPUBuffer(gpu,vertices);
    if(indices)SDL_ReleaseGPUBuffer(gpu,indices);
    if(pipeline)SDL_ReleaseGPUGraphicsPipeline(gpu,pipeline);
    depth=nullptr;vertices=indices=nullptr;pipeline=nullptr;gpu=nullptr;
}
