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
    const int shapes[13]=int[13](0x7b6f,0x2c97,0x73e7,0x73cf,0x5bc9,0x79cf,0x79ef,0x7249,0x7bef,0x7bcf,0x7be4,0x54a8,0x2bed);
    int bits=shapes[n];
    ivec2 q=ivec2(floor(p/5.0));
    if(q.x<0||q.y<0||q.x>=3||q.y>=5)return false;
    return (bits&(1<<(14-q.x-q.y*3)))!=0;
}
// Quantize both rings to the same 38-dot grid as the empty caption.
vec4 disc(vec2 d,float radius){
    vec2 dotPos=floor(d*(19.0/radius))+0.5;
    float r=length(dotPos);
    if(r>19.0)discard;
    if(r>18.0)return vec4(0,104,56,255)/255.0;
    if(r>16.0)return vec4(56,184,120,255)/255.0;
    return vec4(248,248,248,255)/255.0;
}
layout(std430,binding=1) readonly buffer LifeArt { uint art[2736]; uint badge[2088]; uint caption[234]; };
vec4 reserveBox(vec2 d,int i,bool showBadge,int power){
    if(showBadge){
        ivec2 b=ivec2(floor(d/1.125+vec2(14.5,51.0)));
        if(b.x>=0 && b.x<29 && b.y>=0 && b.y<18){
            vec4 tag=unpackUnorm4x8(badge[i*522+b.y*29+b.x]);
            if(tag.a>0.0)return tag;
        }
    }
    float radius=showBadge?44.0:59.0;
    vec4 base=disc(d,radius);
    if(power==0){
        ivec2 q=ivec2(floor(d*(19.0/radius)+vec2(13,5)));
        if(q.x>=0 && q.x<26 && q.y>=0 && q.y<9){
            vec4 c=unpackUnorm4x8(caption[26*q.y+q.x]);
            if(c.a>0.0)return c;
        }
    }
    return base;
}
vec4 arena(vec2 p){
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
    if(abs(d.x)<46.0 && d.y>=-58.0 && d.y<46.0){
        int seat=int((info.z>>16)&1u);
        int power=int(art[513]>>(8*seat))&255;
        // Versus uses a separate animated sub-screen sprite sheet.
        if(power!=0 && length(d)<36.0)return readSub(ivec2(vec2(216,152)+d*0.75));
        return reserveBox(d,seat,true,power);
    }
    if(info.w!=0u){
        bool p1=(info.z&65536u)!=0u;
        vec4 tag=p1?vec4(1,0.1,0.14,1):vec4(0.03,0.88,0.26,1);
        vec2 scale=vec2(1280,360)/vec2(info.x,192u-topRow);
        vec2 pos=vec2(float(info.w&65535u),float(info.w>>16)-float(topRow)-34.0);
        vec2 q=p-pos*scale;
        if(glyph(10,(q+vec2(14,10))*1.25)||glyph(p1?1:2,(q+vec2(-2,10))*1.25))return tag;
        if(abs(q.x)<17.0 && abs(q.y)<12.0)return dark;
        if(q.y>=12.0 && abs(q.x)<(25.0-q.y)*0.7)return tag;
    }
    discard;
}
// The DS life counter uses 4bpp OBJ tiles, including four OAM pieces for
// each portrait. The two patched portraits have their own palette.
vec4 obj(int tile,ivec2 p,int width,int pal,vec4 bg){
    int row=8*(tile+(p.y/8)*width+p.x/8)+(p.y&7);
    int idx=int(art[row]>>((p.x&7)*4))&15;
    if(idx==0)return bg;
    uint c=art[pal/4+idx/2]>>((idx&1)*16);
    return vec4(vec3(c&31u,(c>>5)&31u,(c>>10)&31u)/31.0,1.0);
}
vec4 lifeRow(vec2 p,vec4 ink){
    int row=int(floor((p.y-5.0)/58.0));
    if(p.y<5.0 || row>=int((info.w>>24)&7u))discard;
    vec2 d=p-vec2(112,33+58*row);
    int who=int((art[512]>>(8+row*2))&3u);
    int lives=row==0?int(art[512]&127u):int((info.w>>(8*max(0,row-1)))&127u);
    bool dead=(info.w&(1u<<(27+row)))!=0u;
    if(dead && lives>0 && (art[512]&(128u|(1u<<(16+row))))==0u && length(d-vec2(104,0))<17.0)
        return glyph(12,d-vec2(96.5,-12.5))?ink:vec4(0.55,1,0.84,1);
    float a=pill(d,vec2(84,26),16.0);
    if(a<=0.0)discard;
    vec4 c=dead?vec4(0.31,0.055,0.09,0.9):ink;
    ivec2 q=ivec2(floor(d*0.5))+ivec2(34,12);
    if(all(greaterThanEqual(q,ivec2(0))) && all(lessThan(q,ivec2(24)))){
        int base=who==0?24:who==1?33:who==2?51:42;
        int tile=q.y<16?(q.x<16?0:4):(q.x<16?6:8);
        c=obj(base+tile,q&15,q.x<16?2:1,who<2?1984:1920,c);
    }
    q.y-=4;
    if(q.y>=0 && q.y<16){
        if(q.x>=25 && q.x<41)c=obj(20,q-ivec2(25,0),2,1952,c);
        if(lives>=10 && q.x>=44 && q.x<52)c=obj(2*(lives/10),q-ivec2(44,0),1,1952,c);
        if(q.x>=53 && q.x<61)c=obj(2*(lives%10),q-ivec2(53,0),1,1952,c);
    }
    c.a*=a;
    return c;
}
void main(){
    // The HUD is measured in Switch pixels. Sample equally along both
    // axes even if the course camera or render scale changes.
    vec2 p=uv;
    if((info.z&0x80000000u)!=0u){result=arena(p);return;}
    vec4 ink=vec4(0.055,0.095,0.16,0.86);
    if(info.z==8u){
        if(p.y<84.0){
            // The life portrait, ribbon and digits are on the sub display.
            ivec2 q=ivec2((p-vec2(1016,0))/3.0)+ivec2(168,0);
            if(q.x<170)discard;
            result=readSub(q);
            return;
        }
        ivec2 q=ivec2((p-vec2(352,300))/2.25);
        const ivec2 centers[8]=ivec2[8](ivec2(23,136),ivec2(65,136),
            ivec2(108,117),ivec2(108,157),ivec2(149,136),ivec2(192,117),
            ivec2(192,157),ivec2(233,136));
        ivec2 d=abs(q-centers[int(info.w)-3]);
        int edge=max(d.x,d.y);
        result=edge==17?vec4(0,0,0,1):edge==16?vec4(1,0.83,0.05,1):vec4(readSub(q).rgb,1);
        return;
    }
    if(p.x>=460.0 && p.x<820.0){
        // Keep the game's animated marker, checkpoint and flag together.
        // Strip the flat panel colour without keying out grey sprite edges.
        vec2 d=p-vec2(640,43);
        float a=pill(d,vec2(180,39),16.0);
        if(a<=0.0)discard;
        ivec2 q=ivec2(floor(d/1.5+vec2(128,66)));
        vec4 c=readSub(q);
        vec3 panel=readSub(ivec2(128,93)).rgb;
        result=q.x>=13 && q.x<243 && any(notEqual(c.rgb,panel))?c:ink;
        // The navy track originally sat on a light panel.
        if(q.y>=80 && q.x>=24 && q.x<224 && result.b>0.38 && result.r<0.24 && result.g<0.28)
            result=vec4(0.61,0.78,1.0,1.0);
        result.a*=a;
        return;
    }
    if((info.z&4u)!=0u && p.x<240.0){result=lifeRow(p,ink);return;}
    if(p.y>590.0){
        bool party=(info.z&16u)!=0u;
        int count=party?int((info.w>>24)&7u):1;
        int i=party?int(floor((p.x-1272.0)/96.0))+count:0;
        if(i<0 || i>=count)discard;
        vec2 d=p-(party?vec2(1224-96*(count-1-i),661):vec2(1208,656));
        int power=int(art[513]>>(8*i))&255;
        result=reserveBox(d,i,party,power);
        if(power>0 && power<=5){
            const int tiles[5]=int[5](0,64,128,256,192);
            int size=power==4?32:64;
            ivec2 q=ivec2(floor(d/(party?1.125:1.5)+float(size)*0.5));
            if(min(q.x,q.y)>=0 && max(q.x,q.y)<size)
                result=obj(65+tiles[power-1],q,size/8,10784+32*(power-1),result);
        }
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
