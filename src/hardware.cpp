// SPDX-License-Identifier: GPL-3.0-only
#include "openiw/hardware.hpp"
#include <SDL3/SDL.h>
#include <cstring>
#include <cstddef>
#include <cmath>
#include <algorithm>
#include "mesh_shaders.hpp"
namespace {
const char* msl=R"MSL(
#include <metal_stdlib>
using namespace metal;
struct In {float3 p [[attribute(0)]];float3 c [[attribute(1)]];float2 uv [[attribute(2)]];float2 lm [[attribute(3)]];};
struct Out {float4 p [[position]];float3 c;float2 uv;float2 lm;};
vertex Out mesh_vs(In in [[stage_in]],constant float4x4& m [[buffer(0)]]) {
    Out o;o.p=m*float4(in.p,1);o.c=in.c;o.uv=in.uv;o.lm=in.lm;return o;
}
fragment float4 mesh_fs(Out in [[stage_in]],texture2d<float> tex [[texture(0)]],sampler smp [[sampler(0)]],texture2d<float> light [[texture(1)]],sampler ls [[sampler(1)]],texture2d<float> nm [[texture(2)]],sampler ns [[sampler(2)]],texture2d<float> rm [[texture(3)]],sampler rs [[sampler(3)]]) {
    float4 raw=nm.sample(ns,in.uv);
    float3 n=raw.xyz*2.0f-1.0f;
    n*=rsqrt(max(dot(n,n),1e-6f));
    float diffuse=clamp(dot(n,float3(.36f,.48f,.8f)),0.0f,1.0f);
    float factor=mix(1.0f,(.25f+.75f*diffuse)/.85f,raw.a);
    float3 base=tex.sample(smp,in.uv).rgb*in.c*light.sample(ls,in.lm).rgb;
    float3 reflected=rm.sample(rs,in.uv).rgb*.12f;
    return float4(clamp(base*factor+reflected,0.0f,1.0f),1.0f);
}
)MSL";
SDL_GPUShader* shader(SDL_GPUDevice* gpu,bool vertex){
    SDL_GPUShaderCreateInfo info{};
    info.stage=vertex?SDL_GPU_SHADERSTAGE_VERTEX:SDL_GPU_SHADERSTAGE_FRAGMENT;
    info.num_uniform_buffers=vertex?1:0;info.num_samplers=vertex?0:4;
    if(SDL_GetGPUShaderFormats(gpu)&SDL_GPU_SHADERFORMAT_MSL){
        info.format=SDL_GPU_SHADERFORMAT_MSL;info.code=reinterpret_cast<const Uint8*>(msl);
        info.code_size=std::strlen(msl);info.entrypoint=vertex?"mesh_vs":"mesh_fs";
    }else{
        info.format=SDL_GPU_SHADERFORMAT_SPIRV;info.code=vertex?mesh_vert:mesh_frag;
        info.code_size=vertex?sizeof(mesh_vert):sizeof(mesh_frag);info.entrypoint="main";
    }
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
bool upload_image(SDL_GPUDevice* gpu,SDL_GPUTexture* dst,const openiw::Texture& image,SDL_GPUTransferBuffer* staging=nullptr){
    if(image.rgba.empty()||image.rgba.size()>64u*1024u*1024u)return false;
    SDL_GPUTransferBufferCreateInfo t{};t.usage=SDL_GPU_TRANSFERBUFFERUSAGE_UPLOAD;t.size=static_cast<Uint32>(image.rgba.size());
    auto* transfer=staging?staging:SDL_CreateGPUTransferBuffer(gpu,&t);
    if(!transfer)return false;
    auto cleanup=[&](){if(!staging)SDL_ReleaseGPUTransferBuffer(gpu,transfer);};
    auto* p=SDL_MapGPUTransferBuffer(gpu,transfer,staging!=nullptr);
    if(!p){cleanup();return false;}
    std::memcpy(p,image.rgba.data(),image.rgba.size());SDL_UnmapGPUTransferBuffer(gpu,transfer);
    auto* cmd=SDL_AcquireGPUCommandBuffer(gpu);
    if(!cmd){cleanup();return false;}
    auto* pass=SDL_BeginGPUCopyPass(cmd);
    if(!pass){SDL_CancelGPUCommandBuffer(cmd);cleanup();return false;}
    SDL_GPUTextureTransferInfo source{};source.transfer_buffer=transfer;source.pixels_per_row=image.width;source.rows_per_layer=image.height;
    SDL_GPUTextureRegion region{};region.texture=dst;region.w=image.width;region.h=image.height;region.d=1;
    SDL_UploadToGPUTexture(pass,&source,&region,false);SDL_EndGPUCopyPass(pass);
    bool ok=SDL_SubmitGPUCommandBuffer(cmd);cleanup();return ok;
}
}
bool HardwareMesh::init(SDL_GPUDevice* device,SDL_Window* window,const openiw::Mesh& mesh,const openiw::Texture& image,const std::map<std::string,openiw::Texture>& materials,const std::map<unsigned,openiw::Texture>& lightmaps,const openiw::Texture* normal,const openiw::Texture* reflection,std::size_t budget){
    if(gpu)release();
    scaling_available=true;
    gpu=device;if(!gpu||!openiw::validate_mesh(mesh))return false;
    if(!SDL_GPUTextureSupportsFormat(gpu,SDL_GPU_TEXTUREFORMAT_R8G8B8A8_UNORM,SDL_GPU_TEXTURETYPE_2D,SDL_GPU_TEXTUREUSAGE_SAMPLER))return false;
    bool supported=false;
    for(auto format:{SDL_GPU_TEXTUREFORMAT_D16_UNORM,SDL_GPU_TEXTUREFORMAT_D32_FLOAT}){
        if(SDL_GPUTextureSupportsFormat(gpu,format,SDL_GPU_TEXTURETYPE_2D,SDL_GPU_TEXTUREUSAGE_DEPTH_STENCIL_TARGET)){
            depth_format=format;supported=true;break;
        }
    }
    if(!supported){SDL_Log("No supported depth texture format");return false;}
    count=static_cast<Uint32>(mesh.indices.size());
    SDL_GPUBufferCreateInfo vb{};vb.usage=SDL_GPU_BUFFERUSAGE_VERTEX;vb.size=static_cast<Uint32>(mesh.vertices.size()*sizeof(openiw::Vertex));
    std::vector<std::uint16_t> compact;
    index_size=SDL_GPU_INDEXELEMENTSIZE_32BIT;
    const void* index_data=mesh.indices.data();
    if(*std::max_element(mesh.indices.begin(),mesh.indices.end())<=65535u){
        compact.assign(mesh.indices.begin(),mesh.indices.end());
        index_size=SDL_GPU_INDEXELEMENTSIZE_16BIT;index_data=compact.data();
    }
    SDL_GPUBufferCreateInfo ib{};ib.usage=SDL_GPU_BUFFERUSAGE_INDEX;
    ib.size=count*(compact.empty()?sizeof(std::uint32_t):sizeof(std::uint16_t));
    vertices=SDL_CreateGPUBuffer(gpu,&vb);indices=SDL_CreateGPUBuffer(gpu,&ib);
    if(!vertices||!indices||!upload(gpu,vertices,mesh.vertices.data(),vb.size)||!upload(gpu,indices,index_data,ib.size))return false;
    if(!image.width||!image.height||image.rgba.size()!=std::size_t(image.width)*image.height*4)return false;
    SDL_GPUTextureCreateInfo tex{};tex.type=SDL_GPU_TEXTURETYPE_2D;tex.format=SDL_GPU_TEXTUREFORMAT_R8G8B8A8_UNORM;
    tex.usage=SDL_GPU_TEXTUREUSAGE_SAMPLER;tex.width=image.width;tex.height=image.height;tex.layer_count_or_depth=1;
    tex.num_levels=1;tex.sample_count=SDL_GPU_SAMPLECOUNT_1;
    albedo=SDL_CreateGPUTexture(gpu,&tex);
    SDL_GPUSamplerCreateInfo sample{};sample.min_filter=sample.mag_filter=SDL_GPU_FILTER_LINEAR;
    sample.address_mode_u=sample.address_mode_v=sample.address_mode_w=SDL_GPU_SAMPLERADDRESSMODE_REPEAT;
    sampler=SDL_CreateGPUSampler(gpu,&sample);
    if(!albedo||!sampler||!upload_image(gpu,albedo,image))return false;
    std::map<std::string,SDL_GPUTexture*> uploaded;
    // Per-initialization GPU cache: hash only selects candidates, exact bytes confirm equality.
    struct Cached {const openiw::Texture* source;SDL_GPUTexture* gpu_texture;};
    std::multimap<std::uint64_t,Cached> cache;
    auto hash=[](const openiw::Texture& t){
        std::uint64_t h=14695981039346656037ull;
        for(auto byte:t.rgba){h^=byte;h*=1099511628211ull;}
        return h;
    };
    cache.emplace(hash(image),Cached{&image,albedo});
    auto cached_upload=[&](const openiw::Texture& source)->SDL_GPUTexture*{
        if(!source.width||!source.height||source.rgba.size()!=std::size_t(source.width)*source.height*4)return nullptr;
        const auto key=hash(source);
        auto [begin,end]=cache.equal_range(key);
        for(auto it=begin;it!=end;++it){
            const auto& t=*it->second.source;
            if(t.width==source.width&&t.height==source.height&&t.rgba==source.rgba)return it->second.gpu_texture;
        }
        if(source.rgba.size()>budget)return nullptr;
        tex.width=source.width;tex.height=source.height;
        auto* texture=SDL_CreateGPUTexture(gpu,&tex);
        if(!texture)return nullptr;
        if(!upload_image(gpu,texture,source)){SDL_ReleaseGPUTexture(gpu,texture);return nullptr;}
        budget-=source.rgba.size();material_textures.push_back(texture);
        cache.emplace(key,Cached{&source,texture});return texture;
    };
    const auto original_budget=budget;
    // Reserve explicitly selected maps first. Only upload referenced material slots.
    normal_map=normal?cached_upload(*normal):nullptr;
    reflection_map=reflection?cached_upload(*reflection):nullptr;
    if((normal&&!normal_map)||(reflection&&!reflection_map))return false;
    for(const auto& range:mesh.ranges){
        if(!range.count||uploaded.contains(range.material))continue;
        auto found=materials.find(range.material);
        if(found!=materials.end()){
            if(auto* texture=cached_upload(found->second))uploaded.emplace(range.material,texture);
            else uploaded.emplace(range.material,albedo);
        }
    }
    std::map<unsigned,SDL_GPUTexture*> uploaded_light;
    sample.address_mode_u=sample.address_mode_v=sample.address_mode_w=SDL_GPU_SAMPLERADDRESSMODE_CLAMP_TO_EDGE;
    light_sampler=SDL_CreateGPUSampler(gpu,&sample);
    if(!light_sampler)return false;
    for(const auto& range:mesh.ranges){
        if(!range.count||range.lightmap>=255||uploaded_light.contains(range.lightmap))continue;
        auto found=lightmaps.find(range.lightmap);
        if(found!=lightmaps.end())uploaded_light.emplace(range.lightmap,cached_upload(found->second));
    }
    openiw::Texture white{1,1,{255,255,255,255}};
    tex.width=tex.height=1;
    ui_white=SDL_CreateGPUTexture(gpu,&tex);
    if(!ui_white||!upload_image(gpu,ui_white,white))return false;
    openiw::Texture black{1,1,{0,0,0,0}};
    neutral_map=SDL_CreateGPUTexture(gpu,&tex);
    if(!neutral_map||!upload_image(gpu,neutral_map,black))return false;
    if(!normal_map)normal_map=neutral_map;
    if(!reflection_map)reflection_map=neutral_map;
    stream_budget=stream_limit=budget;
    pinned_texture_bytes=image.rgba.size()+8+(original_budget-budget);
    SDL_Log("Auxiliary GPU texture bytes remaining: %zu; unique uploads: %zu",budget,material_textures.size());
    Uint32 expected=0;
    for(const auto& range:mesh.ranges){
        if(range.first!=expected||range.count%3||range.count>count-expected)return false;
        auto it=uploaded.find(range.material);
        auto* bound=it==uploaded.end()?albedo:it->second;
        auto lm=uploaded_light.find(range.lightmap);
        auto* light=lm==uploaded_light.end()||!lm->second?ui_white:lm->second;
        if(!range.count)continue;
        if(!batches.empty()&&batches.back().material==range.material&&batches.back().texture==bound&&batches.back().light==light&&batches.back().first+batches.back().count==range.first)
            batches.back().count+=range.count;
        else batches.push_back({range.first,range.count,bound,light,range.material});
        expected+=range.count;
    }
    if(batches.empty())batches.push_back({0,count,albedo,ui_white,mesh.texture_name});
    else if(expected!=count)return false;
    std::vector<openiw::Vertex> ui;
    constexpr unsigned slices=32;
    auto point=[](float a,float r,float shade){return openiw::Vertex{std::cos(a)*r,std::sin(a)*r,0.f,shade,shade,shade,.5f,.5f};};
    for(unsigned i=0;i<slices;++i){
        float a=float(i)*6.2831853f/slices,b=float(i+1)*6.2831853f/slices;
        ui.insert(ui.end(),{point(a,.79f,.50f),point(a,1.f,.50f),point(b,1.f,.50f),point(a,.79f,.50f),point(b,1.f,.50f),point(b,.79f,.50f)});
    }
    for(unsigned i=0;i<slices;++i){
        float a=float(i)*6.2831853f/slices,b=float(i+1)*6.2831853f/slices;
        ui.insert(ui.end(),{openiw::Vertex{0,0,0,.92f,.92f,.92f,.5f,.5f},point(a,1.f,.92f),point(b,1.f,.92f)});
    }
    SDL_GPUBufferCreateInfo ub{};ub.usage=SDL_GPU_BUFFERUSAGE_VERTEX;ub.size=static_cast<Uint32>(ui.size()*sizeof(openiw::Vertex));
    ui_vertices=SDL_CreateGPUBuffer(gpu,&ub);
    if(!ui_vertices||!upload(gpu,ui_vertices,ui.data(),ub.size))return false;
    auto* vs=shader(gpu,true);auto* fs=shader(gpu,false);
    if(!vs||!fs){SDL_Log("Shader creation failed: %s",SDL_GetError());if(vs)SDL_ReleaseGPUShader(gpu,vs);if(fs)SDL_ReleaseGPUShader(gpu,fs);return false;}
    SDL_GPUVertexBufferDescription desc{};desc.pitch=sizeof(openiw::Vertex);desc.input_rate=SDL_GPU_VERTEXINPUTRATE_VERTEX;
    SDL_GPUVertexAttribute attrs[4]{};
    attrs[0].format=SDL_GPU_VERTEXELEMENTFORMAT_FLOAT3;
    attrs[1].location=1;attrs[1].format=SDL_GPU_VERTEXELEMENTFORMAT_FLOAT3;attrs[1].offset=offsetof(openiw::Vertex,r);
    attrs[2].location=2;attrs[2].format=SDL_GPU_VERTEXELEMENTFORMAT_FLOAT2;attrs[2].offset=offsetof(openiw::Vertex,u);
    attrs[3].location=3;attrs[3].format=SDL_GPU_VERTEXELEMENTFORMAT_FLOAT2;attrs[3].offset=offsetof(openiw::Vertex,light_u);
    SDL_GPUColorTargetDescription color{};color_format=SDL_GetGPUSwapchainTextureFormat(gpu,window);color.format=color_format;
    SDL_GPUGraphicsPipelineCreateInfo p{};p.vertex_shader=vs;p.fragment_shader=fs;
    p.vertex_input_state={&desc,1,attrs,4};p.primitive_type=SDL_GPU_PRIMITIVETYPE_TRIANGLELIST;
    p.rasterizer_state.cull_mode=SDL_GPU_CULLMODE_NONE;p.multisample_state.sample_count=SDL_GPU_SAMPLECOUNT_1;
    p.depth_stencil_state.enable_depth_test=true;p.depth_stencil_state.enable_depth_write=true;
    p.depth_stencil_state.compare_op=SDL_GPU_COMPAREOP_LESS_OR_EQUAL;
    p.target_info.color_target_descriptions=&color;p.target_info.num_color_targets=1;
    p.target_info.has_depth_stencil_target=true;p.target_info.depth_stencil_format=depth_format;
    pipeline=SDL_CreateGPUGraphicsPipeline(gpu,&p);
    SDL_ReleaseGPUShader(gpu,vs);SDL_ReleaseGPUShader(gpu,fs);return pipeline!=nullptr;
}
bool HardwareMesh::draw(SDL_Window* window,float yaw,float pitch,float distance,bool touch_ui,float stick_x,float stick_y,const openiw::ExploreCamera* camera){
    presented=false;failure_stage="command buffer";
    if(!gpu||!pipeline)return false;
    auto* cmd=SDL_AcquireGPUCommandBuffer(gpu);if(!cmd)return false;
    SDL_GPUTexture* swap=nullptr;Uint32 w=0,h=0;
    failure_stage="swapchain acquisition";
    if(!SDL_WaitAndAcquireGPUSwapchainTexture(cmd,window,&swap,&w,&h)){SDL_CancelGPUCommandBuffer(cmd);return false;}
    if(!swap||!w||!h){++skipped_frames;failure_stage="empty swapchain submission";return SDL_SubmitGPUCommandBuffer(cmd);}
    if(!scaling_available)scale_percent=100;
    unsigned rw=openiw::scaled_extent(w,scale_percent),rh=openiw::scaled_extent(h,scale_percent);
    bool scaled=rw!=w||rh!=h;
    constexpr auto color_usage=SDL_GPU_TEXTUREUSAGE_COLOR_TARGET|SDL_GPU_TEXTUREUSAGE_SAMPLER;
    if(scaled&&!SDL_GPUTextureSupportsFormat(gpu,color_format,SDL_GPU_TEXTURETYPE_2D,color_usage)){
        SDL_Log("Scaled color target unsupported; using native resolution");
        scaling_available=false;scale_percent=100;rw=w;rh=h;scaled=false;
    }
    if(!depth||width!=rw||height!=rh||bool(scaled_color)!=scaled){
        failure_stage="render target allocation";
        SDL_GPUTextureCreateInfo d{};d.type=SDL_GPU_TEXTURETYPE_2D;d.format=depth_format;
        d.usage=SDL_GPU_TEXTUREUSAGE_DEPTH_STENCIL_TARGET;d.width=rw;d.height=rh;d.layer_count_or_depth=1;
        d.num_levels=1;d.sample_count=SDL_GPU_SAMPLECOUNT_1;
        auto* replacement=SDL_CreateGPUTexture(gpu,&d);
        SDL_GPUTexture* target=nullptr;
        if(scaled&&replacement){
            d.format=color_format;d.usage=color_usage;
            target=SDL_CreateGPUTexture(gpu,&d);
        }
        if(!replacement||(scaled&&!target)){
            if(replacement)SDL_ReleaseGPUTexture(gpu,replacement);
            if(target)SDL_ReleaseGPUTexture(gpu,target);
            SDL_Log("Render target allocation failed: %s",SDL_GetError());
            // Retry at reduced resolution on the next frame, without destroying the old targets.
            if(scaling_available&&scale_percent>50){scale_percent=std::max(50u,scale_percent-10u);++skipped_frames;return SDL_SubmitGPUCommandBuffer(cmd);}
            SDL_SubmitGPUCommandBuffer(cmd);return false;
        }
        reset_targets();depth=replacement;scaled_color=target;width=rw;height=rh;target_scale=scale_percent;++target_rebuilds;
        SDL_Log("Render targets: %ux%u (window %ux%u)",rw,rh,w,h);
    }
    SDL_GPUColorTargetInfo color{};color.texture=scaled?scaled_color:swap;color.clear_color={.06f,.09f,.13f,1.f};
    color.load_op=SDL_GPU_LOADOP_CLEAR;color.store_op=SDL_GPU_STOREOP_STORE;color.cycle=scaled;
    SDL_GPUDepthStencilTargetInfo d{};d.texture=depth;d.clear_depth=1.f;d.cycle=true;
    d.load_op=SDL_GPU_LOADOP_CLEAR;d.store_op=SDL_GPU_STOREOP_DONT_CARE;
    d.stencil_load_op=SDL_GPU_LOADOP_DONT_CARE;d.stencil_store_op=SDL_GPU_STOREOP_DONT_CARE;
    auto m=camera?camera->matrix(float(w)/float(h?h:1)):openiw::orbit_matrix(yaw,pitch,float(w)/float(h?h:1),distance);
    SDL_PushGPUVertexUniformData(cmd,0,m.data(),sizeof(m));
    failure_stage="scene render pass";
    auto* pass=SDL_BeginGPURenderPass(cmd,&color,1,&d);
    if(!pass){SDL_SubmitGPUCommandBuffer(cmd);return false;}
    SDL_GPUBufferBinding vb{vertices,0},ib{indices,0};
    SDL_BindGPUGraphicsPipeline(pass,pipeline);SDL_BindGPUVertexBuffers(pass,0,&vb,1);
    SDL_BindGPUIndexBuffer(pass,&ib,index_size);
    SDL_GPUTexture* previous=nullptr;SDL_GPUTexture* previous_light=nullptr;
    for(const auto& batch:batches){
        if(previous!=batch.texture||previous_light!=batch.light){SDL_GPUTextureSamplerBinding bindings[4]={{batch.texture,sampler},{batch.light,light_sampler},{normal_map,sampler},{reflection_map,sampler}};SDL_BindGPUFragmentSamplers(pass,0,bindings,4);previous=batch.texture;previous_light=batch.light;}
        SDL_DrawGPUIndexedPrimitives(pass,batch.count,1,batch.first,0,0);
    }
    SDL_EndGPURenderPass(pass);
    if(touch_ui){
        color.load_op=SDL_GPU_LOADOP_LOAD;color.cycle=false;d.cycle=false;
        // Clear depth for the overlay; preserve scene color.
        failure_stage="overlay render pass";
        auto* ui_pass=SDL_BeginGPURenderPass(cmd,&color,1,&d);
        if(!ui_pass){SDL_SubmitGPUCommandBuffer(cmd);return false;}
        SDL_BindGPUGraphicsPipeline(ui_pass,pipeline);
        SDL_GPUBufferBinding ui_binding{ui_vertices,0};SDL_BindGPUVertexBuffers(ui_pass,0,&ui_binding,1);
        SDL_GPUTextureSamplerBinding white_binding[4]={{ui_white,sampler},{ui_white,light_sampler},{neutral_map,sampler},{neutral_map,sampler}};SDL_BindGPUFragmentSamplers(ui_pass,0,white_binding,4);
        const float aspect=float(w)/float(h?h:1);
        const float radius=.17f,rx=radius/std::max(.1f,aspect);
        const std::array<float,16> ring{rx,0,0,0,0,radius,0,0,0,0,1,0,-.6f,-.5f,.1f,1};
        SDL_PushGPUVertexUniformData(cmd,0,ring.data(),sizeof(ring));
        SDL_DrawGPUPrimitives(ui_pass,192,1,0,0);
        const std::array<float,16> knob{rx*.38f,0,0,0,0,radius*.38f,0,0,0,0,1,0,-.6f+stick_x*rx*.65f,-.5f-stick_y*radius*.65f,.05f,1};
        SDL_PushGPUVertexUniformData(cmd,0,knob.data(),sizeof(knob));
        SDL_DrawGPUPrimitives(ui_pass,96,1,192,0);
        SDL_EndGPURenderPass(ui_pass);
    }
    if(scaled){
        SDL_GPUBlitInfo blit{};blit.source.texture=scaled_color;blit.source.w=rw;blit.source.h=rh;
        blit.destination.texture=swap;blit.destination.w=w;blit.destination.h=h;
        blit.load_op=SDL_GPU_LOADOP_DONT_CARE;blit.filter=SDL_GPU_FILTER_LINEAR;
        SDL_BlitGPUTexture(cmd,&blit);
    }
    failure_stage="frame submission";
    presented=SDL_SubmitGPUCommandBuffer(cmd);if(presented)failure_stage="none";return presented;
}
bool HardwareMesh::stream_texture(const std::string& name,const openiw::Texture& source){
    if(!gpu||name.empty()||!source.width||!source.height||
       source.rgba.size()!=std::size_t(source.width)*source.height*4||source.rgba.size()>stream_budget)return false;
    auto existing=streamed_textures.find(name);
    auto* previous=existing==streamed_textures.end()?albedo:existing->second.texture;
    if(existing!=streamed_textures.end()&&source.rgba.size()<=existing->second.bytes)return false;
    const auto needed=std::any_of(batches.begin(),batches.end(),[&](const auto& b){return b.material==name&&b.texture==previous;});
    if(!needed)return false;
    SDL_GPUTextureCreateInfo t{};t.type=SDL_GPU_TEXTURETYPE_2D;t.format=SDL_GPU_TEXTUREFORMAT_R8G8B8A8_UNORM;
    t.usage=SDL_GPU_TEXTUREUSAGE_SAMPLER;t.width=source.width;t.height=source.height;
    t.layer_count_or_depth=1;t.num_levels=1;t.sample_count=SDL_GPU_SAMPLECOUNT_1;
    auto* texture=SDL_CreateGPUTexture(gpu,&t);
    if(!texture){++stream_upload_failures;return false;}
    const auto size=source.rgba.size();
    if(size<=4u*1024u*1024u&&staging_capacity<size){
        SDL_GPUTransferBufferCreateInfo ci{};ci.usage=SDL_GPU_TRANSFERBUFFERUSAGE_UPLOAD;
        ci.size=static_cast<Uint32>(size);
        if(auto* replacement=SDL_CreateGPUTransferBuffer(gpu,&ci)){
            release_stream_staging();stream_staging=replacement;staging_capacity=size;
        }
    }
    auto* staging=staging_capacity>=size?stream_staging:nullptr;
    if(!upload_image(gpu,texture,source,staging)){++stream_upload_failures;SDL_ReleaseGPUTexture(gpu,texture);return false;}
    ++stream_uploads;
    if(existing==streamed_textures.end()){
        try{streamed_textures.emplace(name,ResidentTexture{texture,size});}
        catch(...){SDL_ReleaseGPUTexture(gpu,texture);return false;}
    }
    stream_budget-=size;streamed_bytes+=size;
    peak_streamed_bytes=std::max(peak_streamed_bytes,streamed_bytes);
    for(auto& batch:batches)if(batch.material==name&&batch.texture==previous)batch.texture=texture;
    if(existing!=streamed_textures.end()){
        stream_budget+=existing->second.bytes;streamed_bytes-=existing->second.bytes;
        SDL_ReleaseGPUTexture(gpu,previous);existing->second={texture,size};++texture_upgrades;
    }
    return true;
}
void HardwareMesh::evict_unused_streamed(){
    if(!gpu)return;
    for(auto it=streamed_textures.begin();it!=streamed_textures.end();){
        auto* texture=it->second.texture;
        if(std::any_of(batches.begin(),batches.end(),[&](const auto& b){return b.texture==texture;})){++it;continue;}
        stream_budget+=it->second.bytes;streamed_bytes-=it->second.bytes;
        SDL_ReleaseGPUTexture(gpu,texture);it=streamed_textures.erase(it);++texture_evictions;
    }
}
void HardwareMesh::release_stream_staging(){
    if(gpu&&stream_staging)SDL_ReleaseGPUTransferBuffer(gpu,stream_staging);
    stream_staging=nullptr;staging_capacity=0;
}
void HardwareMesh::discard_streamed(){
    if(!gpu)return;
    for(const auto& item:streamed_textures){
        auto* texture=item.second.texture;
        for(auto& b:batches)if(b.texture==texture)b.texture=albedo;
        SDL_ReleaseGPUTexture(gpu,texture);++texture_evictions;
    }
    streamed_textures.clear();stream_budget=stream_limit;streamed_bytes=0;release_stream_staging();
}
void HardwareMesh::reset_targets(){
    if(gpu&&depth)SDL_ReleaseGPUTexture(gpu,depth);
    if(gpu&&scaled_color)SDL_ReleaseGPUTexture(gpu,scaled_color);
    depth=scaled_color=nullptr;width=height=0;target_scale=100;
}
void HardwareMesh::release(){
    if(!gpu)return;
    reset_targets();discard_streamed();
    for(auto* tex:material_textures)SDL_ReleaseGPUTexture(gpu,tex);
    material_textures.clear();batches.clear();
    if(albedo)SDL_ReleaseGPUTexture(gpu,albedo);
    if(ui_white)SDL_ReleaseGPUTexture(gpu,ui_white);
    if(neutral_map)SDL_ReleaseGPUTexture(gpu,neutral_map);
    if(ui_vertices)SDL_ReleaseGPUBuffer(gpu,ui_vertices);
    if(sampler)SDL_ReleaseGPUSampler(gpu,sampler);
    if(light_sampler)SDL_ReleaseGPUSampler(gpu,light_sampler);
    if(vertices)SDL_ReleaseGPUBuffer(gpu,vertices);
    if(indices)SDL_ReleaseGPUBuffer(gpu,indices);
    if(pipeline)SDL_ReleaseGPUGraphicsPipeline(gpu,pipeline);
    depth=albedo=ui_white=neutral_map=normal_map=reflection_map=nullptr;sampler=light_sampler=nullptr;vertices=indices=ui_vertices=nullptr;pipeline=nullptr;gpu=nullptr;width=height=count=0;presented=false;stream_budget=stream_limit=0;
    pinned_texture_bytes=streamed_bytes=peak_streamed_bytes=texture_upgrades=texture_evictions=0;
    stream_uploads=stream_upload_failures=0;
    failure_stage="none";skipped_frames=target_rebuilds=0;
}
