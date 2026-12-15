// SPDX-License-Identifier: GPL-3.0-only
#include "openiw/formats.hpp"
#include <algorithm>
#include <array>
#include <cmath>
#include <miniz.h>
#include <string_view>

namespace openiw {
namespace {
std::uint16_t le16(std::span<const std::uint8_t> b, std::size_t p) {
    return static_cast<std::uint16_t>(b[p] | (static_cast<unsigned>(b[p+1]) << 8));
}
std::uint32_t le32(std::span<const std::uint8_t> b, std::size_t p) {
    return static_cast<std::uint32_t>(le16(b,p)) |
        (static_cast<std::uint32_t>(le16(b,p+2)) << 16);
}
bool magic(std::span<const std::uint8_t> b, std::string_view text) {
    return b.size() >= text.size() && std::equal(text.begin(), text.end(), b.begin());
}
}
std::optional<FastfileHeader> inspect_iw3_fastfile(std::span<const std::uint8_t> bytes) {
    if (bytes.size() < 12 || !magic(bytes, "IWffu100") || le32(bytes,8) != 5) return std::nullopt;
    return FastfileHeader{5};
}
std::optional<Texture> decode_iwi6_bgra(std::span<const std::uint8_t> bytes) {
    // IW3 version 6: only non-mipmapped 2D BGRA8, no cubemap/volume/streaming.
    if (bytes.size() < 28 || !magic(bytes,"IWi") || bytes[3] != 6 || bytes[4] != 1 ||
        !(bytes[5] & 2) || (bytes[5] & 28)) return std::nullopt;
    const auto w = le16(bytes,6), h = le16(bytes,8), depth = le16(bytes,10);
    if (!w || !h || w > 4096 || h > 4096 || depth != 1) return std::nullopt;
    const auto n = static_cast<std::size_t>(w) * h * 4;
    if (bytes.size() != 28 + n || le32(bytes,12) != bytes.size()) return std::nullopt;
    Texture out{w,h,Bytes(n)};
    for (std::size_t i = 0; i < n; i += 4) {
        out.rgba[i] = bytes[28+i+2];
        out.rgba[i+1] = bytes[28+i+1];
        out.rgba[i+2] = bytes[28+i];
        out.rgba[i+3] = bytes[28+i+3];
    }
    return out;
}

std::optional<Bytes> inflate_fastfile_bounded(std::span<const std::uint8_t> bytes,std::size_t limit){
    if(!inspect_iw3_fastfile(bytes)||bytes.size()<=12||bytes.size()>128u*1024u*1024u||!limit||limit>128u*1024u*1024u)return std::nullopt;
    Bytes output;
    std::array<std::uint8_t,32768> chunk{};
    mz_stream stream{};
    stream.next_in=bytes.data()+12;stream.avail_in=static_cast<unsigned>(bytes.size()-12);
    if(mz_inflateInit(&stream)!=MZ_OK)return std::nullopt;
    struct End {mz_stream* stream;~End(){mz_inflateEnd(stream);}} guard{&stream};
    for(;;){
        stream.next_out=chunk.data();
        stream.avail_out=static_cast<unsigned>(chunk.size());
        const auto before=stream.avail_in;
        const auto rc=mz_inflate(&stream,MZ_NO_FLUSH);
        const auto n=chunk.size()-stream.avail_out;
        if(n>limit-output.size()||(rc!=MZ_OK&&rc!=MZ_STREAM_END))return std::nullopt;
        output.insert(output.end(),chunk.begin(),chunk.begin()+n);
        if(rc==MZ_STREAM_END){if(stream.avail_in)return std::nullopt;return output;}
        if(!n&&before==stream.avail_in)return std::nullopt;
    }
}
std::optional<Bytes> inflate_fastfile_prefix(std::span<const std::uint8_t> bytes) {
    if (!inspect_iw3_fastfile(bytes) || bytes.size() <= 12) return std::nullopt;
    Bytes out(4096);
    mz_stream s{};
    s.next_in = bytes.data()+12;
    s.avail_in = static_cast<unsigned>(std::min<std::size_t>(bytes.size()-12,65536));
    s.next_out = out.data(); s.avail_out = static_cast<unsigned>(out.size());
    if (mz_inflateInit(&s) != MZ_OK) return std::nullopt;
    const auto status = mz_inflate(&s,MZ_NO_FLUSH);
    const auto size = s.total_out;
    mz_inflateEnd(&s);
    if ((status != MZ_OK && status != MZ_STREAM_END) || !size) return std::nullopt;
    out.resize(size); return out;
}
namespace {
using Pixel = std::array<std::uint8_t,4>;
Pixel rgb565(unsigned v) {
    return {static_cast<std::uint8_t>(((v>>11)&31)*255/31),
            static_cast<std::uint8_t>(((v>>5)&63)*255/63),
            static_cast<std::uint8_t>((v&31)*255/31),255};
}
Pixel mix(Pixel a, Pixel b, unsigned x,unsigned y) {
    Pixel p{}; for(unsigned i=0;i<4;++i) p[i]=static_cast<std::uint8_t>((a[i]*x+b[i]*y)/(x+y));
    return p;
}
std::array<std::uint8_t,16> bc4(std::span<const std::uint8_t> b){
    std::array<unsigned,8> palette{};
    palette[0]=b[0];palette[1]=b[1];
    if(palette[0]>palette[1])for(unsigned j=1;j<=6;++j)palette[j+1]=((7-j)*palette[0]+j*palette[1])/7;
    else{
        for(unsigned j=1;j<=4;++j)palette[j+1]=((5-j)*palette[0]+j*palette[1])/5;
        palette[6]=0;palette[7]=255;
    }
    std::uint64_t selectors=0;
    for(unsigned j=0;j<6;++j)selectors|=std::uint64_t(b[2+j])<<(8*j);
    std::array<std::uint8_t,16> result{};
    for(unsigned j=0;j<16;++j)result[j]=static_cast<std::uint8_t>(palette[(selectors>>(3*j))&7]);
    return result;
}
void block(std::span<const std::uint8_t> b,unsigned format,Texture& t,unsigned x,unsigned y) {
    if(format==14){
        const auto red=bc4(b.first(8)),green=bc4(b.subspan(8,8));
        for(unsigned j=0;j<16;++j){
            const auto px=x+j%4,py=y+j/4;
            if(px>=t.width||py>=t.height)continue;
            const auto i=4*(std::size_t(py)*t.width+px);
            t.rgba[i]=red[j];t.rgba[i+1]=green[j];t.rgba[i+2]=0;t.rgba[i+3]=255;
        }
        return;
    }
    const auto c = format==11 ? 0u : 8u;
    const auto a=le16(b,c), d=le16(b,c+2);
    std::array<Pixel,4> p{rgb565(a),rgb565(d),{},{}};
    if (a>d || format!=11) { p[2]=mix(p[0],p[1],2,1); p[3]=mix(p[0],p[1],1,2); }
    else {p[2]=mix(p[0],p[1],1,1); p[3]={0,0,0,0};}
    const auto selectors=le32(b,c+4);
    std::array<std::uint8_t,16> alpha{};
    if(format==13)alpha=bc4(b.first(8));
    for(unsigned j=0;j<16;++j) {
        const unsigned px=x+j%4, py=y+j/4;
        if(px>=t.width || py>=t.height) continue;
        auto q=p[(selectors>>(2*j))&3];
        if(format==12) q[3]=static_cast<std::uint8_t>(((b[j/2]>>(4*(j%2)))&15)*17);
        if(format==13) q[3]=alpha[j];
        std::copy(q.begin(),q.end(),t.rgba.begin()+4*(std::size_t(py)*t.width+px));
    }
}
}
bool reconstruct_normal_z(Texture& t){
    if(!t.width||!t.height||t.rgba.size()!=std::size_t(t.width)*t.height*4)return false;
    for(std::size_t i=0;i<t.rgba.size();i+=4){
        float x=t.rgba[i]/127.5f-1.f,y=t.rgba[i+1]/127.5f-1.f;
        const float xy=x*x+y*y;
        if(xy>1.f){const float scale=1.f/std::sqrt(xy);x*=scale;y*=scale;}
        const float z=std::sqrt(std::max(0.f,1.f-x*x-y*y));
        auto encode=[](float v){return static_cast<std::uint8_t>(std::lround(std::clamp(v*.5f+.5f,0.f,1.f)*255.f));};
        t.rgba[i]=encode(x);t.rgba[i+1]=encode(y);t.rgba[i+2]=encode(z);
    }
    return true;
}
std::optional<Texture> decode_iwi6(std::span<const std::uint8_t> b,std::size_t rgba_budget){
    return decode_iwi6_with_options(b,IwiDecodeOptions{rgba_budget});
}
std::optional<Texture> decode_iwi6_with_options(std::span<const std::uint8_t> b,const IwiDecodeOptions& options) {
    if(b.size()<28 || !magic(b,"IWi") || b[3]!=6 || (b[5]&28) ||
       ((b[4]<1||b[4]>5) && b[4]!=11 && b[4]!=12 && b[4]!=13 && b[4]!=14)) return std::nullopt;
    const unsigned w=le16(b,6), h=le16(b,8), depth=le16(b,10), f=b[4];
    if(!w||!h||w>4096||h>4096||depth!=1) return std::nullopt;
    constexpr unsigned channels[]={0,4,3,2,1,1};
    auto length=[&](unsigned x,unsigned y)->std::size_t {
        return f<=5 ? std::size_t(x)*y*channels[f] : std::size_t((x+3)/4)*((y+3)/4)*(f==11?8:16);
    };
    unsigned levels=1;
    if(!(b[5]&2)) for(unsigned n=std::max(w,h);n>1;n>>=1) ++levels;
    if(options.mip_level>=levels)return std::nullopt;
    unsigned selected=options.mip_level;
    while(options.fit_budget&&selected+1<levels&&std::size_t(std::max(1u,w>>selected))*std::max(1u,h>>selected)*4>options.rgba_budget)++selected;
    const unsigned dw=std::max(1u,w>>selected),dh=std::max(1u,h>>selected);
    const auto decoded_size=std::size_t(dw)*dh*4;
    if(decoded_size>options.rgba_budget)return std::nullopt;
    std::size_t expected=28,offset=0;
    for(unsigned l=levels;l-->0;) {
        if(l==selected)offset=expected;
        expected+=length(std::max(1u,w>>l),std::max(1u,h>>l));
        if(l<4 && le32(b,12+4*l)!=expected) return std::nullopt;
    }
    if(expected!=b.size()) return std::nullopt;
    Texture out{static_cast<std::uint16_t>(dw),static_cast<std::uint16_t>(dh),Bytes(decoded_size)};
    if(f<=5) for(std::size_t i=0;i<out.rgba.size();i+=4) {
        auto p=offset+(i/4)*channels[f];
        if(f==1||f==2){
            out.rgba[i]=b[p+2];out.rgba[i+1]=b[p+1];out.rgba[i+2]=b[p];
            out.rgba[i+3]=f==1?b[p+3]:255;
        }else if(f==3||f==4){
            out.rgba[i]=out.rgba[i+1]=out.rgba[i+2]=b[p];
            out.rgba[i+3]=f==3?b[p+1]:255;
        }else{
            out.rgba[i]=out.rgba[i+1]=out.rgba[i+2]=255;out.rgba[i+3]=b[p];
        }
    } else for(unsigned y=0;y<dh;y+=4) for(unsigned x=0;x<dw;x+=4) {
        const auto n=f==11?8u:16u; block(b.subspan(offset,n),f,out,x,y);offset+=n;
    }
    if(options.reconstruct_normal&&(f!=14||!reconstruct_normal_z(out)))return std::nullopt;
    return out;
}
}
