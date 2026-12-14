// SPDX-License-Identifier: GPL-3.0-only
#pragma once
#include "openiw/mesh.hpp"
#include <memory>
namespace openiw {
struct ExploreCamera {
    std::array<float,3> position{0.f,0.f,2.5f};
    float yaw{},pitch{};
    std::array<float,16> matrix(float aspect)const;
    std::array<float,3> displacement(float side,float forward,float vertical,float seconds)const;
};
class SceneCollision {
    struct Impl;
    std::unique_ptr<Impl> impl_;
public:
    SceneCollision();
    ~SceneCollision();
    bool init(const Mesh&);
    bool ready()const;
    std::optional<std::array<float,3>> floor_start(float x,float z,float reference_y=2.f,float depth=4.f)const;
    std::array<float,3> slide_capsule(std::array<float,3> from,std::array<float,3> delta,bool& grounded)const;
    // Sphere sweep in normalized preview coordinates, not a retail character controller.
    std::array<float,3> move(std::array<float,3> from,std::array<float,3> delta)const;
};
struct WalkController {
    ExploreCamera camera;
    std::array<float,3> center{};
    float vertical_speed{},accumulator{};
    bool grounded{},active{};
    std::array<float,3> restart_center{};
    bool reset(const SceneCollision&,float x=0,float z=0,float reference_y=2.f,float depth=4.f);
    void update(const SceneCollision&,float side,float forward,float seconds);
};
Mesh navigation_demo();
}
