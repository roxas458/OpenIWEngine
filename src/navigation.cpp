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
    const float n=std::max(1.f,std::sqrt(side*side+forward*forward+vertical*vertical));
    const float speed=.8f*std::clamp(seconds,0.f,.05f)/n;
    return {speed*(std::cos(yaw)*side+std::sin(yaw)*forward),speed*vertical,speed*(std::sin(yaw)*side-std::cos(yaw)*forward)};
}
struct SceneCollision::Impl {
    btDefaultCollisionConfiguration config;
    btCollisionDispatcher dispatcher{&config};
    btDbvtBroadphase broadphase;
    btCollisionWorld world{&dispatcher,&broadphase,&config};
    btTriangleMesh triangles;
    std::unique_ptr<btBvhTriangleMeshShape> shape;
    btCollisionObject object;
    ~Impl(){if(shape)world.removeCollisionObject(&object);}
};
SceneCollision::SceneCollision()=default;
SceneCollision::~SceneCollision()=default;
bool SceneCollision::init(const Mesh& mesh){
    impl_.reset();
    if(mesh.indices.empty()||mesh.indices.size()%3||mesh.indices.size()>1500000)return false;
    auto next=std::make_unique<Impl>();
    for(std::size_t i=0;i<mesh.indices.size();i+=3){
        btVector3 p[3];
        for(unsigned j=0;j<3;++j){
            auto index=mesh.indices[i+j];if(index>=mesh.vertices.size())return false;
            const auto& v=mesh.vertices[index];
            if(!std::isfinite(v.x)||!std::isfinite(v.y)||!std::isfinite(v.z))return false;
            p[j]=btVector3(v.x,v.y,v.z);
        }
        if((p[1]-p[0]).cross(p[2]-p[0]).length2()>1e-14f)next->triangles.addTriangle(p[0],p[1],p[2],false);
    }
    if(!next->triangles.getNumTriangles())return false;
    next->shape=std::make_unique<btBvhTriangleMeshShape>(&next->triangles,true);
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
}
