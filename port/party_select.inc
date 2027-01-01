// Character choices are a permutation. Only swap unconfirmed seats.
PartySelect party_select;
void party_open(int mode,int count,const uint16_t *faces){
    party_select=(PartySelect){.mode=mode,.count=count,.who={0,1,2,3},.faces=faces};
}
int party_step(const unsigned down[4],unsigned connected){
    PartySelect *s=&party_select;
    unsigned all=(1u<<s->count)-1;
    s->connected=connected&all;
    s->ready&=s->connected;
    if((s->connected&1) && (down[0]&2) && !(s->ready&1))return -1;
    if(s->ready==all && (down[0]&(1|8)) && !(down[0]&2)){
        int cancel=0;
        for(int i=1;i<s->count;i++)cancel|=down[i]&2;
        if(!cancel)return 1;
    }
    int options=s->mode==PARTY_ADVENTURE?4:2;
    for(int i=0;i<s->count;i++){
        unsigned bit=1u<<i;
        if(!(s->connected&bit))continue;
        if(down[i]&2){s->ready&=~bit;continue;}
        if(s->ready&bit)continue;
        if(down[i]&1){s->ready|=bit;continue;}
        int dir=!!(down[i]&16)-!!(down[i]&32);
        if(!dir)continue;
        for(int k=1;k<options;k++){
            int next=(s->who[i]+k*dir+options)%options;
            int j=0;
            while(j<options && s->who[j]!=next)j++;
            if(j==options || (s->ready&(1u<<j)))continue;
            s->who[j]=s->who[i];s->who[i]=next;
            break;
        }
    }
    return 0;
}

#include "menu_type.inc"

