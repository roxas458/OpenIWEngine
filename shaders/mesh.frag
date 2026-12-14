#version 450
layout(location=0) in vec3 shade;
layout(location=1) in vec2 texcoord;
layout(location=0) out vec4 result;
layout(set=2,binding=0) uniform sampler2D albedo;
void main(){result=vec4(texture(albedo,texcoord).rgb*shade,1.0);}
