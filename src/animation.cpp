// SPDX-License-Identifier: GPL-3.0-only
#include "openiw/animation.hpp"
#include <algorithm>
#include <cmath>
namespace openiw {
std::optional<std::vector<Bone>> interpolate_pose(std::span<const Bone> a,std::span<const Bone> b,float alpha){
    if(a.size()!=b.size()||a.size()>255||!std::isfinite(alpha))return std::nullopt;
    alpha=std::clamp(alpha,0.f,1.f);
    std::vector<Bone> result(a.begin(),a.end());
    for(std::size_t i=0;i<a.size();++i){
        if(a[i].script_name!=b[i].script_name||a[i].parent!=b[i].parent||a[i].parent<-1||a[i].parent>=static_cast<int>(i))return std::nullopt;
        float dot=0,na=0,nb=0;
        for(unsigned j=0;j<4;++j){
            auto x=a[i].rotation[j],y=b[i].rotation[j];
            if(!std::isfinite(x)||!std::isfinite(y))return std::nullopt;
            dot+=x*y;na+=x*x;nb+=y*y;
        }
        if(!std::isfinite(na)||!std::isfinite(nb)||na<1e-12f||nb<1e-12f)return std::nullopt;
        float sum=0;
        for(unsigned j=0;j<4;++j){
            auto x=a[i].rotation[j]/std::sqrt(na),y=b[i].rotation[j]/std::sqrt(nb)*(dot<0?-1.f:1.f);
            auto v=x+(y-x)*alpha;result[i].rotation[j]=v;sum+=v*v;
        }
        if(sum<1e-12f)return std::nullopt;
        for(auto& q:result[i].rotation)q/=std::sqrt(sum);
        for(unsigned j=0;j<3;++j){
            auto x=a[i].translation[j],y=b[i].translation[j];
            if(!std::isfinite(x)||!std::isfinite(y))return std::nullopt;
            auto v=std::lerp(x,y,alpha);if(!std::isfinite(v))return std::nullopt;
            result[i].translation[j]=v;
        }
    }
    return result;
}

std::optional<std::vector<Bone>> sample_pose_keys(std::span<const PoseKey> keys,float seconds,bool loop){
    if(keys.empty()||keys.size()>4096||!std::isfinite(seconds)||keys.front().time!=0.f)return std::nullopt;
    for(std::size_t i=0;i<keys.size();++i){
        if(!std::isfinite(keys[i].time)||keys[i].time<0||keys[i].time>3600||
           (i&&keys[i].time<=keys[i-1].time)||keys[i].bones.size()!=keys.front().bones.size()||keys[i].bones.size()>255)return std::nullopt;
    }
    for(const auto& key:keys)for(std::size_t i=0;i<key.bones.size();++i)
        if(key.bones[i].script_name!=keys.front().bones[i].script_name||
           key.bones[i].parent!=keys.front().bones[i].parent)return std::nullopt;
    const auto duration=keys.back().time;
    if(loop&&duration>0){seconds=std::fmod(seconds,duration);if(seconds<0)seconds+=duration;}
    else seconds=std::clamp(seconds,0.f,duration);
    auto upper=std::upper_bound(keys.begin(),keys.end(),seconds,[](float t,const PoseKey& k){return t<k.time;});
    if(upper==keys.begin())return interpolate_pose(keys.front().bones,keys.front().bones,0);
    if(upper==keys.end())return interpolate_pose(keys.back().bones,keys.back().bones,0);
    const auto& a=*(upper-1);const auto& b=*upper;
    return interpolate_pose(a.bones,b.bones,(seconds-a.time)/(b.time-a.time));
}
}
