// SPDX-License-Identifier: GPL-3.0-only
#pragma once
#include "openiw/mesh.hpp"
#include "openiw/navigation.hpp"
#include "openiw/preview.hpp"
#include <SDL3/SDL_gpu.h>
#include <map>
struct HardwareMesh {
    SDL_GPUDevice* gpu{};
    SDL_GPUBuffer* vertices{};
    SDL_GPUBuffer* indices{};
    SDL_GPUGraphicsPipeline* pipeline{};
    SDL_GPUTexture* depth{};
    SDL_GPUTexture* scaled_color{};
    SDL_GPUTextureFormat color_format{};
    unsigned scale_percent=100;
    bool presented=false;
    const char* failure_stage="none";
    std::uint64_t skipped_frames{},target_rebuilds{};
    bool scaling_available=true;
    unsigned target_scale=100;
    SDL_GPUTextureFormat depth_format{SDL_GPU_TEXTUREFORMAT_D16_UNORM};
    SDL_GPUTexture* albedo{};
    SDL_GPUTexture* ui_white{};
    SDL_GPUTexture* neutral_map{};
    SDL_GPUTexture* normal_map{};
    SDL_GPUTexture* reflection_map{};
    SDL_GPUBuffer* ui_vertices{};
    SDL_GPUSampler* sampler{};
    SDL_GPUSampler* light_sampler{};
    struct Batch{Uint32 first,count;SDL_GPUTexture* texture;SDL_GPUTexture* light;std::string material;};
    std::vector<Batch> batches;
    std::vector<SDL_GPUTexture*> material_textures;
    struct ResidentTexture {SDL_GPUTexture* texture{};std::size_t bytes{};};
    std::map<std::string,ResidentTexture> streamed_textures;
    std::size_t pinned_texture_bytes{},streamed_bytes{},peak_streamed_bytes{};
    std::size_t texture_upgrades{},texture_evictions{};
    SDL_GPUTransferBuffer* stream_staging{};
    std::size_t staging_capacity{},stream_uploads{},stream_upload_failures{};
    std::size_t stream_budget{},stream_limit{};
    Uint32 width{},height{},count{};
    SDL_GPUIndexElementSize index_size{SDL_GPU_INDEXELEMENTSIZE_32BIT};
    bool init(SDL_GPUDevice*, SDL_Window*, const openiw::Mesh&, const openiw::Texture&,const std::map<std::string,openiw::Texture>&,const std::map<unsigned,openiw::Texture>& lightmaps={},const openiw::Texture* normal=nullptr,const openiw::Texture* reflection=nullptr,std::size_t budget=openiw::preview_texture_budget(false));
    bool draw(SDL_Window*,float yaw,float pitch,float distance,bool touch_ui=false,float stick_x=0.f,float stick_y=0.f,const openiw::ExploreCamera* camera=nullptr);
    bool stream_texture(const std::string& name,const openiw::Texture& texture);
    void discard_streamed();
    void release_stream_staging();
    void evict_unused_streamed();
    void reset_targets();
    void release();
};
