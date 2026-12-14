// SPDX-License-Identifier: GPL-3.0-only
#include "openiw/navigation.hpp"
#include "openiw/iw3_runtime.hpp"
#include <cmath>
int main(){
    using namespace openiw;
    Mesh m;
    m.vertices={{-1,-1,0,1,1,1},{1,-1,0,1,1,1},{0,1,0,1,1,1}};m.indices={0,1,2};
    SceneCollision collision;if(!collision.init(m)||!collision.ready())return 1;
    auto p=collision.move({0,0,1},{0,0,-2});
    if(!(p[2]>0&&p[2]<.2f))return 2;
    auto q=collision.move({2,0,1},{0,0,-2});if(std::abs(q[2]+1)>1e-5f)return 3;
    ExploreCamera c;auto d=c.displacement(0,1,0,.05f);if(d[2]>=0)return 4;
    for(float x:c.matrix(1.7f))if(!std::isfinite(x))return 5;
    Bytes h{1,0,1,0,1,0,1,0,21,0,0,0,4,0,0,0};
    auto texture=decode_embedded_image(h,Bytes{1,2,3,255});
    if(!texture||texture->rgba!=Bytes{3,2,1,255})return 6;
    h[0]=2;if(decode_embedded_image(h,Bytes{1,2,3,255}))return 7;
    std::array<std::uint32_t,9> sizes{};sizes[4]=1024;
    ZoneArena arena(sizes);
    auto name=arena.append(4,1,Bytes{'c','l','i','p',0});
    if(!name)return 8;
    Bytes anim(88);
    auto put=[&](unsigned offset,std::uint32_t word){for(unsigned j=0;j<4;++j)anim[offset+j]=static_cast<std::uint8_t>(word>>(j*8));};
    put(0,ZoneArena::encode(*name));anim[14]=12;anim[16]=1;put(40,0x41f00000u);
    auto a=arena.append(4,4,anim);if(!a)return 9;
    auto info=read_resolved_animation(arena,ZoneArena::encode(*a));
    if(!info||info->frames!=12||info->fps!=30.f||!info->loop)return 10;
    auto streams=read_resolved_animation_streams(arena,ZoneArena::encode(*a));
    if(!streams||streams->info.frames!=12)return 11;
    anim[4]=1;auto invalid=arena.append(4,4,anim);
    if(!invalid||read_resolved_animation_streams(arena,ZoneArena::encode(*invalid)))return 12;
    return 0;
}
