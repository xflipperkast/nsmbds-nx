// Same five rows for pad selection and touch. The top four are the native
// TitleMenu entries. The fifth opens the editor on the Switch side.
HomeMenu home_menu;
void home_update(unsigned state){
    int step=state&255,row=(state>>8)&255;
    // Let the pipes rest in their neutral positions on initial entry.
    // The game's default A action still opens Mario Game.
    if(step<=2 && !row && (!home_menu.step || home_menu.row<0))row=-1;
    home_menu=(HomeMenu){step,row,(state>>16)&255,state>>24};
}
static Screen home_row(int i){
    int x=i==4?984:956;
    // Leave the logo and TM clear when the selected lip moves left.
    static const int offset[]={32,32,24,8,24};
    if(i==home_menu.row)x-=offset[i]+(i<3?4:2)*home_menu.press;
    return (Screen){x+home_menu.slide*40,81+77*i,324,65};
}
int home_hit(int x,int y){
    if(home_menu.step==2 && x>=0 && x<PANEL_W)for(int i=0;i<5;i++){
        Screen r=home_row(i);
        if(x>=r.x && y>=r.y && y<r.y+r.h)return i;
    }
    return -1;
}

// Reuse the original lettering where possible. These are the additional
// 13-pixel glyphs in the Level Editor label.
static void editor_letter(uint8_t *pixels,int pos,int width,const uint16_t *rows){
    for(int y=0;y<13;y++)for(int x=0;x<width;x++)
        if(rows[y]&(1<<(width-x-1)))pixels[(y+1)*144+pos+x]=2;
}
static void editor_caption(uint8_t *pixels){
    static const uint16_t e[]={0,0,0,0,0x3c,0x7e,0xe7,0xff,0xe0,0xe7,0x7e,0x3c,0x18};
    static const uint16_t l[]={7,7,7,7,7,7,7,7,7,7,7,7,7};
    static const uint16_t cap_l[]={0x1c0,0x1c0,0x1c0,0x1c0,0x1c0,0x1c0,0x3c0,0x3c0,0x3c0,0x7ff,0x7ff,0x7ff,0x7ff};
    static const uint16_t v[]={0,0,0,0,0x1c7,0x1c7,0x1c7,0xee,0xee,0xee,0x7c,0x7c,0x38};
    static const uint16_t cap_e[]={0x3ff,0x3ff,0x3ff,0x380,0x380,0x3fc,0x3fc,0x3fc,0x380,0x380,0x3ff,0x3ff,0x3ff};
    static const uint16_t d[]={7,7,7,7,0x7f,0xff,0x1c7,0x1c7,0x1c7,0x1c7,0x1c7,0xff,0x77};
    // i, t, o and r come from Options and Mario Game.
    static const int letters[][4]={{81,14,36,3},{86,140,25,7},{95,14,41,10},{107,14,26,8}};
    for(unsigned i=0;i<sizeof letters/sizeof *letters;i++){
        const int *g=letters[i];
        for(int y=0;y<15;y++)for(int x=0;x<g[3];x++)
            if(obj_dot(pipes,g[1],32,g[2]+x,y)==2)pixels[144*y+g[0]+x]=2;
    }
    editor_letter(pixels,1,11,cap_l);
    editor_letter(pixels,14,8,e);
    editor_letter(pixels,24,9,v);
    editor_letter(pixels,35,8,e);
    editor_letter(pixels,45,3,l);
    editor_letter(pixels,58,10,cap_e);
    editor_letter(pixels,70,9,d);
    for(int y=1;y<15;y++)for(int x=1;x<116;x++)if(pixels[144*y+x]==2)
        for(int j=-1;j<=1;j++)for(int i=-1;i<=1;i++){
            uint8_t *c=pixels+144*(y+j)+x+i;
            if(!*c)*c=1;
        }
}
static void home_pipe(int row){
    static const int text_tiles[]={14,78,128,140};
    bool active=row==home_menu.row;
    int bank=row==4?7:row==3?4:1;
    if(row<4)bank+=active?(home_menu.press?1:0):2;
    const uint32_t *pal=pipe_colors[bank];
    Screen r=home_row(row);
    // Repeat the straight part of the pipe, keeping its left lip and shadow.
    for(int y=0;y<71;y++)for(int x=r.x;x<PANEL_W;x++){
        int u=(x-r.x)*32/r.h,v=y*32/r.h;
        if(v>=31 && u>=3 && (u<14 || v<34))surface[(y+r.y)*PANEL_W+x]=color(0x000000ff);
        if(v<32){
            int c=obj_dot(pipes,0,32,u<16?u:16+(u&15),v);
            if(c)surface[(y+r.y)*PANEL_W+x]=pal[c];
        }
    }
    uint8_t caption[16*144]={0};
    if(row==4)editor_caption(caption);
    int width=row==4?116:row==1?144:row==0?128:96;
    for(int y=0;y<16;y++)for(int x=row==1?-24:0;x<width;x++){
        int c=x<0?(x<-8?obj_dot(pipes,30,32,x+24,y):0):
            row==4?caption[144*y+x]:obj_dot(pipes,text_tiles[row],32,x,y);
        if(!c)continue;
        uint32_t pixel=row==4 && active && c==2?color(0xffff00ff):pal[c];
        int left=r.x+(row==4?56:76),top=r.y+16+y*2;
        // The text and its one-dot drop shadow are separate OBJ draws.
        for(int pass=1;pass>=0;pass--){
            int start=left+(x+pass)*13/8;
            int end=left+(x+pass+1)*13/8;
            for(int v=0;v<2;v++)for(int u=start;u<end && u<PANEL_W;u++)
                surface[(top+2*pass+v)*PANEL_W+u]=pixel;
        }
    }
}
void home_draw(uint32_t *pixels){
    surface=pixels;
    memset(surface,0,PANEL_W*PANEL_H*sizeof *surface);
    int y=-home_menu.slide*6;
    if(y+65>0)box(936,0,344,y+65,0,0xfac600ff);
    for(int v=0;v<16;v++)for(int u=15;u<144;u++){
        unsigned c=obj_dot(pipes,192,32,u,v);
        int top=y+16+v*65/32;
        if(!c || top<0)continue;
        int left=(u-15)*65/32;
        box(977+left,top,(u-14)*65/32-left,2,0,c==13?0xffffffff:0x000000ff);
    }
    for(int i=0;i<5;i++)home_pipe(i);
}
