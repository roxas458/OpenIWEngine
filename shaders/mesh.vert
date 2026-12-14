#version 450
layout(location=0) in vec3 position;
layout(location=1) in vec3 color;
layout(location=2) in vec2 uv;
layout(location=0) out vec3 shade;
layout(location=1) out vec2 texcoord;
layout(set=1,binding=0) uniform Camera {mat4 mvp;} camera;
void main(){gl_Position=camera.mvp*vec4(position,1.0);shade=color;texcoord=uv;}
