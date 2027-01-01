#version 460
// Fast path for ordinary modulation without master fade.
layout(std430,binding=0) readonly buffer Images { uint pixels[]; };
layout(location=0) in vec2 uv;
layout(location=1) in vec4 color;
layout(location=2) flat in uvec4 info;
layout(location=3) flat in uint attr;
layout(location=0) out vec4 result;

void main(){
    // Solid geometry such as Scuttlebug silk has no texture coordinates
    // to resolve. Its interpolated vertex color already includes alpha.
    if(info.w==0u){
        if(color.a<=0.0)discard;
        result=color;
        return;
    }
    ivec2 size=ivec2(info.x,info.w-4u);
    ivec2 p=ivec2(floor(uv));
    ivec2 edge=size-1;
    ivec2 mirror=ivec2(int(attr>>2u),int(attr>>3u))&1;
    ivec2 folded=p^(-mirror & (min(p&size,ivec2(1))*-1));
    ivec2 repeatMask=-(ivec2(int(attr),int(attr>>1u))&1);
    ivec2 st=((folded&edge)&repeatMask)|(clamp(p,ivec2(0),edge)&~repeatMask);
    uint t=pixels[info.y+uint(st.x+size.x*st.y)];
    if(t<0x01000000u)discard;
    result=unpackUnorm4x8(t)*color;
}
