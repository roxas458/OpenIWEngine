// SPDX-License-Identifier: GPL-3.0-only
#include "openiw/navigation.hpp"
#include <algorithm>
#include <cmath>
#include <btBulletCollisionCommon.h>
namespace openiw {
std::array<float,16> ExploreCamera::matrix(float aspect)const{
    const float c=std::cos(yaw),s=std::sin(yaw),p=std::cos(pitch),q=std::sin(pitch);
    // Right, up and backward camera axes, with a right-handed view looking down -Z.
    std::array<float,3> r{c,0,s},u{-s*q,p,c*q},b{-s*p,-q,c*p};
    auto dot=[&](auto v){return v[0]*position[0]+v[1]*position[1]+v[2]*position[2];};
    std::array<float,16> view{r[0],u[0],b[0],0,r[1],u[1],b[1],0,r[2],u[2],b[2],0,-dot(r),-dot(u),-dot(b),1};
    const float f=1.5f,n=.01f,z=100.f;
    std::array<float,16> projection{f/std::max(.1f,aspect),0,0,0,0,f,0,0,0,0,-z/(z-n),-1,0,0,-z*n/(z-n),0},out{};
    for(unsigned col=0;col<4;++col)for(unsigned row=0;row<4;++row)for(unsigned k=0;k<4;++k)out[col*4+row]+=projection[k*4+row]*view[col*4+k];
    return out;
}
std::array<float,3> ExploreCamera::displacement(float side,float forward,float vertical,float seconds)const{
    if(!std::isfinite(side)||!std::isfinite(forward)||!std::isfinite(vertical)||!std::isfinite(seconds)||!std::isfinite(yaw))return {};
    side=std::clamp(side,-1.f,1.f);forward=std::clamp(forward,-1.f,1.f);vertical=std::clamp(vertical,-1.f,1.f);
    const float n=std::max(1.f,std::sqrt(side*side+forward*forward+vertical*vertical));
    const float speed=.8f*std::clamp(seconds,0.f,.05f)/n;
    return {speed*(std::cos(yaw)*side+std::sin(yaw)*forward),speed*vertical,speed*(std::sin(yaw)*side-std::cos(yaw)*forward)};
}
struct SceneCollision::Impl {
    btDefaultCollisionConfiguration config;
    btCollisionDispatcher dispatcher{&config};
    btDbvtBroadphase broadphase;
    btCollisionWorld world{&dispatcher,&broadphase,&config};
    std::vector<btScalar> points;
    std::vector<int> indices;
    std::unique_ptr<btTriangleIndexVertexArray> triangles;
    std::unique_ptr<btBvhTriangleMeshShape> shape;
    btCollisionObject object;
    ~Impl(){if(shape)world.removeCollisionObject(&object);}
};
SceneCollision::SceneCollision()=default;
SceneCollision::~SceneCollision()=default;
bool SceneCollision::init(const Mesh& mesh){
    impl_.reset();
    if(mesh.indices.empty()||mesh.indices.size()%3||mesh.indices.size()>1500000||mesh.vertices.empty()||mesh.vertices.size()>500000)return false;
    auto next=std::make_unique<Impl>();
    next->points.reserve(mesh.vertices.size()*3);next->indices.reserve(mesh.indices.size());
    for(const auto& v:mesh.vertices){
        if(!std::isfinite(v.x)||!std::isfinite(v.y)||!std::isfinite(v.z)||std::abs(v.x)>1e5f||std::abs(v.y)>1e5f||std::abs(v.z)>1e5f)return false;
        next->points.insert(next->points.end(),{btScalar(v.x),btScalar(v.y),btScalar(v.z)});
    }
    for(std::size_t i=0;i<mesh.indices.size();i+=3){
        btVector3 p[3];
        for(unsigned j=0;j<3;++j){
            auto index=mesh.indices[i+j];if(index>=mesh.vertices.size())return false;
            const auto& v=mesh.vertices[index];p[j]=btVector3(v.x,v.y,v.z);
        }
        if((p[1]-p[0]).cross(p[2]-p[0]).length2()>1e-14f)
            for(unsigned j=0;j<3;++j)next->indices.push_back(static_cast<int>(mesh.indices[i+j]));
    }
    if(next->indices.empty())return false;
    next->triangles=std::make_unique<btTriangleIndexVertexArray>(static_cast<int>(next->indices.size()/3),next->indices.data(),static_cast<int>(3*sizeof(int)),
        static_cast<int>(mesh.vertices.size()),next->points.data(),static_cast<int>(3*sizeof(btScalar)));
    next->shape=std::make_unique<btBvhTriangleMeshShape>(next->triangles.get(),true);
    next->shape->setMargin(.001f);
    next->object.setCollisionShape(next->shape.get());
    btTransform t;t.setIdentity();next->object.setWorldTransform(t);
    next->world.addCollisionObject(&next->object);impl_=std::move(next);return true;
}
bool SceneCollision::ready()const{return bool(impl_);}
std::array<float,3> SceneCollision::move(std::array<float,3> from,std::array<float,3> delta)const{
    for(unsigned j=0;j<3;++j)if(!std::isfinite(from[j])||!std::isfinite(delta[j]))return from;
    if(!impl_)return from;
    btVector3 start(from[0],from[1],from[2]),step(delta[0],delta[1],delta[2]);
    if(step.length2()<1e-14f)return from;
    btTransform a,b;a.setIdentity();b.setIdentity();a.setOrigin(start);b.setOrigin(start+step);
    btSphereShape sphere(.025f);
    btCollisionWorld::ClosestConvexResultCallback hit(start,start+step);
    impl_->world.convexSweepTest(&sphere,a,b,hit);
    auto fraction=hit.hasHit()?std::max(btScalar(0),hit.m_closestHitFraction-btScalar(.01)):btScalar(1);
    auto end=start+step*fraction;return {float(end.x()),float(end.y()),float(end.z())};
}

std::optional<std::array<float,3>> SceneCollision::floor_start(float x,float z,float reference_y,float depth)const{
    if(!impl_||!std::isfinite(x)||!std::isfinite(z)||!std::isfinite(reference_y)||!std::isfinite(depth)||depth<=0)return std::nullopt;
    btVector3 a(x,reference_y,z),b(x,reference_y-depth,z);
    btCollisionWorld::ClosestRayResultCallback hit(a,b);
    impl_->world.rayTest(a,b,hit);
    if(!hit.hasHit()||hit.m_hitNormalWorld.y()<.55f)return std::nullopt;
    return std::array<float,3>{x,float(hit.m_hitPointWorld.y())+.086f,z};
}
std::array<float,3> SceneCollision::slide_capsule(std::array<float,3> from,std::array<float,3> delta,bool& grounded)const{
    grounded=false;
    if(!impl_)return from;
    for(unsigned j=0;j<3;++j)if(!std::isfinite(from[j])||!std::isfinite(delta[j]))return from;
    btVector3 current(from[0],from[1],from[2]),remaining(delta[0],delta[1],delta[2]);
    btCapsuleShape capsule(.025f,.12f);
    for(unsigned pass=0;pass<4&&remaining.length2()>1e-12f;++pass){
        btTransform a,b;a.setIdentity();b.setIdentity();a.setOrigin(current);b.setOrigin(current+remaining);
        btCollisionWorld::ClosestConvexResultCallback hit(current,current+remaining);
        impl_->world.convexSweepTest(&capsule,a,b,hit);
        if(!hit.hasHit()){current+=remaining;break;}
        auto normal=hit.m_hitNormalWorld;
        if(normal.length2()<1e-8f)break;
        normal.normalize();
        if(normal.y()>.55f&&remaining.y()<0)grounded=true;
        const auto fraction=std::max(btScalar(0),hit.m_closestHitFraction-btScalar(.0005)/std::max(btScalar(.0005),remaining.length()));
        current+=remaining*fraction;
        remaining*=btScalar(1)-hit.m_closestHitFraction;
        const auto into=remaining.dot(normal);
        if(into<0)remaining-=normal*into;
        else break;
    }
    return {float(current.x()),float(current.y()),float(current.z())};
}
bool WalkController::reset(const SceneCollision& collision,float x,float z,float reference_y,float depth){
    auto start=collision.floor_start(x,z,reference_y,depth);
    active=bool(start);grounded=false;vertical_speed=accumulator=0;
    if(!start)return false;
    center=restart_center=*start;camera.position={center[0],center[1]+.065f,center[2]};
    return true;
}
void WalkController::update(const SceneCollision& collision,float side,float forward,float seconds){
    if(!active||!std::isfinite(seconds)||!std::isfinite(side)||!std::isfinite(forward))return;
    accumulator=std::min(.1f,accumulator+std::clamp(seconds,0.f,.1f));
    constexpr float step=1.f/120.f;
    for(unsigned i=0;i<12&&accumulator>=step;++i){
        accumulator-=step;
        auto delta=camera.displacement(side,forward,0,step);
        vertical_speed=std::max(-2.f,vertical_speed-2.5f*step);
        delta[1]=vertical_speed*step;
        center=collision.slide_capsule(center,delta,grounded);
        if(grounded)vertical_speed=0;
        if(center[1]<-3.f){center=restart_center;vertical_speed=accumulator=0;grounded=false;break;}
    }
    camera.position={center[0],center[1]+.065f,center[2]};
}
Mesh navigation_demo(){
    Mesh m;
    auto quad=[&](std::array<float,3> a,std::array<float,3> b,std::array<float,3> c,std::array<float,3> d,float r,float g,float blue){
        auto first=static_cast<std::uint32_t>(m.vertices.size());
        for(auto p:{a,b,c,d})m.vertices.push_back({p[0],p[1],p[2],r,g,blue,(p==b||p==c)?1.f:0.f,(p==c||p==d)?1.f:0.f});
        m.indices.insert(m.indices.end(),{first,first+1,first+2,first,first+2,first+3});
    };
    quad({-1,-.5f,-1},{-1,-.5f,1},{1,-.5f,1},{1,-.5f,-1},.75f,.8f,.85f);
    quad({-1,-.5f,-1},{1,-.5f,-1},{1,.5f,-1},{-1,.5f,-1},.5f,.7f,.8f);
    quad({-1,-.5f,1},{-1,-.5f,-1},{-1,.5f,-1},{-1,.5f,1},.8f,.6f,.45f);
    quad({1,-.5f,-1},{1,-.5f,1},{1,.5f,1},{1,.5f,-1},.65f,.7f,.55f);
    quad({1,-.5f,1},{-1,-.5f,1},{-1,.5f,1},{1,.5f,1},.65f,.55f,.7f);
    return m;
}
}
