// SPDX-License-Identifier: GPL-3.0-only
#include "openiw/navigation.hpp"
#include <cmath>
int main(){
    using namespace openiw;
    SceneCollision collision;if(!collision.init(navigation_demo()))return 1;
    WalkController walk;if(!walk.reset(collision))return 2;
    for(unsigned i=0;i<120;++i)walk.update(collision,0,0,1.f/120);
    if(!walk.grounded||std::abs(walk.center[1]+.415f)>.03f)return 3;
    for(unsigned i=0;i<480;++i)walk.update(collision,0,1,1.f/120);
    if(walk.center[2]<-1.f||walk.center[2]>-.7f)return 4;
    for(auto x:walk.camera.matrix(1.7f))if(!std::isfinite(x))return 5;
    return 0;
}
