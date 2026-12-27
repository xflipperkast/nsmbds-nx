#version 460
layout(std430,binding=0) readonly buffer Images { uint pixels[]; };
layout(location=0) in vec2 uv;
layout(location=1) in vec4 color;
layout(location=2) flat in uvec4 info;
layout(location=3) flat in uint attr;
layout(location=0) out vec4 result;

int coord(int v,int size,uint flags){
    if((flags&1u)==0u)return clamp(v,0,size-1);
    if((flags&4u)!=0u && (v&size)!=0)v=~v;
    return v&(size-1);
}
void main(){
    uint fmt=info.x, base=info.y, bright=info.z, kind=info.w;
    vec4 c=color;
    // The DS indexes toon colors by interpolated red, before texturing.
    // Screen layers and ordinary polygons have no palette offset.
    uint toon=bright>>16;
    bright&=65535u;
    if(toon!=0u && (attr&48u)==32u && (kind==0u || kind>4u)){
        uint shade=uint(clamp(c.r*31.0+0.0001,0.0,31.0));
        c.rgb=unpackUnorm4x8(pixels[(toon<<5)+shade]).rgb;
    }
    if(kind>4u){
        int w=int(fmt), h=int(kind)-4;
        ivec2 pos=ivec2(floor(uv));
        int x=coord(pos.x,w,attr);
        int y=coord(pos.y,h,attr>>1);
        vec4 t=unpackUnorm4x8(pixels[base+uint(x+y*w)]);
        if((attr&48u)==16u){
            if(t.a==0.0)discard;
            c.rgb=mix(c.rgb,t.rgb,t.a*(255.0/31.0));
        }else c*=t;
    }else if(kind!=0u){
        ivec2 p=clamp(ivec2(uv),ivec2(0),ivec2(int(fmt)-1,191));
        c=unpackUnorm4x8(pixels[base+uint(p.x)+fmt*uint(p.y)]);
        if(kind!=2u)c.a=1.0;
    }
    if(c.a<=0.0)discard;
    float amount=min(1.0,float(bright&31u)/16.0);
    if((bright>>14)==1u)c.rgb=mix(c.rgb,vec3(1),amount);
    if((bright>>14)==2u)c.rgb*=1.0-amount;
    result=c;
}
