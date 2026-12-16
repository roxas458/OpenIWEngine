// SPDX-License-Identifier: GPL-3.0-only
#include <SDL3/SDL.h>
#include <SDL3/SDL_main.h>
#include <SDL3/SDL_gpu.h>
#include "openiw/assets.hpp"
#include "openiw/preview.hpp"
#include "openiw/texture_stream.hpp"
#include "openiw/texture_cache.hpp"
#include <memory>
#include "openiw/hardware.hpp"
#include <algorithm>
#include <atomic>
#include <cmath>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <string_view>
#include <optional>
#include <map>
#include <set>
#include <sstream>
#include <mutex>
#include <cstdlib>
#include <charconv>
#include <cstdio>
#include "openiw/zone.hpp"
#include "openiw/iw3_runtime.hpp"
#include "openiw/audio.hpp"

namespace {
std::atomic_bool suspended{false};
std::atomic_uint resume_generation{0};
std::atomic_bool memory_pressure{false};
bool lifecycle(void*,SDL_Event* e){
    if(e->type==SDL_EVENT_WILL_ENTER_BACKGROUND||e->type==SDL_EVENT_DID_ENTER_BACKGROUND)suspended=true;
    if(e->type==SDL_EVENT_LOW_MEMORY)memory_pressure=true;
    if(e->type==SDL_EVENT_DID_ENTER_FOREGROUND){++resume_generation;suspended=false;}
    return true;
}
namespace fs=std::filesystem;
struct LogFile {
    std::ofstream out;
    SDL_LogOutputFunction previous{};
    void* previous_data{};
    std::mutex mutex;
    std::size_t written{};
    bool installed{};
    static void SDLCALL callback(void* data,int category,SDL_LogPriority priority,const char* message){
        auto& self=*static_cast<LogFile*>(data);
        {
            std::lock_guard<std::mutex> lock(self.mutex);
            if(self.written<1024u*1024u&&message){
                auto length=std::min<std::size_t>(std::strlen(message),4096);
                self.out<<category<<':'<<int(priority)<<' ';
                self.out.write(message,static_cast<std::streamsize>(length));self.out<<'\n';self.out.flush();
                self.written+=length+32;
            }
        }
        if(self.previous)self.previous(self.previous_data,category,priority,message);
    }
    bool open(const fs::path& path){
        std::error_code ec;
        // Never truncate an existing user file, or follow a pre-existing symlink.
        if(path.extension()!=".log"||fs::exists(fs::symlink_status(path,ec)))return false;
        out.open(path,std::ios::out|std::ios::app);
        if(!out)return false;
        SDL_GetLogOutputFunction(&previous,&previous_data);
        SDL_SetLogOutputFunction(callback,this);installed=true;return true;
    }
    ~LogFile(){if(installed)SDL_SetLogOutputFunction(previous,previous_data);}
};
struct SceneChoice {fs::path file;fs::file_time_type stamp;};
std::vector<SceneChoice> scene_choices(const fs::path& root,bool include_zones){
    std::vector<SceneChoice> result;
    for(const auto& dir:{root/"main",root/"zone"}){
        if(dir==root/"zone"&&!include_zones)continue;
        std::error_code ec;fs::directory_iterator it(dir,ec),end;
        while(!ec&&it!=end&&result.size()<512){
            auto p=it->path();auto ext=p.extension();std::error_code status;
            bool allowed=dir==root/"zone"?ext==".ff":(ext==".obj"||ext==".xmodel_export"||ext==".d3dbsp"||ext==".oiws");
            if(allowed&&fs::is_regular_file(it->symlink_status(status))&&!status){
                auto stamp=it->last_write_time(status);
                if(!status)result.push_back({std::move(p),stamp});
            }
            it.increment(ec);
        }
    }
    std::sort(result.begin(),result.end(),[](const auto& a,const auto& b){return a.stamp==b.stamp?a.file<b.file:a.stamp>b.stamp;});
    return result;
}
int select_scene(const std::vector<SceneChoice>& choices,bool settings_menu){
    constexpr int demo_id=-2,close_id=-3,material_id=-5;
    auto n=std::min<std::size_t>(choices.size(),6);
    std::vector<std::string> labels;labels.reserve(n);
    for(std::size_t i=0;i<n;++i){
        auto u=choices[i].file.filename().u8string();
        std::string name(reinterpret_cast<const char*>(u.data()),u.size());
        for(auto& c:name)if(static_cast<unsigned char>(c)<32)c=' ';
        // Keep UTF-8 filenames intact; Android imported labels are bounded by the importer.
        labels.push_back(std::move(name)+(choices[i].file.extension()==".ff"?" (experimental)":""));
    }
    std::vector<SDL_MessageBoxButtonData> buttons;
    for(std::size_t i=0;i<n;++i)buttons.push_back({0,static_cast<int>(i),labels[i].c_str()});
    buttons.push_back({SDL_MESSAGEBOX_BUTTON_RETURNKEY_DEFAULT,demo_id,"Test room"});
    buttons.push_back({0,material_id,"Material test"});
    if(settings_menu)buttons.push_back({0,-6,"Graphics settings"});
    buttons.push_back({SDL_MESSAGEBOX_BUTTON_ESCAPEKEY_DEFAULT,close_id,"Close"});
    SDL_MessageBoxData dialog{};
    dialog.flags=SDL_MESSAGEBOX_INFORMATION;dialog.title="OpenIWEngine — Scene selection";
    dialog.message="Recent local imports (up to six). FastFile support is experimental.";
    dialog.numbuttons=static_cast<int>(buttons.size());dialog.buttons=buttons.data();
    int choice=close_id;
    if(!SDL_ShowMessageBox(&dialog,&choice)){SDL_Log("Scene selector unavailable: %s",SDL_GetError());return -4;}
    return choice;
}
openiw::PreviewPreferences select_quality(openiw::PreviewPreferences prefs){
    const SDL_MessageBoxButtonData buttons[]={{0,0,"Low (50%, 30 FPS)"},{0,1,"Medium (75%, 30 FPS)"},{0,2,"High (100%, 60 FPS)"},{0,3,"Toggle adaptive resolution"},{SDL_MESSAGEBOX_BUTTON_ESCAPEKEY_DEFAULT,4,"Done"}};
    for(;;){
        std::string message="Current: "+std::string(openiw::quality_name(prefs.quality))+(prefs.adaptive?" / adaptive":" / fixed");
        SDL_MessageBoxData dialog{};dialog.flags=SDL_MESSAGEBOX_INFORMATION;
        dialog.title="OpenIWEngine — Graphics";dialog.message=message.c_str();
        dialog.numbuttons=5;dialog.buttons=buttons;
        int selected=-1;
        if(!SDL_ShowMessageBox(&dialog,&selected)||selected<0||selected>=4)return prefs;
        if(selected==3)prefs.adaptive=!prefs.adaptive;
        else prefs.quality=static_cast<openiw::PreviewQuality>(selected);
    }
}
fs::path preferences_path(){
    char* path=SDL_GetPrefPath("OpenIWEngine","OpenIWEngine");
    if(!path)return {};
    fs::path file=fs::path(path)/"graphics.cfg";SDL_free(path);return file;
}
std::optional<openiw::PreviewPreferences> load_preferences(const fs::path& path){
    if(path.empty())return std::nullopt;
    std::error_code ec;auto size=fs::file_size(path,ec);
    if(ec||size>64||!size)return std::nullopt;
    std::ifstream in(path,std::ios::binary);std::string bytes(static_cast<std::size_t>(size),' ');
    if(!in.read(bytes.data(),static_cast<std::streamsize>(bytes.size())))return std::nullopt;
    return openiw::decode_preferences(bytes);
}
void save_preferences(const fs::path& path,openiw::PreviewPreferences prefs){
    if(path.empty())return;
    std::ofstream out(path,std::ios::binary|std::ios::trunc);
    out<<openiw::encode_preferences(prefs);out.close();
    if(!out)SDL_Log("Could not save graphics settings");
}
fs::path local_data(){
#if defined(SDL_PLATFORM_IOS)
    const char* path=SDL_GetUserFolder(SDL_FOLDER_DOCUMENTS);
#else
    char* path=SDL_GetPrefPath("OpenIWEngine","OpenIWEngine");
#endif
    if(!path)return {};
    fs::path root=fs::path(path)/"game-data";
#if !defined(SDL_PLATFORM_IOS)
    SDL_free(path);
#endif
    std::error_code ec;fs::create_directories(root/"main",ec);fs::create_directories(root/"zone",ec);
    SDL_Log("Data directory: %s",root.string().c_str());return root;
}
openiw::Texture preview_asset(const fs::path& root){
    if(root.empty())return openiw::checker_texture();
    const auto catalog=openiw::scan_assets(root);
    for(const auto& item:catalog.entries){
        if(item.kind==openiw::AssetKind::image && item.bytes<=64u*1024u*1024u){
            std::ifstream in(root/item.path,std::ios::binary);
            openiw::Bytes b(static_cast<std::size_t>(item.bytes));
            if(in.read(reinterpret_cast<char*>(b.data()),static_cast<std::streamsize>(b.size())))
                if(auto t=openiw::decode_iwi6(b)){SDL_Log("Preview: %s",item.path.c_str());return std::move(*t);}
        }
    }
    unsigned attempts=0;
    for(const auto& item:catalog.entries){
        if(item.kind!=openiw::AssetKind::iwd_archive)continue;
        openiw::Vfs vfs;std::string error;
        if(!vfs.mount_iwd(root/item.path,error))continue;
        for(const auto& name:vfs.names()){
            if(!name.ends_with(".iwi"))continue;
            if(++attempts>256)return openiw::checker_texture();
            if(auto b=vfs.read(name))if(auto t=openiw::decode_iwi6(*b)){
                SDL_Log("Preview: %s",name.c_str());return std::move(*t);
            }
        }
    }
    return openiw::checker_texture();
}
std::optional<openiw::Texture> read_image(const fs::path& path,std::size_t budget=64u*1024u*1024u,bool fit=false,openiw::TextureDiskCache* cache=nullptr){
    std::error_code ec;
    auto size=fs::file_size(path,ec);
    if(ec||size>64u*1024u*1024u)return std::nullopt;
    std::ifstream in(path,std::ios::binary);openiw::Bytes bytes(static_cast<std::size_t>(size));
    if(!in.read(reinterpret_cast<char*>(bytes.data()),static_cast<std::streamsize>(bytes.size())))return std::nullopt;
    if(cache&&fit)return cache->decode(bytes,budget);
    return openiw::decode_iwi6_with_options(bytes,{budget,0,fit,false});
}
// File catalog and archive handles are confined to the calling thread.
class TextureLookup {
    fs::path root_;
    std::multimap<std::string,fs::path> loose_;
    std::vector<fs::path> archives_;
    openiw::Vfs vfs_;
    bool mounted_=false;
public:
    explicit TextureLookup(fs::path root):root_(std::move(root)){
        if(root_.empty())return;
        auto catalog=openiw::scan_assets(root_);
        for(const auto& item:catalog.entries){
            if(item.kind==openiw::AssetKind::image){
                auto key=openiw::virtual_path("images/"+fs::path(item.path).filename().string());
                if(key)loose_.emplace(*key,root_/item.path);
            }else if(item.kind==openiw::AssetKind::iwd_archive)archives_.push_back(root_/item.path);
        }
    }
    std::optional<openiw::Texture> read(const std::string& name,std::size_t budget,openiw::TextureDiskCache* cache=nullptr){
        if(root_.empty()||budget<4)return std::nullopt;
        std::string portable=name;std::replace(portable.begin(),portable.end(),'\\','/');
        auto stem=fs::path(portable).stem().string();
        if(stem.empty())return std::nullopt;
        auto key=openiw::virtual_path("images/"+stem+".iwi");
        if(!key)return std::nullopt;
        auto [first,last]=loose_.equal_range(*key);
        for(auto it=first;it!=last;++it)if(auto image=read_image(it->second,budget,true,cache))return image;
        if(!mounted_){
            mounted_=true;
            for(const auto& archive:archives_){std::string error;vfs_.mount_iwd(archive,error);}
        }
        if(auto data=vfs_.read(*key))return cache?cache->decode(*data,budget):openiw::decode_iwi6_with_options(*data,{budget,0,true,false});
        return std::nullopt;
    }
};
std::map<std::string,openiw::Texture> material_images(const fs::path& root,const openiw::Mesh& mesh,std::size_t budget=64u*1024u*1024u){
    std::map<std::string,openiw::Texture> result;
    if(root.empty()||!budget)return result;
    std::set<std::string> names;
    for(const auto& range:mesh.ranges)if(!range.material.empty())names.insert(range.material);
    if(names.empty()&&!mesh.texture_name.empty())names.insert(mesh.texture_name);
    if(names.empty())return result;
    TextureLookup lookup(root);
    unsigned attempted=0;
    for(const auto& name:names){
        if(++attempted>128||budget<4)break;
        if(auto image=lookup.read(name,budget)){
            budget-=image->rgba.size();result.emplace(name,std::move(*image));
        }
    }
    return result;
}
struct GpuImage {
    SDL_GPUDevice* gpu{}; SDL_GPUTexture* image{}; SDL_GPUTransferBuffer* transfer{};
    bool init(SDL_GPUDevice* d){
        gpu=d;SDL_GPUTextureCreateInfo ci{};
        ci.type=SDL_GPU_TEXTURETYPE_2D;ci.format=SDL_GPU_TEXTUREFORMAT_R8G8B8A8_UNORM;
        ci.usage=SDL_GPU_TEXTUREUSAGE_SAMPLER;ci.width=openiw::preview_width;ci.height=openiw::preview_height;
        ci.layer_count_or_depth=1;ci.num_levels=1;ci.sample_count=SDL_GPU_SAMPLECOUNT_1;
        image=SDL_CreateGPUTexture(gpu,&ci);
        SDL_GPUTransferBufferCreateInfo ti{};ti.usage=SDL_GPU_TRANSFERBUFFERUSAGE_UPLOAD;
        ti.size=openiw::preview_width*openiw::preview_height*4;
        transfer=SDL_CreateGPUTransferBuffer(gpu,&ti);return image&&transfer;
    }
    void release(){
        if(image)SDL_ReleaseGPUTexture(gpu,image);
        if(transfer)SDL_ReleaseGPUTransferBuffer(gpu,transfer);
        image=nullptr;transfer=nullptr;gpu=nullptr;
    }
    bool frame(SDL_Window* window,const openiw::Bytes& pixels){
        if(pixels.size()!=std::size_t(openiw::preview_width)*openiw::preview_height*4)return false;
        void* p=SDL_MapGPUTransferBuffer(gpu,transfer,true);if(!p)return false;
        std::memcpy(p,pixels.data(),pixels.size());SDL_UnmapGPUTransferBuffer(gpu,transfer);
        auto* cmd=SDL_AcquireGPUCommandBuffer(gpu);if(!cmd)return false;
        SDL_GPUTexture* swap=nullptr;Uint32 w=0,h=0;
        if(!SDL_WaitAndAcquireGPUSwapchainTexture(cmd,window,&swap,&w,&h)){
            SDL_CancelGPUCommandBuffer(cmd);return false;
        }
        if(swap){
            auto* copy=SDL_BeginGPUCopyPass(cmd);
            if(!copy){SDL_SubmitGPUCommandBuffer(cmd);return false;}
            SDL_GPUTextureTransferInfo src{};src.transfer_buffer=transfer;
            src.pixels_per_row=openiw::preview_width;src.rows_per_layer=openiw::preview_height;
            SDL_GPUTextureRegion dst{};dst.texture=image;dst.w=openiw::preview_width;dst.h=openiw::preview_height;dst.d=1;
            SDL_UploadToGPUTexture(copy,&src,&dst,true);SDL_EndGPUCopyPass(copy);
            SDL_GPUBlitInfo blit{};blit.source.texture=image;blit.source.w=openiw::preview_width;blit.source.h=openiw::preview_height;
            blit.destination.texture=swap;blit.destination.w=w;blit.destination.h=h;
            blit.load_op=SDL_GPU_LOADOP_DONT_CARE;blit.filter=SDL_GPU_FILTER_LINEAR;
            SDL_BlitGPUTexture(cmd,&blit);
        }
        return SDL_SubmitGPUCommandBuffer(cmd);
    }
};
}
int main(int argc,char** argv){
    bool smoke=false;bool gpu_smoke=false;bool texture_only=false;bool normal_preview=false;bool material_demo=false;bool touch_ui=false;bool explore=false;bool walk=false;bool demo=false;bool orbit_only=false;bool spatial_audio=false;bool choose_scene=false;const char* backend="vulkan";fs::path data,model,explicit_texture,zone,native_vertices,native_indices,zone_model,scene_file,explicit_lightmap,zone_world,wav,log_path,normal_file,reflection_file;
    constexpr bool mobile=
#if defined(SDL_PLATFORM_ANDROID) || defined(SDL_PLATFORM_IOS)
        true;
#else
        false;
#endif
    auto quality=mobile?openiw::PreviewQuality::medium:openiw::PreviewQuality::high;
    bool explicit_quality=false,show_stats=false,no_stream=false,no_cache=false;std::optional<bool> adaptive_override;
    bool adaptive=mobile;unsigned fps_override=0,scale_override=0;
    auto parse_number=[](std::string_view s,unsigned& value){
        const auto result=std::from_chars(s.data(),s.data()+s.size(),value);
        return result.ec==std::errc{}&&result.ptr==s.data()+s.size();
    };
    openiw::NativeGeometryKind native_kind=openiw::NativeGeometryKind::xsurface;
#if defined(SDL_PLATFORM_ANDROID)
    backend="vulkan";touch_ui=true;choose_scene=argc==1;
#elif defined(SDL_PLATFORM_APPLE)
    backend="metal";
#if defined(SDL_PLATFORM_IOS)
    touch_ui=true;choose_scene=argc==1;
#endif
#endif
    for(int i=1;i<argc;++i){
        std::string_view a(argv[i]);
        if(a=="--smoke"){smoke=true;backend=nullptr;}
        else if(a=="--gpu-smoke"){gpu_smoke=true;}
        else if(a=="--vulkan")backend="vulkan";else if(a=="--metal")backend="metal";
        else if(a=="--quality"&&i+1<argc){
            auto q=openiw::parse_preview_quality(argv[++i]);if(!q)return 2;quality=*q;explicit_quality=true;
        }
        else if(a=="--adaptive")adaptive_override=true;
        else if(a=="--fixed-scale")adaptive_override=false;
        else if(a=="--stats")show_stats=true;
        else if(a=="--no-stream")no_stream=true;
        else if(a=="--no-cache")no_cache=true;
        else if(a=="--fps"&&i+1<argc){if(!parse_number(argv[++i],fps_override)||fps_override<15||fps_override>120)return 2;}
        else if(a=="--render-scale"&&i+1<argc){if(!parse_number(argv[++i],scale_override)||scale_override<50||scale_override>100)return 2;}
        else if(a=="--data"&&i+1<argc)data=argv[++i];
        else if(a=="--model"&&i+1<argc)model=argv[++i];
        else if(a=="--zone"&&i+1<argc)zone=argv[++i];
        else if(a=="--zone-model"&&i+1<argc)zone_model=argv[++i];
        else if(a=="--zone-world"&&i+1<argc)zone_world=argv[++i];
        else if(a=="--scene"&&i+1<argc)scene_file=argv[++i];
        else if(a=="--lightmap"&&i+1<argc)explicit_lightmap=argv[++i];
        else if(a=="--native-vertices"&&i+1<argc)native_vertices=argv[++i];
        else if(a=="--native-indices"&&i+1<argc)native_indices=argv[++i];
        else if(a=="--world-vertices")native_kind=openiw::NativeGeometryKind::gfxworld;
        else if(a=="--texture"&&i+1<argc)explicit_texture=argv[++i];
        else if(a=="--explore")explore=true;
        else if(a=="--orbit")orbit_only=true;
        else if(a=="--spatial-audio")spatial_audio=true;
        else if(a=="--choose-scene")choose_scene=true;
        else if(a=="--log"&&i+1<argc)log_path=argv[++i];
        else if(a=="--walk"){walk=true;explore=true;}
        else if(a=="--navigation-demo"){demo=true;walk=true;explore=true;}
        else if(a=="--wav"&&i+1<argc)wav=argv[++i];
        else if(a=="--touch-ui")touch_ui=true;
        else if(a=="--material-demo")material_demo=true;
        else if(a=="--normal-map"&&i+1<argc)normal_file=argv[++i];
        else if(a=="--reflection-map"&&i+1<argc)reflection_file=argv[++i];
        else if(a=="--normal-preview"){normal_preview=true;texture_only=true;}
        else if(a=="--texture-preview")texture_only=true;else return 2;
    }
    if(orbit_only&&explore)return 2;
    if(gpu_smoke&&smoke)return 2;
    if(normal_preview&&explicit_texture.empty())return 2;
    if(texture_only&&(!normal_file.empty()||!reflection_file.empty()||material_demo))return 2;
    if(material_demo&&(demo||explore||!model.empty()||!zone_world.empty()||!scene_file.empty()||!zone_model.empty()||!native_vertices.empty()||!native_indices.empty()))return 2;
    LogFile log;if(!log_path.empty()&&!log.open(log_path)){SDL_Log("Cannot create new .log file");return 2;}
    if(!SDL_Init(SDL_INIT_VIDEO)){SDL_Log("%s",SDL_GetError());return 1;}
    SDL_SetEventFilter(lifecycle,nullptr);
    const auto config=(!smoke&&!gpu_smoke)?preferences_path():fs::path{};
    const auto saved=load_preferences(config);
    if(saved&&!explicit_quality)quality=saved->quality;
    if(saved)adaptive=saved->adaptive;
    if(mobile&&choose_scene&&!saved&&!explicit_quality&&!smoke&&!gpu_smoke){
        auto prefs=select_quality({quality,adaptive});quality=prefs.quality;adaptive=prefs.adaptive;save_preferences(config,prefs);
    }
    const auto root=!data.empty()?data:(smoke||gpu_smoke)?fs::path{}:local_data();
    if(!zone.empty()){
        auto metadata=openiw::inspect_zone_file(zone);
        if(!metadata){SDL_Log("Unsupported or incomplete zone metadata");SDL_Quit();return 1;}
        SDL_Log("Zone metadata: %zu assets (payload rendering unavailable)",metadata->assets.size());
        if(model.empty()&&native_vertices.empty()&&zone_model.empty()&&scene_file.empty()&&zone_world.empty()){SDL_Quit();return 0;}
    }
    SDL_Log("OpenIWEngine 0.27.0 — experimental preview runtime");
    auto asset=openiw::checker_texture();
    if(!demo&&!material_demo&&model.empty()&&native_vertices.empty()&&zone_model.empty()&&scene_file.empty()&&zone_world.empty()&&!root.empty()){
        auto choices=scene_choices(root,choose_scene);
        fs::path selected;
        if(choose_scene&&!smoke&&!gpu_smoke){
            int choice=select_scene(choices,mobile&&!explicit_quality);
            while(choice==-6){auto prefs=select_quality({quality,adaptive});quality=prefs.quality;adaptive=prefs.adaptive;save_preferences(config,prefs);choice=select_scene(choices,true);}
            if(choice==-2){demo=true;walk=explore=!orbit_only;}
            else if(choice==-5){material_demo=true;}
            else if(choice==-3||choice==-1){SDL_Quit();return 0;}
            else if(choice>=0&&static_cast<std::size_t>(choice)<choices.size())selected=choices[choice].file;
            else{
                // Failed native dialog: prefer the previous local preview behavior, not an arbitrary FastFile.
                for(const auto& candidate:choices)if(candidate.file.extension()!=".ff"){selected=candidate.file;break;}
            }
        }else if(!choices.empty())selected=choices.front().file;
        if(selected.extension()==".oiws")scene_file=selected;
        else if(selected.extension()==".ff")zone_world=selected;
        else model=selected;
    }
    if(adaptive_override)adaptive=*adaptive_override;
    if(scale_override&&!adaptive_override)adaptive=false;
    auto settings=openiw::preview_settings(quality,mobile);
    if(fps_override)settings.fps=fps_override;
    if(scale_override)settings.scale_percent=scale_override;
    const auto texture_budget=settings.texture_budget;
    SDL_Log("Quality: %u%%, FPS cap %u, auxiliary texture budget %zu, adaptive %s",settings.scale_percent,settings.fps,texture_budget,adaptive?"on":"off");
    auto mesh=demo?openiw::navigation_demo():openiw::sample_mesh();bool imported=false;
    std::vector<openiw::LightmapNames> scene_lightmaps;
    std::map<std::string,openiw::Texture> embedded;
    std::optional<openiw::Mesh> collision_mesh;
    std::vector<openiw::SceneStart> scene_starts;
    if(demo||material_demo){imported=true;}else if(!zone_world.empty()){
        auto result=openiw::read_inline_world_fastfile(zone_world);
        if(!result.scene){SDL_Log("%s",result.diagnostic.c_str());if(choose_scene)SDL_ShowSimpleMessageBox(SDL_MESSAGEBOX_ERROR,"Unsupported FastFile",result.diagnostic.c_str(),nullptr);SDL_Quit();return 1;}
        mesh=std::move(result.scene->mesh);scene_lightmaps=std::move(result.scene->lightmaps);embedded=std::move(result.scene->embedded);collision_mesh=std::move(result.scene->collision);scene_starts=std::move(result.scene->starts);imported=true;
    }else if(!scene_file.empty()){
        auto scene=openiw::read_resolved_scene_file(scene_file);
        if(!scene){SDL_Log("Invalid resolved scene");SDL_Quit();return 1;}
        mesh=std::move(scene->mesh);scene_lightmaps=std::move(scene->lightmaps);embedded=std::move(scene->embedded);collision_mesh=std::move(scene->collision);scene_starts=std::move(scene->starts);imported=true;
    }else if(!zone_model.empty()){
        auto loaded=openiw::read_inline_xmodel_fastfile(zone_model);
        if(!loaded){SDL_Log("Unsupported direct FastFile model layout");SDL_Quit();return 1;}
        SDL_Log("Static FastFile model: %s",loaded->name.c_str());
        mesh=std::move(loaded->mesh);imported=true;
    }else if(!native_vertices.empty()||!native_indices.empty()){
        auto read=[](const fs::path& path)->std::optional<openiw::Bytes>{
            std::error_code ec;auto n=fs::file_size(path,ec);
            if(ec||!n||n>32u*1024u*1024u)return std::nullopt;
            openiw::Bytes b(static_cast<std::size_t>(n));std::ifstream in(path,std::ios::binary);
            if(!in.read(reinterpret_cast<char*>(b.data()),static_cast<std::streamsize>(b.size())))return std::nullopt;
            return b;
        };
        auto v=read(native_vertices),i=read(native_indices);
        if(!v||!i){SDL_Log("Cannot read resolved geometry buffers");SDL_Quit();return 1;}
        auto result=openiw::read_native_geometry(native_kind,*v,*i);
        if(!result){SDL_Log("Invalid native geometry buffers");SDL_Quit();return 1;}
        mesh=std::move(*result);imported=true;
    }else if(!model.empty()){
        std::error_code ec;
        auto size=fs::file_size(model,ec);
        if(!ec&&size<=128u*1024u*1024u){
            std::optional<openiw::Mesh> loaded;
            if(model.extension()==".d3dbsp"){
                std::ifstream in(model,std::ios::binary);openiw::Bytes bytes(static_cast<std::size_t>(size));
                if(in.read(reinterpret_cast<char*>(bytes.data()),static_cast<std::streamsize>(bytes.size())))loaded=openiw::read_iw3_bsp(bytes);
            }else if(size<=32u*1024u*1024u){
                std::ifstream in(model);
                loaded=model.extension()==".xmodel_export"?openiw::read_xmodel_export(in):openiw::read_obj(in);
            }
            if(loaded){mesh=std::move(*loaded);imported=true;SDL_Log("Mesh loaded: %zu vertices",mesh.vertices.size());}
        }
        if(!imported){SDL_Log("Cannot load static model/map");SDL_Quit();return 1;}
    }
    if((!imported||texture_only)&&!material_demo&&!smoke&&!gpu_smoke)asset=preview_asset(root);
    std::map<std::string,openiw::Texture> materials;
    const bool stream_enabled=!no_stream&&!smoke&&!gpu_smoke&&imported&&!texture_only&&!material_demo&&!root.empty()&&explicit_texture.empty();
    std::vector<std::string> stream_names;
    openiw::PreviewMaterialMaps surface_maps;
    std::size_t remaining_budget=texture_budget;
    if(material_demo){surface_maps=openiw::material_test_maps();remaining_budget-=surface_maps.normal.rgba.size()+surface_maps.reflection.rgba.size();}
    auto load_surface=[&](const fs::path& path,openiw::Texture& target,bool normal){
        if(path.empty())return true;
        remaining_budget+=target.rgba.size();target={};
        std::error_code ec;auto size=fs::file_size(path,ec);
        if(ec||size>64u*1024u*1024u)return false;
        std::ifstream in(path,std::ios::binary);openiw::Bytes bytes(static_cast<std::size_t>(size));
        if(!in.read(reinterpret_cast<char*>(bytes.data()),static_cast<std::streamsize>(bytes.size())))return false;
        auto decoded=openiw::decode_iwi6_with_options(bytes,{remaining_budget,0,true,normal});
        if(!decoded)return false;
        remaining_budget-=decoded->rgba.size();target=std::move(*decoded);return true;
    };
    if(!load_surface(normal_file,surface_maps.normal,true)||!load_surface(reflection_file,surface_maps.reflection,false)){
        SDL_Log("Cannot decode selected surface map within texture budget");SDL_Quit();return 1;
    }
    if(!explicit_texture.empty()){
        std::error_code ec;auto size=fs::file_size(explicit_texture,ec);
        std::optional<openiw::Texture> loaded;
        if(!ec&&size<=64u*1024u*1024u){
            std::ifstream in(explicit_texture,std::ios::binary);openiw::Bytes bytes(static_cast<std::size_t>(size));
            if(in.read(reinterpret_cast<char*>(bytes.data()),static_cast<std::streamsize>(bytes.size())))loaded=openiw::decode_iwi6_with_options(bytes,{texture_budget,0,true,normal_preview});
        }
        if(!loaded){SDL_Log("Cannot decode selected IWI");SDL_Quit();return 1;}
        if(normal_preview&&!openiw::light_normal_preview(*loaded)){SDL_Quit();return 1;}
        asset=std::move(*loaded);
    }else if(imported&&!texture_only){
        if(!material_demo&&!stream_enabled)materials=material_images(root,mesh,remaining_budget);
        SDL_Log("Resolved %zu material textures",materials.size());
    }
    if(explicit_texture.empty()&&imported&&!texture_only){
        std::size_t budget=remaining_budget;
        for(const auto& [key,t]:materials){(void)key;budget-=std::min(budget,t.rgba.size());}
        for(const auto& range:mesh.ranges){
            auto it=embedded.find(range.material);
            if(it!=embedded.end()&&!materials.contains(it->first)&&it->second.rgba.size()<=budget){
                budget-=it->second.rgba.size();
                const bool shared=std::any_of(scene_lightmaps.begin(),scene_lightmaps.end(),[&](const auto& lm){return lm.primary==it->first;});
                if(shared)materials.emplace(it->first,it->second);
                else {materials.emplace(it->first,std::move(it->second));embedded.erase(it);}
            }
        }
    }
    std::map<unsigned,openiw::Texture> lightmaps;
    std::size_t light_budget=remaining_budget;
    for(const auto& [key,value]:materials){(void)key;light_budget-=std::min(light_budget,value.rgba.size());}
    if(!explicit_lightmap.empty()){
        auto lm=read_image(explicit_lightmap,light_budget,true);
        if(!lm||lm->rgba.size()>light_budget){SDL_Log("Invalid or oversized lightmap");SDL_Quit();return 1;}
        if(mesh.ranges.empty())mesh.ranges.push_back({0,static_cast<std::uint32_t>(mesh.indices.size()),{},0});
        for(auto& range:mesh.ranges)range.lightmap=0;
        lightmaps.emplace(0,std::move(*lm));
    }else if(!scene_lightmaps.empty()){
        // Reuse the local IWI material lookup for named primary lightmaps.
        openiw::Mesh hints;
        for(const auto& lm:scene_lightmaps)if(!lm.primary.empty())hints.ranges.push_back({0,0,lm.primary});
        auto images=material_images(root,hints,light_budget);
        std::map<std::string,unsigned> remaining;
        for(const auto& lm:scene_lightmaps)++remaining[lm.primary];
        for(unsigned slot=0;slot<scene_lightmaps.size();++slot){
            const bool last=--remaining[scene_lightmaps[slot].primary]==0;
            auto emb=embedded.find(scene_lightmaps[slot].primary);
            if(emb!=embedded.end()&&emb->second.rgba.size()<=light_budget){light_budget-=emb->second.rgba.size();
                if(last){lightmaps.emplace(slot,std::move(emb->second));embedded.erase(emb);}
                else lightmaps.emplace(slot,emb->second);
                continue;}
            auto it=images.find(scene_lightmaps[slot].primary);
            if(it!=images.end()&&it->second.rgba.size()<=light_budget){
                light_budget-=it->second.rgba.size();
                if(last){lightmaps.emplace(slot,std::move(it->second));images.erase(it);}
                else lightmaps.emplace(slot,it->second);
            }
        }
    }
    SDL_Log("Preview mesh: %zu vertices, %zu indices, %zu materials, %zu lightmaps",mesh.vertices.size(),mesh.indices.size(),materials.size(),lightmaps.size());
    if(!openiw::validate_mesh(mesh)){SDL_Log("Invalid preview mesh");SDL_Quit();return 1;}
    if(stream_enabled){
        std::vector<openiw::TexturePriority> requests;
        for(const auto& range:mesh.ranges)
            if(range.count&&!materials.contains(range.material))requests.push_back({range.material,range.count});
        if(mesh.ranges.empty()&&!materials.contains(mesh.texture_name))requests.push_back({mesh.texture_name,mesh.indices.size()});
        stream_names=openiw::prioritized_textures(requests);
    }
    embedded.clear();
    bool auto_walk=false;
#if defined(SDL_PLATFORM_ANDROID) || defined(SDL_PLATFORM_IOS)
    if(!orbit_only&&!explore&&imported&&!texture_only&&(model.extension()==".d3dbsp"||!scene_file.empty()||!zone_world.empty())){
        auto_walk=true;explore=true;walk=true;
    }
#endif
    openiw::SceneCollision collision;openiw::ExploreCamera camera;openiw::WalkController walker;
    if(explore&&(texture_only||smoke||!collision.init(collision_mesh?*collision_mesh:mesh))){
        if(auto_walk){walk=explore=false;SDL_Log("Navigation unavailable; using orbit preview");}
        else {SDL_Log("Exploration requires a valid static mesh and hardware preview");SDL_Quit();return 1;}
    }
    if(walk){
        bool started=false;
        for(const auto& start:scene_starts){
            if(walker.reset(collision,start.origin[0],start.origin[2],start.origin[1]+.12f,.4f)){
                walker.camera.yaw=start.yaw;started=true;break;
            }
        }
        if(!started)started=walker.reset(collision);
        if(!started){
            if(auto_walk){walk=explore=false;SDL_Log("No floor start; using orbit preview");}
            else {SDL_Log("No supported floor start in preview scene");SDL_Quit();return 1;}
        }
    }
    collision_mesh.reset();scene_starts.clear();
    SDL_Window* window=SDL_CreateWindow("OpenIWEngine 0.27.0",960,540,smoke?SDL_WINDOW_HIDDEN:SDL_WINDOW_RESIZABLE);
    if(!window){SDL_Log("%s",SDL_GetError());SDL_Quit();return 1;}
    SDL_GPUDevice* gpu=nullptr;GpuImage gpu_image;HardwareMesh hardware;bool hardware_active=false;
    SDL_Renderer* renderer=nullptr;SDL_Texture* texture=nullptr;
    bool claimed=false;
    auto destroy_gpu=[&](){
        if(!gpu)return;
        if(!SDL_WaitForGPUIdle(gpu))SDL_Log("GPU idle wait failed: %s",SDL_GetError());
        hardware.release();gpu_image.release();
        if(claimed)SDL_ReleaseWindowFromGPUDevice(gpu,window);
        SDL_DestroyGPUDevice(gpu);gpu=nullptr;claimed=false;hardware_active=false;
    };
    auto create_gpu=[&](unsigned scale,bool require_mesh){
        if(!backend)return false;
        const bool metal=std::string_view(backend)=="metal";
        gpu=SDL_CreateGPUDevice(metal?SDL_GPU_SHADERFORMAT_MSL:SDL_GPU_SHADERFORMAT_SPIRV,false,backend);
        if(!gpu){SDL_Log("GPU creation failed: %s",SDL_GetError());return false;}
        SDL_Log("GPU backend: %s",SDL_GetGPUDeviceDriver(gpu));
        claimed=SDL_ClaimWindowForGPUDevice(gpu,window);
        hardware.scale_percent=scale;
        if(claimed&&!texture_only)hardware_active=hardware.init(gpu,window,mesh,asset,materials,lightmaps,surface_maps.normal.rgba.empty()?nullptr:&surface_maps.normal,surface_maps.reflection.rgba.empty()?nullptr:&surface_maps.reflection,texture_budget);
        if(!hardware_active)hardware.release();
        if(!claimed||(require_mesh&&!hardware_active)||(!hardware_active&&!gpu_image.init(gpu))){
            SDL_Log("GPU initialization failed: %s",SDL_GetError());destroy_gpu();return false;
        }
        return true;
    };
    create_gpu(settings.scale_percent,(imported||gpu_smoke||explore)&&!texture_only);
    if(!gpu){
        renderer=SDL_CreateRenderer(window,smoke?"software":nullptr);
        if(renderer)texture=SDL_CreateTexture(renderer,SDL_PIXELFORMAT_RGBA32,SDL_TEXTUREACCESS_STREAMING,openiw::preview_width,openiw::preview_height);
    }
    if((imported||gpu_smoke||explore)&&!hardware_active&&!texture_only){
        SDL_Log("Imported model requires a working GPU mesh backend");
        if(texture)SDL_DestroyTexture(texture);if(renderer)SDL_DestroyRenderer(renderer);
        destroy_gpu();
        SDL_DestroyWindow(window);SDL_Quit();return 1;
    }
    std::unique_ptr<openiw::TextureStream> stream;
    const fs::path cache_dir=(no_cache||config.empty())?fs::path{}:config.parent_path()/"texture-cache-v1";
    constexpr std::uintmax_t cache_limit=(mobile?32u:128u)*1024u*1024u;
    auto start_stream=[&](){
        if(!hardware_active||stream_names.empty()||hardware.stream_budget<4)return;
        try{
            stream=std::make_unique<openiw::TextureStream>(stream_names,hardware.stream_budget,
                [root,cache_dir,cache_limit,lookup=std::optional<TextureLookup>{},cache=std::optional<openiw::TextureDiskCache>{}](const std::string& name,std::size_t budget) mutable {
                    if(!lookup)lookup.emplace(root);
                    if(!cache)cache.emplace(cache_dir,cache_limit);
                    auto image=lookup->read(name,budget,&*cache);
                    const auto& c=cache->stats();
                    if(c.hits||c.misses)SDL_Log("Texture cache: %llu hits, %llu misses, %llu writes, %llu evictions, %llu rejected",static_cast<unsigned long long>(c.hits),static_cast<unsigned long long>(c.misses),static_cast<unsigned long long>(c.writes),static_cast<unsigned long long>(c.evictions),static_cast<unsigned long long>(c.rejected));
                    return image;
                },true);
        }catch(...){SDL_Log("Texture streaming unavailable; using fallback material");}
    };
    start_stream();
    // Keep already-owned CPU data only if it fits a separate recovery budget.
    // No additional copy of the geometry or pixels is made.
    openiw::RecoveryBudget snapshot{openiw::recovery_snapshot_budget(mobile)};
    bool keep_snapshot=hardware_active&&
        snapshot.add(mesh.vertices.capacity(),sizeof(openiw::Vertex))&&
        snapshot.add(mesh.indices.capacity(),sizeof(std::uint32_t))&&
        snapshot.add(mesh.ranges.capacity(),sizeof(openiw::MeshRange))&&
        snapshot.add(asset.rgba.capacity())&&snapshot.add(surface_maps.normal.rgba.capacity())&&
        snapshot.add(surface_maps.reflection.rgba.capacity())&&snapshot.add(mesh.texture_name.capacity());
    if(keep_snapshot)for(const auto& range:mesh.ranges)
        if(!snapshot.add(range.material.capacity())){keep_snapshot=false;break;}
    if(keep_snapshot)for(const auto& [name,t]:materials)
        if(!snapshot.add(name.capacity())||!snapshot.add(t.rgba.capacity())||!snapshot.add(128)){keep_snapshot=false;break;}
    if(keep_snapshot)for(const auto& [slot,t]:lightmaps){
        (void)slot;if(!snapshot.add(t.rgba.capacity())||!snapshot.add(128)){keep_snapshot=false;break;}
    }
    auto drop_snapshot=[&](){
        materials.clear();lightmaps.clear();surface_maps={};mesh=openiw::Mesh{};
        if(hardware_active)asset=openiw::Texture{};
        keep_snapshot=false;
    };
    if(!keep_snapshot)drop_snapshot();
    else SDL_Log("Recovery CPU snapshot payload: %zu bytes",openiw::recovery_snapshot_budget(mobile)-snapshot.remaining);
    openiw::PreviewRecovery recovery;
    int status=0;float yaw=walk?-walker.camera.yaw:.45f,pitch=walk?0.f:.3f,distance=4.f;openiw::Bytes frame;
    openiw::OrbitInput stick;SDL_FingerID finger=0;
    PreviewAudio audio;if(!wav.empty()&&!audio.play(wav))SDL_Log("Audio preview unavailable: %s",SDL_GetError());
    bool audio_paused=false;
    auto seen_resume=resume_generation.load();
    openiw::AdaptiveScale controller;controller.reset(settings.scale_percent);
    openiw::FrameMetrics metrics;Uint64 previous_present=0;
    unsigned test_frames=0;Uint64 previous_tick=SDL_GetTicks();const Uint64 smoke_start=previous_tick;
    bool running=gpu||texture; if(!running)status=1;
    while(running){
        const Uint64 frame_begin=SDL_GetTicksNS();
        SDL_Event e;
        while(SDL_PollEvent(&e)){
            if(e.type==SDL_EVENT_QUIT||e.type==SDL_EVENT_TERMINATING)running=false;
            if(suspended.load())continue;
            if(e.type==SDL_EVENT_WINDOW_FOCUS_LOST)stick.reset();
            if(e.type==SDL_EVENT_FINGER_DOWN&&e.tfinger.x<.4f&&e.tfinger.y>.5f&&!stick.active){finger=e.tfinger.fingerID;stick.set((e.tfinger.x-.2f)*5.f,(e.tfinger.y-.75f)*5.f);}
            if(e.type==SDL_EVENT_FINGER_MOTION){
                if(stick.active&&e.tfinger.fingerID==finger)stick.set((e.tfinger.x-.2f)*5.f,(e.tfinger.y-.75f)*5.f);
                else {yaw+=e.tfinger.dx*5.f;pitch=std::clamp(pitch+e.tfinger.dy*5.f,-1.3f,1.3f);}
            }
            if((e.type==SDL_EVENT_FINGER_UP||e.type==SDL_EVENT_FINGER_CANCELED)&&e.tfinger.fingerID==finger)stick.reset();
            if(e.type==SDL_EVENT_MOUSE_WHEEL)distance=std::clamp(distance-e.wheel.y*.3f,3.f,12.f);
            if(e.type==SDL_EVENT_MOUSE_MOTION&&(e.motion.state&SDL_BUTTON_LMASK)){yaw+=e.motion.xrel*.01f;pitch=std::clamp(pitch+e.motion.yrel*.01f,-1.3f,1.3f);}
            if(e.type==SDL_EVENT_KEY_DOWN){if(e.key.key==SDLK_M)audio.volume(0.f);if(e.key.key==SDLK_N)audio.volume(1.f);if(e.key.key==SDLK_LEFT)yaw-=.15f;if(e.key.key==SDLK_RIGHT)yaw+=.15f;}
        }
        if(!running)break;
        if(gpu_smoke&&SDL_GetTicks()-smoke_start>10000){SDL_Log("GPU smoke timed out");status=1;break;}
        if(suspended.load()){if(stream){if(memory_pressure.load())stream->stop();else stream->pause(true);}controller.clear();metrics.clear();previous_present=0;stick.reset();if(!audio_paused){audio.pause(true);audio_paused=true;}previous_tick=SDL_GetTicks();SDL_Delay(50);continue;}
        const auto resumed=resume_generation.load();
        if(resumed!=seen_resume){
            seen_resume=resumed;stick.reset();finger=0;previous_tick=SDL_GetTicks();
            controller.clear();metrics.clear();previous_present=0;
            if(hardware_active){hardware.reset_targets();hardware.release_stream_staging();}
            SDL_Log("Foreground generation %u: transient GPU targets invalidated",resumed);
        }
        if(memory_pressure.exchange(false)){
            if(stream)stream->stop();
            recovery.disable();drop_snapshot();
            if(hardware_active){hardware.discard_streamed();hardware.reset_targets();hardware.scale_percent=50;controller.scale=50;controller.clear();}
            SDL_Log("Low memory: optional streamed textures released; fallback until next launch");
        }
        if(stream){
            stream->pause(false);
            if(auto item=stream->take()){
                if(hardware.stream_texture(item->name,item->texture))SDL_Log("Resident texture: %s (%ux%u, %zu bytes)",item->name.c_str(),unsigned(item->texture.width),unsigned(item->texture.height),item->texture.rgba.size());
            }
        }
        if(audio_paused){audio.pause(false);audio_paused=false;}
        const Uint64 now=SDL_GetTicks();const float dt=std::min(.1f,float(now-previous_tick)*.001f);previous_tick=now;
        if(explore){
            camera.yaw=-yaw;camera.pitch=-pitch;
            const bool* keys=SDL_GetKeyboardState(nullptr);
            float side=(std::abs(stick.x)>.12f?stick.x:0.f)+float(keys[SDL_SCANCODE_D])-float(keys[SDL_SCANCODE_A]);
            float forward=(std::abs(stick.y)>.12f?-stick.y:0.f)+float(keys[SDL_SCANCODE_W])-float(keys[SDL_SCANCODE_S]);
            if(walk){walker.camera.yaw=camera.yaw;walker.camera.pitch=camera.pitch;walker.update(collision,side,forward,dt);camera=walker.camera;}
            else {auto delta=camera.displacement(side,forward,float(keys[SDL_SCANCODE_E])-float(keys[SDL_SCANCODE_Q]),dt);camera.position=collision.move(camera.position,delta);}
        }else {yaw+=stick.x*2.1f*dt;pitch=std::clamp(pitch+stick.y*2.1f*dt,-1.3f,1.3f);}
        if(spatial_audio&&explore)audio.listener(camera.position);
        yaw=std::remainder(yaw,6.2831853f);
        if(!hardware_active)openiw::render_preview(frame,asset,yaw,pitch);
        bool ok=hardware_active?hardware.draw(window,yaw,pitch,distance,touch_ui,stick.x,stick.y,explore?&camera:nullptr):gpu?gpu_image.frame(window,frame):
            SDL_UpdateTexture(texture,nullptr,frame.data(),openiw::preview_width*4)&&
            SDL_RenderClear(renderer)&&SDL_RenderTexture(renderer,texture,nullptr,nullptr)&&SDL_RenderPresent(renderer);
        if(!ok){
            SDL_Log("Frame failed at %s: %s",hardware_active?hardware.failure_stage:"image presentation",SDL_GetError());
            if(suspended.load())continue;
            if(gpu&&!smoke&&!gpu_smoke&&recovery.request(false,!hardware_active||keep_snapshot)){
                const bool require_mesh=hardware_active;
                const auto scale=std::min(settings.scale_percent,hardware.scale_percent);
                SDL_Log("GPU recovery attempt %u",recovery.attempts);
                stream.reset();destroy_gpu();
                if(create_gpu(scale,require_mesh)){
                    recovery.succeeded();start_stream();controller.reset(settings.scale_percent);
                    controller.scale=scale;metrics.clear();previous_present=0;stick.reset();finger=0;previous_tick=SDL_GetTicks();
                    SDL_Log("GPU recovery initialized; waiting for next rendered frame");continue;
                }
                SDL_Log("GPU recreation failed; stopping preview");
            }
            status=1;break;
        }
        const Uint64 completed=SDL_GetTicksNS();
        if(hardware_active&&hardware.presented&&!gpu_smoke){
            if(adaptive&&hardware.scaling_available){
                // Allocation fallback may have reduced the requested scale independently.
                if(hardware.scale_percent!=controller.scale){controller.scale=std::min(controller.ceiling,hardware.scale_percent);controller.clear();}
                if(controller.observe(completed-frame_begin,settings.fps))hardware.scale_percent=controller.scale;
            }
        }
        if(!gpu_smoke&&!smoke&&(!hardware_active||hardware.presented)){
            if(previous_present&&metrics.add(completed-previous_present,completed-frame_begin)){
                if(hardware_active)hardware.evict_unused_streamed();
                if(show_stats||mobile){
                    const unsigned scale=hardware_active?hardware.target_scale:100;
                    SDL_Log("Preview %.1f FPS | %.2f ms frame | %.2f ms CPU/wait | scale %u%%",metrics.fps(),metrics.frame_ms(),metrics.work_ms(),scale);
                    if(hardware_active){
                        SDL_Log("Texture residency: %zu streamed, %zu resident bytes, %zu pinned bytes, %zu peak streamed bytes, %zu upgrades, %zu evictions, %zu free stream budget",hardware.streamed_textures.size(),hardware.streamed_bytes,hardware.pinned_texture_bytes,hardware.peak_streamed_bytes,hardware.texture_upgrades,hardware.texture_evictions,hardware.stream_budget);
                        SDL_Log("GPU lifecycle: %u recovery attempts, %u initialized, %llu skipped frames, %llu target rebuilds",recovery.attempts,recovery.successes,static_cast<unsigned long long>(hardware.skipped_frames),static_cast<unsigned long long>(hardware.target_rebuilds));
                        SDL_Log("Texture transfer: %zu bytes staging capacity, %zu uploads, %zu failed uploads",hardware.staging_capacity,hardware.stream_uploads,hardware.stream_upload_failures);
                    }
                    if(!mobile&&show_stats){char title[160];std::snprintf(title,sizeof(title),"OpenIWEngine 0.27.0 | %.1f FPS | %.2f ms | %u%%",metrics.fps(),metrics.frame_ms(),scale);SDL_SetWindowTitle(window,title);}
                }
                metrics.clear();
            }
            previous_present=completed;
        }else if(!smoke&&!gpu_smoke){previous_present=0;metrics.clear();}
        if(smoke)break;
        if(gpu_smoke&&(!hardware_active||hardware.presented)&&++test_frames>=3)break;
        if(!gpu_smoke){const auto delay=openiw::frame_delay_ns(SDL_GetTicksNS()-frame_begin,settings.fps);if(delay)SDL_DelayNS(delay);}
        else if(hardware_active&&!hardware.presented)SDL_Delay(10);
    }
    stream.reset();
    if(texture)SDL_DestroyTexture(texture);if(renderer)SDL_DestroyRenderer(renderer);
    destroy_gpu();
    if(gpu_smoke&&test_frames<3)status=1;
    if(gpu_smoke&&status==0)SDL_Log("GPU smoke: three frames presented");
    audio.stop();SDL_DestroyWindow(window);SDL_SetEventFilter(nullptr,nullptr);SDL_Quit();return status;
}
