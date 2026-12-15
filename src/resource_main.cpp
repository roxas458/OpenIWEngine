// SPDX-License-Identifier: GPL-3.0-only
#include "openiw/formats.hpp"
#include "openiw/zone.hpp"
#include "openiw/iw3_runtime.hpp"
#include "openiw/entities.hpp"
#include <iostream>
#include <fstream>
#include <array>
#include <vector>
#include <string_view>

int main(int argc, char** argv) {
    if(argc==3&&std::string_view(argv[1])=="zone-audit"){
        auto zone=openiw::read_fastfile_stream(argv[2]);
        if(!zone){std::cout<<"stage=inflate status=unsupported_or_invalid\n";return 1;}
        std::cout<<"stage=inflate status=ok bytes="<<zone->size()<<'\n';
        auto catalog=openiw::read_zone_catalog(*zone);
        if(!catalog){std::cout<<"stage=catalog status=invalid\n";return 1;}
        std::cout<<"stage=catalog status=ok assets="<<catalog->assets.size()<<'\n';
        auto prefix=openiw::deserialize_zone_prefix(*zone);
        if(!prefix){std::cout<<"stage=prefix status=invalid\n";return 1;}
        std::cout<<"stage=prefix decoded="<<prefix->next_asset<<" of "<<catalog->assets.size()<<" next_offset="<<prefix->next_offset<<'\n';
        if(!prefix->stop_reason.empty())std::cout<<"stage=prefix stop_offset="<<prefix->stop_offset<<" detail="<<prefix->stop_reason<<'\n';
        std::cout<<"stage=graphics reused_refs="<<prefix->reused_graphics_refs<<" shader_bytes="<<prefix->shader_bytes<<'\n';
        if(prefix->next_asset>=catalog->assets.size()||catalog->assets[prefix->next_asset].type!=16||catalog->assets[prefix->next_asset].ref.kind!=openiw::ZoneRefKind::inline_data){
            std::cout<<"stage=world status=not_reached";
            if(prefix->next_asset<catalog->assets.size())std::cout<<" next_type="<<catalog->assets[prefix->next_asset].type;
            std::cout<<'\n';return 1;
        }
        auto world=openiw::read_inline_world_zone(*zone);
        std::cout<<"stage=world status="<<(world.scene?"ok":"unsupported_or_invalid")<<" detail="<<world.diagnostic<<'\n';
        if(!world.scene)return 1;
        std::cout<<"stage=mesh status="<<(openiw::validate_mesh(world.scene->mesh)?"ok":"invalid")<<'\n';
        return openiw::validate_mesh(world.scene->mesh)?0:1;
    }
    if(argc==3&&std::string_view(argv[1])=="entities"){
        std::error_code ec;auto size=std::filesystem::file_size(argv[2],ec);
        if(ec||size>4u*1024u*1024u)return 1;
        std::string text(static_cast<std::size_t>(size),'\0');
        std::ifstream in(argv[2],std::ios::binary);
        if(!in.read(text.data(),static_cast<std::streamsize>(text.size())))return 1;
        if(!text.empty()&&text.back()==0)text.pop_back();
        auto entities=openiw::parse_scene_entities(text);
        if(!entities){std::cerr<<"Invalid entity text\n";return 1;}
        std::cout<<"Entities: "<<entities->size()<<" | start markers: "<<openiw::scene_starts(*entities).size()<<'\n';return 0;
    }
    if(argc==3&&std::string_view(argv[1])=="zone-world"){
        auto result=openiw::read_inline_world_fastfile(argv[2]);
        std::cout<<result.diagnostic<<'\n';
        if(!result.scene)return 1;
        std::cout<<"Vertices: "<<result.scene->mesh.vertices.size()<<" | indices: "<<result.scene->mesh.indices.size()<<" | entities: "<<result.scene->entities.size()<<" | start markers: "<<result.scene->starts.size()<<" | embedded images: "<<result.scene->embedded.size()<<'\n';return 0;
    }
    if(argc==3&&std::string_view(argv[1])=="scene"){
        auto scene=openiw::read_resolved_scene_file(argv[2]);
        if(!scene){std::cerr<<"Invalid resolved scene container\n";return 1;}
        std::cout<<"Vertices: "<<scene->mesh.vertices.size()<<" | indices: "<<scene->mesh.indices.size()<<" | collision triangles: "<<(scene->collision?scene->collision->indices.size()/3:0)<<" | start markers: "<<scene->starts.size()<<" | lightmaps: "<<scene->lightmaps.size()<<'\n';return 0;
    }
    if(argc==3&&std::string_view(argv[1])=="zone-model"){
        auto model=openiw::read_inline_xmodel_fastfile(argv[2]);
        if(!model){std::cerr<<"Unsupported zone model layout or invalid FastFile\n";return 1;}
        std::cout<<"Static model: "<<model->name<<" | vertices: "<<model->mesh.vertices.size()<<" | indices: "<<model->mesh.indices.size()<<'\n';
        return 0;
    }
    if(argc==3&&std::string_view(argv[1])=="zone-prefix"){
        auto result=openiw::deserialize_zone_file(argv[2]);
        if(!result){std::cerr<<"Invalid or oversized zone\n";return 1;}
        std::cout<<"Decoded supported leading assets: "<<result->named.size()<<"\nNext asset index: "<<result->next_asset<<"\n";
        for(const auto& item:result->named)std::cout<<"type "<<item.type<<" "<<item.name<<" ("<<item.payload_size<<" bytes)\n";
        if(!result->stop_reason.empty())std::cout<<"Stopped at "<<result->stop_offset<<": "<<result->stop_reason<<'\n';
        std::cout<<"No world payload loaded\n";return 0;
    }
    if(argc==3&&std::string_view(argv[1])=="zone"){
        auto zone=openiw::inspect_zone_file(argv[2]);
        if(!zone){std::cerr<<"Unsupported or incomplete IW3 zone metadata\n";return 1;}
        std::cout<<"Declared size: "<<zone->declared_size<<"\nScript strings: "<<zone->script_strings<<"\nAssets: "<<zone->assets.size()<<"\n";
        std::array<unsigned,33> histogram{};
        for(const auto& item:zone->assets)++histogram[item.type];
        for(unsigned i=0;i<histogram.size();++i)if(histogram[i])std::cout<<"type "<<i<<": "<<histogram[i]<<'\n';
        std::cout<<"XModel: "<<histogram[3]<<" | Material: "<<histogram[4]<<" | Image: "<<histogram[6]<<" | GfxWorld: "<<histogram[16]<<'\n';
        std::cout<<"Metadata only; asset payloads not resolved\n";return 0;
    }
    if (argc == 3 && std::string_view(argv[1]) == "fastfile") {
        std::ifstream in(argv[2], std::ios::binary);
        openiw::Bytes bytes(65548);
        in.read(reinterpret_cast<char*>(bytes.data()), static_cast<std::streamsize>(bytes.size()));
        bytes.resize(static_cast<std::size_t>(in.gcount()));
        auto header = openiw::inspect_iw3_fastfile(bytes);
        if (!header) { std::cerr << "Unsupported FastFile header\n"; return 1; }
        std::cout << "IW3 PC FastFile version " << header->version << '\n';
        if(auto prefix=openiw::inflate_fastfile_prefix(bytes)) std::cout << "Inflated prefix bytes: " << prefix->size() << '\n';
        else std::cout << "No supported compressed prefix\n";
        return 0;
    }
    if ((argc == 3 || argc == 4) && std::string_view(argv[1]) == "iwd") {
        openiw::Vfs fs; std::string error;
        if (!fs.mount_iwd(argv[2],error)) { std::cerr << error << '\n'; return 1; }
        if (argc == 3) {
            for (const auto& name : fs.names()) std::cout << name << '\n';
            return 0;
        }
        auto bytes = fs.read(argv[3]);
        if (!bytes) { std::cerr << "Asset missing or invalid\n"; return 1; }
        std::cout << "Read " << bytes->size() << " bytes\n";
        if (auto tex = openiw::decode_iwi6(*bytes))
            std::cout << "Decoded RGBA8 " << tex->width << " x " << tex->height << '\n';
        return 0;
    }
    std::cerr << "Usage: openiw-resources zone-audit <file.ff> | entities <file.ents> | zone-world <file.ff> | scene <file.oiws> | zone-model <file.ff> | zone-prefix <file.ff> | zone <file.ff> | fastfile <file.ff> | iwd <file.iwd> [virtual-path]\n";
    return 2;
}
