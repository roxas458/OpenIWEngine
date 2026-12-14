#version 450
layout(location=0) in vec3 shade;
layout(location=1) in vec2 texcoord;
layout(location=2) in vec2 lightcoord;
layout(location=0) out vec4 result;
layout(set=2,binding=0) uniform sampler2D albedo;
layout(set=2,binding=1) uniform sampler2D lightmap;
void main(){result=vec4(texture(albedo,texcoord).rgb*shade*texture(lightmap,lightcoord).rgb,1.0);}
