#version 460
layout(std430,binding=0) readonly buffer Images { uint pixels[]; };
layout(location=0) in vec2 uv;
layout(location=2) flat in uvec4 info;
layout(location=3) flat in uint topRow;
layout(location=0) out vec4 result;

vec4 readSub(ivec2 p){
    return unpackUnorm4x8(pixels[info.y+uint(256*p.y+p.x)]);
}
float pill(vec2 p,vec2 halfSize,float r){
    vec2 d=abs(p)-halfSize+r;
    return 1.0-smoothstep(r-1.0,r,length(max(d,vec2(0))));
}
// Pixel labels for the other player. The score and lives below are
// the game's own animated sprites, including the ten-star layout.
bool glyph(int n,vec2 p){
    int bits=n==1?0x2c97:n==2?0x73e7:0x7be4;
    ivec2 q=ivec2(floor(p/5.0));
    if(q.x<0||q.y<0||q.x>=3||q.y>=5)return false;
    return (bits&(1<<(14-q.x-q.y*3)))!=0;
}
vec4 arena(vec2 p){
    vec4 trim=(info.z&65536u)==0u?vec4(0.9,0.12,0.21,1):vec4(0.04,0.7,0.29,1);
    vec4 dark=vec4(0.03,0.05,0.12,0.85);
    if(p.y<2.0 || p.y>=358.0)return dark;
    // The top 32 DS rows are outside the arena crop. Reposition both
    // PlayerPanel sprite groups and this camera's coin counter, preserving
    // alpha so the unoccupied star and life slots stay transparent.
    if(p.y>=4.0 && p.y<68.0){
        int x=-1;
        if(p.x>=8.0 && p.x<200.0)x=int((p.x-8.0)*0.5);
        if(p.x>=1080.0 && p.x<1272.0)x=160+int((p.x-1080.0)*0.5);
        if(p.x>=946.0 && p.x<1074.0 && p.y<36.0)x=96+int((p.x-946.0)*0.5);
        if(x>=0){
            int row=int((p.y-4.0)*0.5);
            uint origin=info.y-info.x*192u+(info.x-256u)/2u;
            vec4 c=unpackUnorm4x8(pixels[origin+info.x*uint(row)+uint(x)]);
            if(c.a>0.0)return c;
        }
    }
    if(abs(p.x-640.0)<255.0 && abs(p.y-26.0)<22.0){
        vec2 d=p-vec2(640,26);
        vec4 c=readSub(ivec2(vec2(128,48)+d/2.2));
        if(c.r<0.44 || max(c.r,c.g)-c.b>0.12 || c.b-c.r>0.18)return c;
    }
    vec2 d=p-vec2(1231,310);
    if(length(d)<44.0)return length(d)<40.0?readSub(ivec2(vec2(216,152)+d*0.75)):trim;
    if(info.w!=0u){
        bool p1=(info.z&65536u)!=0u;
        vec4 tag=p1?vec4(1,0.1,0.14,1):vec4(0.03,0.88,0.26,1);
        vec2 scale=vec2(1280,360)/vec2(info.x,192u-topRow);
        vec2 pos=vec2(float(info.w&65535u),float(info.w>>16)-float(topRow)-34.0);
        vec2 q=p-pos*scale;
        if(glyph(0,(q+vec2(14,10))*1.25)||glyph(p1?1:2,(q+vec2(-2,10))*1.25))return tag;
        if(abs(q.x)<17.0 && abs(q.y)<12.0)return dark;
        if(q.y>=12.0 && abs(q.x)<(25.0-q.y)*0.7)return tag;
    }
    discard;
}
void main(){
    // The HUD is measured in Switch pixels. Sample equally along both
    // axes even if the course camera or render scale changes.
    vec2 p=uv;
    if((info.z&0x80000000u)!=0u){result=arena(p);return;}
    vec4 ink=vec4(0.055,0.095,0.16,0.86);
    vec2 delta=p-vec2(1208,656);
    if(length(delta)<59.0){
        result=length(delta)<54.0?readSub(ivec2(vec2(216,152)+delta*0.56)):ink;
        return;
    }
    if((info.z&1u)!=0u && p.y<68.0){
        float a=pill(p-vec2(1176,33),vec2(98,28),18.0);
        if(a>0.0){
            int k=clamp(int((p.x-1086.0)/60.0),0,2);
            vec2 d=p-vec2(1116+60*k,33);
            result=length(d)<20.0?readSub(ivec2(vec2(48+44*k,166-6*k)+d*0.85)):ink;
            result.a*=a;
            return;
        }
    }
    if((info.z&2u)!=0u){
        float a=pill(p-vec2(112,33),vec2(84,26),16.0);
        if(a>0.0){
            vec2 d=p-vec2(112,33);
            ivec2 source=ivec2(vec2(207,20)+d*0.5);
            vec4 c=readSub(source);
            result=source.x>=170 && c.a>0.5?c:ink;
            result.a*=a;
            return;
        }
    }
    discard;
}
