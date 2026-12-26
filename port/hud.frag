#version 460
layout(std430,binding=0) readonly buffer Images { uint pixels[]; };
layout(location=0) in vec2 uv;
layout(location=2) flat in uvec4 info;
layout(location=0) out vec4 result;

vec4 readSub(ivec2 p){
    return unpackUnorm4x8(pixels[info.y+uint(256*p.y+p.x)]);
}
float pill(vec2 p,vec2 halfSize,float r){
    vec2 d=abs(p)-halfSize+r;
    return 1.0-smoothstep(r-1.0,r,length(max(d,vec2(0))));
}
void main(){
    // The HUD is measured in Switch pixels. Sample equally along both
    // axes even if the course camera or render scale changes.
    vec2 p=uv;
    vec4 ink=vec4(0.055,0.095,0.16,0.86);
    vec2 delta=p-vec2(1208,64);
    if(length(delta)<59.0){
        result=length(delta)<54.0?readSub(ivec2(vec2(216,152)+delta*0.56)):ink;
        return;
    }
    if((info.z&1u)!=0u && p.y>56.0){
        float a=pill(p-vec2(116,84),vec2(98,28),18.0);
        if(a>0.0){
            int k=clamp(int((p.x-26.0)/60.0),0,2);
            vec2 d=p-vec2(56+60*k,84);
            result=length(d)<20.0?readSub(ivec2(vec2(48+44*k,166-6*k)+d*0.85)):ink;
            result.a*=a;
            return;
        }
    }
    if((info.z&2u)!=0u){
        float a=pill(p-vec2(96,30),vec2(78,23),16.0);
        if(a>0.0){
            vec2 d=p-vec2(96,30);
            ivec2 source=ivec2(vec2(208,18)+d*0.5);
            vec4 c=readSub(source);
            bool art=abs(d.x)<70.0 && abs(d.y)<20.0 && (c.r<0.73||c.g<0.62||
                     (source.x>=218 && min(c.r,min(c.g,c.b))>0.92));
            result=art?c:ink;
            result.a*=a;
            return;
        }
    }
    discard;
}
