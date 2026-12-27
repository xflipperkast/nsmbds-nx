// Draw the same isolated layers used by the native course renderer.
static void landscape(int theme,int x,int y,int w,int h,int offset){
    if(!art || theme>=SCENES){box(x,y,w,h,0,themes[theme].sky);return;}
    const Scenery *scene=&art->scenes[theme];
    for(int v=0;v<h;v++){
        int sy=v*192/h;
        uint32_t *dst=surface+(y+v)*1280+x;
        for(int u=0;u<w;u++){
            int sx=(u*192/h+offset)&511;
            dst[u]=scene->sky[sy][sx<256?sx:511-sx]|0xff000000;
        }
    }
}
static void part(int x,int y,int id,int side,bool placed){
    if(id==MOVE_TOOL){
        int u=x+side/2,v=y+side/2;
        box(u-2,v-12,5,25,1,ink);box(u-12,v-2,25,5,1,ink);
        for(int i=0;i<7;i++)for(int s=-1;s<=1;s+=2){
            box(u-i,v+s*(15-i),2*i+1,2,0,ink);
            box(u+s*(15-i),v-i,2,2*i+1,0,ink);
        }
        box(u-3,v-3,7,7,2,0x33bbb2ff);return;
    }
    bool linked=id==UNDERPIPE;
    int content=block_content(id);
    if(linked)id=PIPE;
    else if(id==MULTI || id==STARBRICK)id=BRICK;
    else id=base_tool(id);
    if(id==VINE){
        int start=placed?GY:y;
        int end=placed && y+side>GY+HIGH*CELL?GY+HIGH*CELL:y+side;
        for(int v=start;v+10<=end;v+=10){
            box(x+side/2-3,v,6,10,1,0x106d38ff);
            box(x+side/2-2,v,2,10,0,0x98ed28ff);
            box(x+side/2+((v/10)%2?-12:2),v,10,6,3,0x37b82cff);
        }
        return;
    }
    if(id==CHECKPOINT){
        box(x+side/4,y,4,side,1,paper);
        box(x+side/4+3,y+3,side/2,side/2,2,0xf34033ff);
        label(x+side/2,y+side/2,side/3,paper,"M",true);return;
    }
    if(id==EMPTY){
        box(x+3,y+side/4,side-6,side/2,5,ink);
        box(x+6,y+side/4+3,side-12,side/2-6,4,0xff8583ff);
        box(x+side/2,y+side/4+3,side/2-6,side/2-6,2,paper);return;
    }
    if(id==GOAL){
        box(x+side*3/4,y+3,4,side-3,1,paper);
        box(x+3,y+7,side*3/4-3,side/2,2,ink);
        box(x+side*3/4-2,y,8,8,4,gold);
        label(x+side*2/5,y+side/2,side/3,paper,"*",true);return;
    }
    const Part *p=art?&art->parts[id]:NULL;
    if(!p || !p->w || !p->h || p->w>48 || p->h>48){
        if(id>=22)box(x+3,y+3,side-6,side-6,4,paint_color[id]);
        else fallback_icon(x+(side-26)/2,y+(side-26)/2,id);
        return;
    }
    int w=p->w,h=p->h,stride=48;
    const uint32_t *src=p->rgba;
    if(id==GROUND && course.theme<SCENES){
        src=&art->scenes[course.theme].ground[0][0];w=h=stride=16;
    }
    int span=w>h?w:h;
    int dw=side*w/span,dh=side*h/span;
    int left=x+(side-dw)/2,top=y+(side-dh)/2;
    if(placed){
        dw=w*CELL/16;dh=h*CELL/16;
        left=x+(CELL-dw)/2;top=y+CELL-dh;
        if(id==PIPE || id==THWOMP || id==STARCOIN || id>=FLOWER){left=x;top=y;}
        if(landscape_part(id) || id==LIFT_Y || id==LIFT_X){top=y+part_height(id)*CELL-dh;}
        if(id>=PICKUP && id<=PICK_MEGA){left=x+(CELL-dw)/2;top=y+CELL-dh;}
    }
    for(int j=0;j<dh;j++){
        int v=top+j;
        if(placed && (v<GY || v>=GY+HIGH*CELL))continue;
        const uint32_t *line=src+(j*h/dh)*stride;
        for(int i=0;i<dw;i++){
            int u=left+i;
            if(placed && (u<GX || u>=GX+VISIBLE*CELL))continue;
            uint32_t c=line[i*w/dw];
            if(c>>24)surface[v*1280+u]=c;
        }
    }
    if(linked && (!placed || (x>=GX && y>=GY && x<GX+VISIBLE*CELL && y<GY+HIGH*CELL))){
        box(x+7,y+6,25,24,7,ink);label(x+19,y+25,19,paper,"v",true);
    }
    if((id==POWER && !placed) || (content>0 && content<11 && id!=POWER)){
        box(x+side-19,y+side-19,21,21,10,ink);
        box(x+side-17,y+side-17,17,17,8,0xf84236ff);
        static const char *const letters[]={"","M","F","*","1","m","G","S","5","V","x"};
        label(x+side-9,y+side-3,14,paper,letters[content],true);
    }
}
static void canvas(void){
    char text[96];
    const uint32_t mint=0x75ceb2ff;
    box(0,0,1280,720,0,0x263855ff);
    box(0,0,1280,77,0,mint);
    button(10,6,175,65,paper);
    snprintf(text,sizeof text,"%s %02d%s",room_names[area],slot+1,dirty?" *":"");
    label(97,33,area==1?16:20,ink,text,true);
    label(97,55,15,ink,themes[course.theme].name,true);
    for(int i=0;i<11;i++){
        int id=tool/11*11+i,x=196+i*80;
        box(x,7,72,65,13,id==tool?ink:0x459786ff);
        box(x+2,9,68,59,11,id==tool?gold:paper);
        part(x+15,16,id,44,false);
    }
    button(1077,9,66,61,paper);
    snprintf(text,sizeof text,"%d/5",tool/11+1);label(1110,46,19,ink,text,true);
    button(1153,8,116,63,gold);label(1211,46,21,ink,"X  All",true);
    landscape(course.theme,GX,GY,VISIBLE*CELL,HIGH*CELL,scroll*6);
    // Tint only the grid lines so scenery stays readable through the grid.
    for(int y=0;y<HIGH*CELL;y++){
        uint32_t *line=surface+(GY+y)*1280+GX;
        for(int x=0;x<VISIBLE*CELL;x+=y%CELL?CELL:1){
            uint32_t c=line[x];
            line[x]=0xff000000|(((c&0xfefefe)>>1)+((c&0xfcfcfc)>>2)+0x100b08);
        }
    }
    for(int u=scroll;u<course.width && u<scroll+VISIBLE;u++)
        for(int y=top_row;y<ROWS;y++)if(course.grid[y][u]==VINE)
            part(GX+(u-scroll)*CELL,GY+(y-top_row)*CELL,VINE,CELL,true);
    for(int y=top_row>1?top_row-2:0;y<ROWS && y<=top_row+HIGH;y++){
        for(int u=scroll>2?scroll-2:0;u<course.width && u<=scroll+VISIBLE;u++){
            int id=course.grid[y][u];
            int x=GX+(u-scroll)*CELL,v=GY+(y-top_row)*CELL;
            bool inside=x>=GX && v>=GY && x<GX+CELL*VISIBLE && v<GY+CELL*HIGH;
            if(id && id!=VINE && (inside || (art && (part_height(id)>1 || part_width(id)>1))))
                part(x,v,id,CELL,true);
            if(area && u==course.gx && y==course.gy-2 && (inside || art))part(x,v,UNDERPIPE,CELL,true);
            if(u==course.sx && y==course.sy && x>=GX && x<GX+CELL*VISIBLE && v>=GY && v<GY+CELL*HIGH)
                part(x,v,START,CELL,true);
            if(!area && u==course.gx && x>=GX && x<GX+CELL*VISIBLE && v>=GY && v<GY+CELL*HIGH && y<=course.gy && y>=course.gy-9){
                if(y==course.gy-9)part(x,v,GOAL,CELL,true);
                else if(y==course.gy)box(x,v,CELL,CELL,4,0xae6032ff);
                else box(x+CELL*3/4,v,4,CELL,0,paper);
            }
        }
    }
    int px=GX+(cx-scroll)*CELL,py=GY+(cy-top_row)*CELL;
    if(drop || moving)part(px,py,moving?carried:tool,CELL,false);
    for(int j=0;j<2;j++){
        uint32_t c=j?gold:ink;
        int n=j?3:5;
        box(px,py,CELL,n,0,c);box(px,py+CELL-n,CELL,n,0,c);
        box(px,py,n,CELL,0,c);box(px+CELL-n,py,n,CELL,0,c);
    }
    static const char *const keys[]={"Y","ZL","ZR","B","-","+"};
    static const char *const actions[]={"Course","Undo","Redo","Erase","Save","Play"};
    for(int i=0;i<6;i++){
        int y=GY+i*82;
        button(1152,y,116,78,i==5?0x79e092ff:i==4?gold:paper);
        if(i==5){
            for(int j=0;j<15;j++)box(1200,y+10+j,2*j+2,31-2*j,0,ink);
        }else{
            box(1188,y+10,44,31,14,ink);
            label(1210,y+33,19,paper,keys[i],true);
        }
        label(1210,y+64,21,ink,actions[i],true);
    }
    button(1152,578,116,68,0xffaf92ff);
    label(1210,607,21,ink,"Exit",true);label(1210,630,14,ink,"L stick",true);
    snprintf(text,sizeof text,"L   %s   R",tools[tool]);label(135,681,19,paper,text,true);
    box(270,663,760,11,5,0x122239ff);
    box(270+scroll*760/course.width,660,VISIBLE*760/course.width,17,7,mint);
    box(270+course.sx*760/course.width,658,4,21,0,paper);
    box(270+course.gx*760/course.width,658,4,21,0,gold);
    snprintf(text,sizeof text,"%d / %d",cx+1,course.width);label(1150,680,20,paper,text,true);
    int k=block_content(course.grid[cy][cx]);
    int ax=cx,ay=cy,id=anchor(&ax,&ay);
    if(mode!=BUILD || notice)return;
    if(tool==MOVE_TOOL)label(640,706,18,gold,moving?"A or tap to drop     B to cancel":"A or tap a part to pick it up",true);
    else if(area && cx>=course.gx && cx<=course.gx+1 && cy>=course.gy-2 && cy<=course.gy)
        label(640,706,18,gold,"Click right stick or tap tool name to return to Main",true);
    else if(!area && (id==PIPE || id==UNDERPIPE || id==VINE)){
        const char *verb=id==PIPE?"Link pipe to Underground":id==VINE?"Edit Cloud  /  climb up to travel":"Edit Underground  /  press Down to travel";
        snprintf(text,sizeof text,"%s    -    Click right stick or tap tool name",verb);
        label(640,706,18,gold,text,true);
    }else if(k>=0){
        snprintf(text,sizeof text,"%s     Click right stick or tap tool name to change contents",contents[k]);
        label(640,706,18,gold,text,true);
    }else if(tool>=RAMP_A && tool<=GENTLE_B)label(640,706,18,gold,"Place on Ground with a raised Ground tile at the high end. Grassland and Hills only.",true);
    else if(tool==VINE || tool==UNDERPIPE)label(640,706,18,gold,tool==VINE?"Sky vine goes to Cloud. Leave the space above clear. Y > Room edits Cloud.":"Warp pipe goes to Underground. Press Down to enter. Y > Room edits Underground.",true);
    else label(640,706,18,paper,"A  Paint    B  Erase    Click right stick  Block contents    Y  Room settings    +  Play",true);
}
