#version 450
layout(location=0) in vec3 shade;
layout(location=1) in vec2 texcoord;
layout(location=2) in vec2 lightcoord;
layout(location=0) out vec4 result;
layout(set=2,binding=0) uniform sampler2D albedo;
layout(set=2,binding=1) uniform sampler2D lightmap;
layout(set=2,binding=2) uniform sampler2D normalmap;
layout(set=2,binding=3) uniform sampler2D reflectionmap;
void main(){
    vec4 raw=texture(normalmap,texcoord);
    vec3 n=raw.xyz*2.0-1.0;
    n*=inversesqrt(max(dot(n,n),1e-6));
    float diffuse=clamp(dot(n,vec3(.36,.48,.8)),0.0,1.0);
    float factor=mix(1.0,(.25+.75*diffuse)/.85,raw.a);
    vec3 base=texture(albedo,texcoord).rgb*shade*texture(lightmap,lightcoord).rgb;
    vec3 reflected=texture(reflectionmap,texcoord).rgb*.12;
    result=vec4(clamp(base*factor+reflected,0.0,1.0),1.0);
}
