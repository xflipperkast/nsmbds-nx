#version 460
struct Vertex { vec4 clip; vec2 uv; uint color; uint attr; uvec4 info; };
layout(std430,binding=0) readonly buffer Geometry { Vertex vertices[]; };
layout(location=0) out vec2 uv;
layout(location=1) out vec4 color;
layout(location=2) flat out uvec4 info;
layout(location=3) flat out uint attr;
void main(){
    Vertex v=vertices[gl_VertexID];
    gl_Position=v.clip;
    uv=v.uv;
    color=unpackUnorm4x8(v.color);
    // Recover the original five-bit lighting index before interpolation.
    if((v.attr&48u)==32u && (v.info.z>>16)!=0u)
        color.r=round(color.r*31.0)/31.0;
    info=v.info;
    attr=v.attr;
    if(v.info.w==0u && (v.info.x&0x1c000000u)!=0u){
        uint fmt=v.info.x;
        uint w=8u<<((fmt>>20)&7u), h=8u<<((fmt>>23)&7u);
        info.x=w;
        info.w=h+4u;
        attr=((fmt>>16)&15u) | (v.attr&48u);
        if((v.attr&48u)!=16u)color.a*=255.0/31.0;
    }
}