static int party_center(int i){
    int step=party_select.count==4?312:332;
    return 640+step*(2*i-party_select.count+1)/2;
}
static bool can_change(int seat){
    PartySelect *s=&party_select;
    return ((s->connected&~s->ready)&(1u<<seat)) &&
        (s->mode==PARTY_ADVENTURE?4:2)-__builtin_popcount(s->ready)>1;
}
void party_touch(int x,int y,unsigned down[4]){
    PartySelect *s=&party_select;
    if(x>=925 && y<64){down[0]|=1024;return;}
    if(y>=634 && y<699){
        if(x>=990 && x<1160)down[0]|=2;
        if(x>=450 && x<830 && s->ready==(1u<<s->count)-1)down[0]|=1;
        return;
    }
    for(int i=0;i<s->count;i++){
        int dx=x-party_center(i);
        bool ready=s->ready&(1u<<i);
        if(dx>=-84 && dx<80 && y>=(ready?485:488) && y<=(ready?546:549)){
            if(!(s->connected&(1u<<i)))down[0]|=1024;
            else down[i]|=ready?2:1;
        }else if(can_change(i) && y>=296 && y<=360){
            if(dx>=-152 && dx<-104)down[i]|=32;
            if(dx>=104 && dx<152)down[i]|=16;
        }
    }
}
static void party_panel(int x,int y,int w,int h,int edge){
    uint32_t shine=0x6ac4f4ff,shadow=0x003665ff;
    box(x+edge*2,y+edge*2,w,h,0,0x000000ff);
    box(x+edge,y+edge,w,h,0,shadow);
    box(x,y,w,h,0,shine);
    box(x+edge,y+edge,w-edge,h-edge,0,0x4777efff);
    for(int i=0;i<4;i++){
        int u=x+(i&1?w-4*edge:3*edge),v=y+(i&2?h-4*edge:3*edge);
        box(u,v,edge*2,edge*2,0,shadow);
        box(u-edge,v-edge,edge*2,edge*2,0,shine);
    }
}
static void party_rail(int y){
    box(0,y,PANEL_W,36,0,0xff9200ff);
    box(2,y+2,PANEL_W-2,34,0,0x9e6300ff);
    box(2,y+2,PANEL_W-4,32,0,0xfac100ff);
    for(int i=0;i<4;i++){
        int u=i&1?1274:5,v=y+(i&2?30:5);
        box(u,v,3,3,0,0x895100ff);
        box(u-1,v-1,2,2,0,0xff9000ff);
    }
}
static void party_frame(int center,bool ready,bool online){
    uint32_t pixels[64][64]={0};
    static const int cut[]={4,2,1,1};
    for(int y=0;y<64;y++)for(int x=0;x<64;x++){
        int a=x<32?x:63-x,b=y<32?y:63-y;
        if(b<4 && a<cut[b])continue;
        bool outer_light=(x<2 || y<2) && x+y<62;
        bool outer_dark=(x>=62 || y>=62) && x+y>=62;
        uint32_t fill;
        if(ready){
            if(a>=8 && b>=8)continue;
            bool yellow=(a>=20 || b>=20);
            if(x<4 || y<4)fill=yellow?0xf0f0dfff:0xefb680ff;
            else if(x>=60 || y>=60)fill=yellow?0xef8d14ff:0x940707ff;
            else fill=yellow?0xfff500ff:0xf00000ff;
        }else{
            if(a>=8 && b>=8)continue;
            bool inner=x>=7 && x<57 && y>=7 && y<57;
            bool light=inner?(x==56 || y==56):outer_light;
            bool dark=inner?!light:outer_dark;
            fill=light?0x45849aff:dark?0x00314dff:0x30539fff;
            if(!online)fill=light?0x818994ff:dark?0x203044ff:0x48566bff;
        }
        pixels[y][x]=color(fill);
    }
    stamp(&pixels[0][0],64,64,64,center-124,224,248,248);
}
static void menu_arrow(int left,int top,int dir){
    uint32_t pixels[24][16]={0};
    for(int y=0;y<24;y++)for(int x=0;x<16;x++){
        int d=y<12?y:23-y;
        if(x<10-d || (x>=15 && d<2) || (d==0 && x<11))continue;
        uint32_t fill=0x000000ff;
        if(x>=12-d && x<15 && d>0)
            fill=x==14 || y==1?0xffffeaff:y>11 && x<14-d?0xf28d00ff:0xfff500ff;
        pixels[y][dir<0?x:15-x]=color(fill);
    }
    stamp(&pixels[0][0],16,16,24,left,top,28,44);
}
static void party_arrow(int center,int dir){
    menu_arrow(center+(dir<0?-142:116),306,dir);
}
static void party_portrait(int center,int who,bool online){
    if(!party_select.faces)return;
    const uint16_t *face=party_select.faces+who*24*24;
    uint32_t pixels[24][24];
    for(int j=0;j<24*24;j++){
        unsigned c=face[j];
        uint32_t rgb=((c&31)<<3)|(((c>>5)&31)<<11)|(((c>>10)&31)<<19);
        pixels[j/24][j%24]=c&32768?(online?rgb:rgb>>1)|0xff000000:0;
    }
    int side=who==1?160:148;
    int x=center-side/2+(who==1?3:-4);
    stamp(&pixels[0][0],24,24,24,x,337-side/2,side,side);
}
static void party_back(void){
    party_panel(998,642,150,44,2);
    box(1012,650,33,33,0,0x000000ff);
    box(1010,647,33,33,0,0xffdc5aff);
    box(1012,649,30,30,0,0xf88c16ff);
    static const uint16_t arrow[]={0xffc,0x7f8,0x3fc,0x1fe,0x0cf,0x047,0x007,0x307,0x78f,0x7fe,0x3fc,0x1f8};
    for(int pass=0;pass<2;pass++)for(int v=0;v<12;v++)for(int u=0;u<12;u++)
        if(arrow[v]&(0x800>>u))box(1015+u*2-pass,654+v*2-pass,pass?2:3,pass?2:3,0,pass?0xdc0000ff:0x7e0000ff);
    menu_word("Back",1047,648,94,34,LETTER_WHITE);
}
static void pairing_panel(void){
    PartySelect *s=&party_select;
    char line[64];
    label(640,62,43,white,"Controller setup",true);
    label(640,204,36,white,s->count==2?"Mario vs. Luigi":"Adventure",true);
    label(640,274,29,white,"HOME   /   Controllers   /   Change Grip/Order",true);
    label(640,322,24,white,"Pair with L + R or use SL + SR on a sideways Joy-Con.",true);
    for(int i=0;i<s->count;i++){
        int x=640+94*(2*i-s->count+1);
        party_panel(x-74,374,144,74,3);
        seat_badge(i,x,410);
        label(x,485,21,white,(unsigned)i<s->connected?"Connected":"Waiting",true);
    }
    snprintf(line,sizeof line,"%u connected     /     %s",s->connected,s->count==2?"2 players":"2 to 4 players");
    label(640,540,26,white,line,true);
    label(640,678,27,0x172343ff,s->connected>=2?"A   Continue          B   Back":"Connect at least two controllers          B   Back",true);
}
static void draw_multiplayer(void){
    PartySelect *s=&party_select;
    party_background();
    party_rail(97);party_rail(573);
    if(s->mode==PARTY_PAIRING){pairing_panel();return;}
    char count[]={(char)('0'+s->count),0};
    menu_word(count,19,18,39,45,LETTER_GOLD);
    menu_word("PLAYERS",73,21,216,42,LETTER_ORANGE);
    static const int ends[][2]={{64,162},{35,238},{8,294},{5,336},{1,355},{0,343},
                                {0,325},{4,291},{8,201},{15,169},{44,155}};
    for(int i=0;i<11;i++)
        box(925+ends[i][0],12+i*4,ends[i][1]-ends[i][0],4,0,0x00b1a9ff);
    menu_word("X",950,14,39,39,LETTER_GOLD);
    menu_word("CONTROLLERS",1001,20,203,27,LETTER_ORANGE);
    menu_word("Choose a character",454,145,371,33,LETTER_WHITE);
    for(int i=0;i<s->count;i++){
        int x=party_center(i);
        bool ready=s->ready&(1u<<i),online=s->connected&(1u<<i);
        party_frame(x,ready,online);
        party_portrait(x,s->who[i],online);
        party_panel(x-67,203,136,40,2);
        seat_badge(i,x+2,224);
        if(can_change(i)){party_arrow(x,-1);party_arrow(x,1);}
        int y=ready?485:488;
        party_panel(x-79,y,150,55,3);
        if(!online)menu_word("Reconnect",x-73,y+11,140,33,LETTER_WHITE);
        else if(ready)menu_word("Quit",x-49,y+9,98,38,LETTER_YELLOW);
        else menu_word("OK",x-37,y+9,69,38,LETTER_YELLOW);
    }
    if(s->ready==(1u<<s->count)-1)
        menu_word(s->mode==PARTY_VERSUS?"P1 A  Choose rules":"P1 A  Choose file",464,648,352,34,LETTER_WHITE);
    party_back();
}
