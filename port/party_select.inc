// Character choices are a permutation. Only swap unconfirmed seats.
PartySelect party_select;
// Rendered by the native host from the local game and model patch.
static uint32_t portraits[4][192][256];
static bool portraits_loaded;
void party_open(int mode,int count,const uint16_t *faces){
    if(!portraits_loaded){
        FILE *f=fopen("Party.nxa","rb");
        if(f){
            portraits_loaded=fread(portraits,sizeof portraits,1,f)==1 && fgetc(f)==EOF && !ferror(f);
            fclose(f);
        }
    }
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

static const uint32_t outline=0x172343ff,cream=0xfffff1ff;
static void party_text(int x,int y,int size,uint32_t fill,const char *s){
    label(x+2,y+4,size,outline,s,true);
    label(x-2,y,size,outline,s,true);label(x+2,y,size,outline,s,true);
    label(x,y-2,size,outline,s,true);label(x,y+2,size,outline,s,true);
    label(x,y,size,fill,s,true);
}
static void party_cloud(int x,int y){
    box(x,y,156,22,10,0x88cffaff);
    box(x+10,y-12,132,27,13,cream);
    box(x+39,y-32,68,46,22,cream);
    box(x,y,156,13,6,cream);
}
static void party_arrow(int x,int y,int dir){
    for(int i=0;i<20;i++){
        box(x+dir*i,y-i,1,2*i+1,0,outline);
        if(i>=6 && i<16)box(x+dir*i,y-i+6,1,2*i-11,0,0xffdb26ff);
    }
}
static void draw_multiplayer(void){
    static const char *names[]={"Mario","Luigi","Waluigi","Wario"};
    static const uint32_t colors[]={0xe83429ff,0x12a759ff,0x8142caff,0xffb615ff};
    PartySelect *s=&party_select;
    bool versus=s->mode==PARTY_VERSUS;
    unsigned all=(1u<<s->count)-1;
    char line[48];
    // Sky, clouds and a two-tone checkerboard behind the player cards.
    for(int y=0;y<590;y+=10){
        int t=y/10;
        box(0,y,1280,10,0,((31u+t*2)<<24)|((143+t)<<16)|0xfaff);
    }
    party_cloud(20,178);party_cloud(226,144);party_cloud(884,165);party_cloud(1090,188);
    for(int i=0;i<9;i++){
        int x=i*144,y=430+(i%3)*36;
        box(x,y,126,170,62,0x35b9aeff);box(x+12,y+10,64,100,32,0x69d7beff);
    }
    box(0,193,1280,366,0,0x223763ff);
    for(int y=0;y<11;y++)for(int x=0;x<40;x++)
        if((x+y)&1)box(x*32,193+y*32,32,32,0,0x283f70ff);
    box(0,189,1280,5,0,outline);box(0,555,1280,5,0,outline);
    box(0,0,1280,92,0,0x92eaffff);
    box(0,86,1280,7,0,outline);box(0,82,1280,5,0,0xffde33ff);
    if(s->mode==PARTY_PAIRING){
        party_text(640,59,40,cream,"Controller setup");
        party_text(640,156,30,cream,s->count==2?"Mario vs. Luigi":"Adventure");
        label(640,253,29,cream,"HOME   /   Controllers   /   Change Grip/Order",true);
        label(640,308,22,cream,"Pair with L + R or use SL + SR on a sideways Joy-Con.",true);
        for(int i=0;i<s->count;i++){
            int x=640+94*(2*i-s->count+1);
            box(x-76,354,152,95,16,outline);
            box(x-70,360,140,83,12,(unsigned)i<s->connected?0x159759ff:0x445682ff);
            snprintf(line,sizeof line,"P%d",i+1);
            party_text(x,413,37,cream,line);
        }
        snprintf(line,sizeof line,"%u connected     /     %s",s->connected,s->count==2?"2 players":"2 to 4 players");
        label(640,515,26,cream,line,true);
        box(0,582,1280,138,0,outline);
        label(640,655,27,cream,s->connected>=2?"A   Continue          B   Back":"Connect at least two controllers          B   Back",true);
        return;
    }
    snprintf(line,sizeof line,"%d Players",s->count);
    party_text(150,59,46,0xffdb21ff,line);
    party_text(640,57,38,cream,versus?"Mario vs. Luigi":"Adventure");
    box(983,15,270,53,18,outline);
    label(1118,51,23,cream,"X   Controllers",true);
    party_text(640,158,33,cream,"Choose your character");
    int step=s->count==4?302:330;
    for(int i=0;i<s->count;i++){
        int x=640+step*(2*i-s->count+1)/2;
        int who=s->who[i];
        bool ready=s->ready&(1u<<i),online=s->connected&(1u<<i);
        uint32_t tint=online?colors[who]:0x6a7992ff;
        box(x-126,221,252,259,21,outline);
        box(x-121,226,242,244,17,ready?0xffdc27ff:0x88b4ffff);
        box(x-114,233,228,230,12,cream);
        for(int k=0;k<19;k++)box(x-110,241+k*9,220,9,0,
            ((106u+7*k)<<24)|((216+k*2)<<16)|0xffff);
        box(x-53,205,106,43,13,outline);
        box(x-49,209,98,35,10,tint);
        snprintf(line,sizeof line,"P%d",i+1);
        party_text(x,236,25,cream,line);
        if(portraits_loaded){
            for(int v=0;v<156;v++)for(int u=0;u<208;u++){
                uint32_t pixel=portraits[who][v*192/156][u*256/208];
                if(pixel>>24)surface[(248+v)*1280+x-104+u]=pixel|0xff000000;
            }
        }else if(s->faces){
            const uint16_t *face_data=s->faces+who*576;
            for(int v=0;v<24;v++)for(int u=0;u<24;u++){
                unsigned c=face_data[v*24+u];
                if(c&32768)box(x-72+6*u,252+6*v,6,6,0,
                    ((c&31)*255u/31<<24)|(((c>>5)&31)*255u/31<<16)|(((c>>10)&31)*255u/31<<8)|255);
            }
        }
        if(online && !ready && ((versus?2:4)-__builtin_popcount(s->ready)>1)){
            party_arrow(x-136,329,1);party_arrow(x+136,329,-1);
        }
        box(x-110,406,220,51,8,tint);
        party_text(x,442,30,cream,names[who]);
        box(x-50,462,100,24,7,outline);
        for(int j=0;j<4;j++)box(x-44+23*j,467,19,14,2,
            online && j==i?0x37efffff:0x415072ff);
        box(x-110,495,220,49,12,outline);
        box(x-106,499,212,39,9,!online?0x545e77ff:ready?0x159759ff:0x4768d8ff);
        label(x,527,22,cream,!online?"Reconnect":ready?"Ready!":"A    OK",true);
    }
    box(0,582,1280,138,0,0x101e3aff);
    box(0,582,1280,8,0,0xc0fb52ff);
    box(0,590,1280,9,0,0x5dc338ff);
    for(int i=0;i<40;i++)box(32*i+4,594,24,13,6,0x5dc338ff);
    const char *hint=s->connected!=all?"Reconnect missing controllers with X":
        s->ready==all?(versus?"P1   A   Choose rules":"P1   A   Choose file"):
        "Left / Right   Change     A   Confirm";
    party_text(640,653,30,s->ready==all?0xffdb21ff:cream,hint);
    label(640,696,21,0xcbe7ffff,"B   Undo ready     /     P1   B   Back",true);
}
