// SPDX-License-Identifier: GPL-3.0-only
#pragma once
#include "openiw/zone.hpp"
#include <algorithm>
#include <map>
namespace openiw::detail {
using Span=std::span<const std::uint8_t>;
inline std::uint32_t t16(Span b,std::size_t p){return std::uint32_t(b[p])|(std::uint32_t(b[p+1])<<8);}
inline std::uint32_t t32(Span b,std::size_t p){return t16(b,p)|(t16(b,p+2)<<16);}
// Only data consumed by the schema below is registered. Offsets are never file positions.
class TechniqueReader {
    enum class Kind {string,technique,decl,vs,ps,literal,program,args,asset};
    struct Entry {Kind kind;std::string name;};
    Span bytes_;
    const ZoneCatalog& catalog_;
    std::size_t virtual_pos_{};
    std::uint32_t table_ref_{};
    bool tracking_{true};
    std::map<std::uint32_t,Entry> objects_;
    std::size_t pos_{};
    std::string error_;
    std::size_t name_bytes_{};
    std::size_t reused_{};
    std::size_t shader_bytes_{};
    static constexpr std::size_t name_budget=16u*1024u*1024u;
    static constexpr std::uint32_t inline_ref=0xffffffffu,insert_ref=0xfffffffeu;
    bool fail(const char* field){if(error_.empty())error_=field;return false;}
    std::optional<Span> take(std::size_t n){
        if(pos_>bytes_.size()||n>bytes_.size()-pos_){fail("truncated payload");return std::nullopt;}
        auto result=bytes_.subspan(pos_,n);pos_+=n;return result;
    }
    std::optional<std::uint32_t> reserve(std::size_t n,unsigned alignment){
        if(!tracking_||virtual_pos_>catalog_.block_sizes[4]){fail("virtual block accounting unavailable");return std::nullopt;}
        auto p=(virtual_pos_+alignment-1)&~std::size_t(alignment-1);
        if(p>catalog_.block_sizes[4]||n>catalog_.block_sizes[4]-p||p>=0x0fffffffu){fail("virtual block capacity");return std::nullopt;}
        virtual_pos_=p+n;return 0x40000001u+static_cast<std::uint32_t>(p);
    }
    bool remember(std::uint32_t ref,Kind kind,std::string name={}){
        if(objects_.size()>=250000)return fail("reference limit");
        if(name.size()>name_budget-name_bytes_)return fail("reference name memory budget");
        auto count=name.size();
        if(!objects_.emplace(ref,Entry{kind,std::move(name)}).second)return fail("duplicate allocation");
        name_bytes_+=count;
        return true;
    }
    bool known(std::uint32_t ptr,Kind kind){
        auto it=objects_.find(ptr);
        if(it==objects_.end()||it->second.kind!=kind){
            if(error_.empty())error_="unresolved or mismatched reusable reference: "+std::to_string(ptr);
            return false;
        }
        ++reused_;
        return true;
    }
    std::optional<std::string> string(std::uint32_t ptr){
        if(ptr!=inline_ref){
            if(!known(ptr,Kind::string))return std::nullopt;
            return objects_.at(ptr).name;
        }
        if(pos_>bytes_.size()){fail("invalid string position");return std::nullopt;}
        auto tail=bytes_.subspan(pos_,std::min<std::size_t>(bytes_.size()-pos_,4096));
        auto end=std::find(tail.begin(),tail.end(),0);
        if(end==tail.end()||end==tail.begin()){fail("invalid name");return std::nullopt;}
        auto n=static_cast<std::size_t>(end-tail.begin());
        auto ref=reserve(n+1,1);if(!ref)return std::nullopt;
        std::string result(reinterpret_cast<const char*>(tail.data()),n);
        if(!take(n+1)||!remember(*ref,Kind::string,result))return std::nullopt;
        return result;
    }
    bool fixed(std::uint32_t ptr,Kind kind,std::size_t n,unsigned align,bool reusable){
        if(!ptr)return fail("missing inline array");
        if(ptr!=inline_ref){
            if(reusable)return known(ptr,kind);
            return fail("unsupported non-inline array reference");
        }
        auto ref=reserve(n,align);
        return ref&&take(n)&&remember(*ref,kind);
    }
    bool declaration(std::uint32_t ptr){
        if(!ptr)return true;
        if(ptr!=inline_ref)return known(ptr,Kind::decl);
        auto ref=reserve(100,4);auto h=take(100);
        if(!ref||!h)return false;
        if((*h)[0]>16)return fail("vertex declaration stream count");
        return remember(*ref,Kind::decl);
    }
    bool shader(std::uint32_t ptr,Kind kind){
        if(!ptr)return true;
        if(ptr!=inline_ref)return known(ptr,kind);
        auto ref=reserve(16,4);auto h=take(16);
        if(!ref||!h)return false;
        auto name=string(t32(*h,0));if(!name)return false;
        auto count=t16(*h,12),program=t32(*h,8);
        if(count){
            auto length=std::size_t(count)*4;
            if(!fixed(program,Kind::program,length,4,false))return false;
            shader_bytes_+=length;
        }
        else if(program)return fail("shader program with zero size");
        return remember(*ref,kind,std::move(*name));
    }
    bool technique(std::uint32_t ptr){
        if(!ptr)return true;
        if(ptr!=inline_ref)return known(ptr,Kind::technique);
        if(pos_>bytes_.size()||bytes_.size()-pos_<8)return fail("truncated technique header");
        auto count=t16(bytes_,pos_+6);
        if(count>256)return fail("technique pass count");
        auto ref=reserve(8+std::size_t(count)*20,4);
        auto h=take(8+std::size_t(count)*20);
        if(!ref||!h)return false;
        for(unsigned j=0;j<count;++j){
            auto pass=h->subspan(8+j*20,20);
            if(!declaration(t32(pass,0))||!shader(t32(pass,4),Kind::vs)||!shader(t32(pass,8),Kind::ps))return false;
            unsigned n=unsigned(pass[12])+pass[13]+pass[14];auto args=t32(pass,16);
            if(!n){if(args)return fail("zero argument count with pointer");continue;}
            if(args!=inline_ref)return fail("unsupported argument array reference");
            auto ar=reserve(n*8,4);auto entries=take(n*8);
            if(!ar||!entries||!remember(*ar,Kind::args))return false;
            for(unsigned k=0;k<n;++k){
                auto type=t16(*entries,k*8);
                if(type>7)return fail("unknown shader argument type");
                if((type==1||type==7)&&!fixed(t32(*entries,k*8+4),Kind::literal,16,4,true))return false;
            }
        }
        auto name=string(t32(*h,0));if(!name)return false;
        return remember(*ref,Kind::technique,std::move(*name));
    }
public:
    TechniqueReader(Span bytes,const ZoneCatalog& cat):bytes_(bytes),catalog_(cat){
        // Replay the virtual block allocation for the string pointer array, inline strings and asset table.
        std::size_t p=60+std::size_t(cat.script_strings)*4;
        virtual_pos_=std::size_t(cat.script_strings)*4;
        for(unsigned i=0;i<cat.script_strings;++i){
            auto raw=t32(bytes,60+4*i);
            if(raw==inline_ref){
                auto tail=bytes.subspan(p);auto end=std::find(tail.begin(),tail.end(),0);
                if(end==tail.end()){tracking_=false;break;}
                auto n=static_cast<std::size_t>(end-tail.begin())+1;
                auto ref=reserve(n,1);
                if(!ref||!remember(*ref,Kind::string,std::string(reinterpret_cast<const char*>(tail.data()),n-1))){tracking_=false;break;}
                p+=n;
            }
        }
        if(tracking_&&cat.assets.size()){
            auto table=reserve(cat.assets.size()*8,4);
            if(!table)tracking_=false;else table_ref_=*table;
        }
        error_.clear();
    }
    // Existing raw/map prefix handling can keep working for old synthetic fixtures
    // without declared virtual blocks; such fixtures cannot claim reusable technique support.
    void simple(std::uint32_t type,const std::string& name,std::size_t stored){
        if(!tracking_)return;
        auto n=reserve(name.size()+1,1),b=reserve(stored,1);
        if(!n||!b||!remember(*n,Kind::string,name))tracking_=false;
        (void)type;error_.clear();
    }
    std::optional<std::string> read(std::size_t at,ZoneRef source,std::size_t index){
        pos_=at;error_.clear();
        if(at>bytes_.size()||index>=catalog_.assets.size()){fail("invalid asset cursor");return std::nullopt;}
        if(!tracking_){fail("virtual block accounting unavailable");return std::nullopt;}
        std::optional<std::uint32_t> alias;
        auto kind=source.kind;
        if(kind==ZoneRefKind::block_offset){
            auto raw=(std::uint32_t(source.block)<<28)+source.offset+1;
            if(!known(raw,Kind::asset))return std::nullopt;
            auto name=objects_.at(raw).name;
            if(!remember(table_ref_+static_cast<std::uint32_t>(index*8+4),Kind::asset,name))return std::nullopt;
            return name;
        }
        if(kind==ZoneRefKind::insert){alias=reserve(4,4);if(!alias)return std::nullopt;}
        else if(kind!=ZoneRefKind::inline_data){fail("unsupported top-level technique set reference");return std::nullopt;}
        auto header=take(148);
        if(!header)return std::nullopt;
        if(catalog_.block_sizes[0]<148){fail("temporary block capacity");return std::nullopt;}
        if((*header)[4]>11){fail("unknown world vertex format");return std::nullopt;}
        if(t32(*header,8)){fail("unsupported remapped technique set");return std::nullopt;}
        auto name=string(t32(*header,0));if(!name)return std::nullopt;
        for(unsigned j=0;j<34;++j)if(!technique(t32(*header,12+4*j)))return std::nullopt;
        if(alias&&!remember(*alias,Kind::asset,*name))return std::nullopt;
        if(!remember(table_ref_+static_cast<std::uint32_t>(index*8+4),Kind::asset,*name))return std::nullopt;
        return name;
    }
    std::size_t offset()const{return pos_;}
    std::size_t reused()const{return reused_;}
    std::size_t shader_bytes()const{return shader_bytes_;}
    const std::string& error()const{return error_;}
};
}
