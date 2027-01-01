// Pixel lettering for the prompts that don't exist on the DS sheets.
// Each glyph is nine scanlines, most significant visible bit first.
static const struct { uint8_t width,rows[9]; } menu_font[128]={
    [' ']={3,{0}},
    ['1']={5,{7,15,31,7,7,7,7,7,7}},
    ['2']={7,{126,127,7,15,30,60,120,127,127}},
    ['3']={7,{126,127,7,30,30,15,7,127,126}},
    ['4']={7,{14,28,56,115,99,127,127,3,3}},
    ['A']={8,{24,60,126,102,231,255,255,231,231}},
    ['B']={7,{126,127,99,103,126,103,99,127,126}},
    ['C']={7,{28,62,99,96,96,96,99,62,28}},
    ['E']={7,{127,127,112,126,126,112,112,127,127}},
    ['K']={8,{231,239,254,252,248,252,254,239,231}},
    ['L']={7,{112,112,112,112,112,112,112,127,127}},
    ['N']={8,{195,227,243,251,255,223,207,199,195}},
    ['O']={8,{60,126,255,231,195,231,255,126,60}},
    ['P']={8,{110,255,247,119,127,126,112,112,112}},
    ['Q']={8,{60,126,255,231,199,239,254,127,59}},
    ['R']={8,{252,254,231,231,254,252,254,239,231}},
    ['S']={7,{62,127,112,124,62,15,7,127,62}},
    ['T']={7,{127,127,28,28,28,28,28,28,28}},
    ['X']={8,{102,231,231,126,60,126,231,231,102}},
    ['Y']={8,{231,231,231,126,60,60,60,60,60}},
    ['a']={6,{0,0,0,62,7,31,51,51,31}},
    ['c']={6,{0,0,0,30,51,48,48,51,30}},
    ['e']={6,{0,0,0,30,51,63,48,51,30}},
    ['f']={5,{7,12,12,31,31,12,12,12,12}},
    ['h']={6,{48,48,48,62,55,51,51,51,51}},
    ['i']={2,{3,3,0,3,3,3,3,3,3}},
    ['k']={6,{48,48,48,51,54,60,62,55,51}},
    ['l']={2,{3,3,3,3,3,3,3,3,3}},
    ['n']={6,{0,0,0,62,55,51,51,51,51}},
    ['o']={6,{0,0,0,30,51,51,51,51,30}},
    ['r']={5,{0,0,0,27,31,28,24,24,24}},
    ['s']={5,{0,0,0,15,24,30,7,3,30}},
    ['t']={5,{0,12,12,31,31,12,12,12,7}},
    ['u']={6,{0,0,0,51,51,51,51,55,31}},
};
enum { LETTER_WHITE,LETTER_YELLOW,LETTER_ORANGE,LETTER_GOLD };
static void menu_word(const char *text,int x,int y,int w,int h,int style){
    uint32_t pixels[12][192]={0};
    int pos=1;
    for(;*text;text++){
        const typeof(*menu_font) *g=menu_font+(unsigned char)*text;
        if(pos+g->width+1>=192)break;
        for(int j=0;j<9;j++)for(int i=0;i<g->width;i++){
            if(!(g->rows[j]&(1<<(g->width-i-1))))continue;
            uint32_t fill=0xffffffff;
            if(style==LETTER_YELLOW)fill=0xfff500ff;
            if(style>=LETTER_ORANGE){
                static const uint32_t shades[]={0xffffebff,0xfff569ff,0xffdd00ff,
                    0xffcc00ff,0xffb400ff,0xffa400ff,0xff9500ff,0xff9100ff,0xff8600ff};
                fill=shades[j];
                if(style==LETTER_ORANGE){
                    if(!j && i>2)fill=shades[2];
                    if(i>=g->width-2 && j>3)fill=0xff6200ff;
                }
            }
            int u=pos+i,v=j+1;
            uint32_t edge=style==LETTER_ORANGE?0x790000ff:0x000000ff;
            for(int dy=-1;dy<=1;dy++)for(int dx=-1;dx<=1;dx++){
                if(dx && dy<0 && style!=LETTER_WHITE)continue;
                if(!pixels[v+dy][u+dx])pixels[v+dy][u+dx]=color(edge);
            }
            if(!pixels[v+2][u])pixels[v+2][u]=color(edge);
            if(!pixels[v+2][u+1])pixels[v+2][u+1]=color(edge);
            pixels[v][u]=color(fill);
        }
        pos+=g->width+1;
    }
    stamp(&pixels[0][0],192,pos,12,x,y,w,h);
}

// The player tags use the same shaded P and four individually shaped numerals.
// Keep their color tied to the seat when two players exchange characters.
static void badge_pixels(int seat,uint32_t img[18][29]){
    static const uint16_t shapes[][15]={
        {0x3dc,0x7fe,0xfff,0xfff,0xf87,0x787,0x787,0x7ff,0x7fe,0x7fc,0x7f8,0x7c0,0x7c0,0x7c0,0x7c0},
        {0x07c,0x0fc,0x1fc,0x3fc,0x7fc,0x0fc,0x0fc,0x0fc,0x0fc,0x0fc,0x0fc,0x0fc,0x0fc,0x0fc,0x0fc},
        {0xffc,0xffe,0xfff,0xfff,0x00f,0x01e,0x03c,0x078,0x0f0,0x1e0,0x3c0,0x7ff,0xfff,0xfff,0x7ff},
        {0xffc,0xffe,0xfff,0xfff,0x01e,0x03c,0x078,0x0fc,0x07e,0x03f,0x01f,0xfff,0xfff,0xffe,0xffc},
        {0x030,0x078,0x0f0,0x0f0,0x1e0,0x1e0,0x3cc,0x3cc,0x78c,0xfff,0xfff,0xfff,0xfff,0x00c,0x00c}
    };
    static const uint32_t ramp[][6]={
        {0xffc4c4ff,0xff8888ff,0xff4a44ff,0xf42110ff,0xe61300ff,0xbd1000ff},
        {0xcaffacff,0x86ff48ff,0x32dc00ff,0x14b900ff,0x009200ff,0x006100ff},
        {0xfffcbaff,0xfff659ff,0xfce400ff,0xecc000ff,0xbf9200ff,0x925000ff},
        {0xacfaffff,0x14ecffff,0x00bfffff,0x008fffff,0x0050ffff,0x0038bcff}
    };
    for(int k=0;k<2;k++)for(int j=0;j<15;j++)for(int i=0;i<12;i++){
        if(!(shapes[k?seat+1:0][j]&(0x800>>i)))continue;
        int u=i+1+k*14,v=j+1;
        for(int b=-1;b<=1;b++)for(int a=-1;a<=1;a++)
            if(!img[v+b][u+a])img[v+b][u+a]=color(0x000000ff);
        img[v+2][u+1]=color(0x000000ff);
        img[v+2][u]=color(0x000000ff);
        int shade=(j-1)*6/14;
        if(i>9 && shade<5)shade++;
        img[v][u]=color(!j || (!i && j<5)?0xffffffff:ramp[seat][shade]);
    }
}
static void seat_badge(int seat,int x,int y){
    uint32_t img[18][29]={0};
    badge_pixels(seat,img);
    stamp(&img[0][0],29,29,18,x-22,y-16,49,32);
}
