// Shared with the settings renderer. All coordinates use the Switch's 720p panel.
#include "editor_art.h"
#include <stdlib.h>
static Art *art;
static int top_row;
static void load_art(void){
    if(art)return;
    FILE *f=fopen(ART_FILE,"rb");
    if(!f)return;
    art=malloc(sizeof *art);
    if(art && (fread(art,sizeof *art,1,f)!=1 || art->version!=ART_VERSION)){
        free(art);art=NULL;
    }
    fclose(f);
}
enum { LIBRARY, BUILD, PALETTE, OPTIONS, DISCARD, RESET, COPY, CONTENT, EXIT_EDITOR };
enum { GX=16,GY=86,CELL=40,VISIBLE=28,HIGH=14,STEPS=40 };
bool editor_title,editor_active,editor_playing;
static Level draft,history[STEPS],cards[9];
static int area;
#define course (draft.rooms[area])
static const char *const room_names[]={"Main","Underground","Cloud"};
static int mode,slot,tool,cx,cy,scroll,choice,row,current,total,status[9],copy_from;
static bool dirty,stroke,dragging,from_bar,drop,moving;
static int source_x,source_y,carried;
static int anchor(int *x,int *y){
    for(int v=*y>2?*y-2:0;v<=*y;v++)for(int u=*x>2?*x-2:0;u<=*x;u++){
        int id=course.grid[v][u];
        if(id && u+part_width(id)>*x && v+part_height(id)>*y){*x=u;*y=v;return id;}
    }
    return EMPTY;
}
static const char *notice;
static const uint32_t ink=0x392239ff,paper=0xfff8dfff,gold=0xffc326ff;
static const char *const powers[]={"Small","Super","Fire","Mega","Mini","Shell"};
static void page_read(void){
    for(int i=0;i<9;i++)status[i]=level_read(slot/9*9+i,cards+i);
}
void editor_open(bool resume){
    editor_title=false;editor_active=true;
    notice=NULL;stroke=dragging=from_bar=drop=moving=false;
    mode=resume?BUILD:LIBRARY;
    load_art();
    if(!resume)page_read();
}
static void remember(void){
    if(current==STEPS-1){
        memmove(history,history+1,sizeof(Level)*(STEPS-1));
        current--;
    }
    history[++current]=draft;
    total=current;
    dirty=true;
}
static void focus(void){
    if(cx<0)cx=0;
    if(cx>=course.width)cx=course.width-1;
    if(cy<0)cy=0;
    if(cy>=ROWS)cy=ROWS-1;
    if(cy<top_row+1)top_row=cy-1;
    if(cy>=top_row+HIGH-1)top_row=cy-HIGH+2;
    if(top_row<0)top_row=0;
    if(top_row>ROWS-HIGH)top_row=ROWS-HIGH;
    if(cx<scroll+2)scroll=cx-2;
    if(cx>=scroll+VISIBLE-2)scroll=cx-VISIBLE+3;
    if(scroll>course.width-VISIBLE)scroll=course.width-VISIBLE;
    if(scroll<0)scroll=0;
}
static void open_slot(void){
    area=0;
    if(status[slot%9])draft=cards[slot%9];else level_new(&draft);
    current=total=0;history[0]=draft;dirty=!status[slot%9];
    moving=false;tool=GROUND;cx=course.sx;cy=course.sy-2;scroll=0;top_row=ROWS-HIGH;focus();mode=BUILD;
}
static bool store_level(void){
    if(!level_write(slot,&draft)){notice="Save failed. Check SD card space.";return false;}
    notice="Course saved";dirty=false;return true;
}
int editor_area(int i,void *data,void *terrain){
    notice=level_area(&draft,i,(const uint8_t*)0x98000000u,data,terrain);
    return !notice;
}
static int play_level(void *data,void *terrain){
    for(int i=2;i>=0;i--){
        if(!editor_area(i,data,terrain)){
            area=i;focus();return 0;
        }
    }
    editor_playing=true;
    return draft.rooms[0].power+1;
}
static void paint(int id){
    if(area && (id==UNDERPIPE || id==VINE || id==CHECKPOINT)){
        notice="Place links and checkpoints in Main. Move the return pipe with Goal.";return;
    }
    if(id==START){course.sx=cx;course.sy=cy;}
    else if(id==GOAL){course.gx=cx;course.gy=cy;}
    else{
        int w=part_width(id),h=part_height(id);
        int x=cx,y=cy;
        if(x+w>course.width)x=course.width-w;
        if(h>1 || id==CHECKPOINT || id==LIFT_Y || id==LIFT_X || (id>=RAMP_A && id<=GENTLE_B)){
            if(y+h>ROWS)y=ROWS-h;
            while(y>0){
                bool solid=false;
                for(int v=0;v<h;v++)for(int u=0;u<w;u++){
                    int cell=course.grid[y+v][x+u];
                    if(cell==GROUND || cell==STONE || cell==FILL || cell==EDGE)solid=true;
                }
                if(!solid)break;
                y--;
            }
        }
        if(id!=EMPTY){
            for(int v=y;v<y+h;v++)for(int u=x;u<x+w;u++){
                if(area && u>=course.gx && u<=course.gx+1 && v>=course.gy-3 && v<=course.gy){
                    notice="Move the return pipe with Goal first";return;
                }
                if((id==PIPE || id==UNDERPIPE) &&
                   ((u==course.sx && v>=course.sy-1 && v<=course.sy) ||
                    (!area && u>=course.gx-1 && u<=course.gx+13 && v>=course.gy-9 && v<=course.gy))){
                    notice="Keep the pipe away from Start and the goal runway";return;
                }
            }
        }
        // All cells occupied by a part point back to its single anchor.
        for(int v=y>2?y-2:0;v<y+h;v++)for(int u=x>2?x-2:0;u<x+w;u++){
            int old=course.grid[v][u];
            if(!old || u+part_width(old)<=x || v+part_height(old)<=y)continue;
            if(id==EMPTY){x=u;y=v;goto erase;}
            if(u==x && v==y && (old==id || (old==PIPE && id==UNDERPIPE) ||
               (old==UNDERPIPE && id==PIPE)))continue;
            if(w>1 || h>1 || part_width(old)>1 || part_height(old)>1){
                notice="Part overlaps another object. B erases the entire part.";return;
            }
        }
erase:
        if(course.grid[y][x]==id)return;
        if(id==UNDERPIPE || id==VINE || id==CHECKPOINT || id==STARCOIN){
            int count=0;
            for(int i=0;i<3;i++)for(int j=0;j<ROWS;j++)for(int k=0;k<draft.rooms[i].width;k++)
                count+=draft.rooms[i].grid[j][k]==id;
            if(count>=(id==STARCOIN?3:id==CHECKPOINT?2:1)){
                notice=id==STARCOIN?"Three Star Coins per course":id==CHECKPOINT?
                    "Two checkpoints per course":"One entrance per bonus room";return;
            }
        }
        if(landscape_part(id) && course.theme!=0 && course.theme!=4){
            notice="Choose Grassland or Hills for this part";return;
        }
        course.grid[y][x]=id;
        if(id==UNDERPIPE || id==VINE || id==PIPE)notice=NULL;
    }
    if(!stroke)remember();else history[current]=draft;
    stroke=true;
}
static void switch_room(int to){
    area=to;cx=course.sx;cy=course.sy-2;scroll=0;top_row=6;focus();
    stroke=moving=false;
}
static void move_part(void){
    if(!moving){
        source_x=cx;source_y=cy;
        carried=anchor(&source_x,&source_y);
        if(!carried){notice="Select a placed part. Use Start or Goal to move markers.";return;}
        moving=true;return;
    }
    if(cx==source_x && cy==source_y){moving=false;return;}
    course.grid[source_y][source_x]=EMPTY;
    stroke=false;
    int x=cx,y=cy;
    if(anchor(&x,&y) || cx+part_width(carried)>course.width || cy+part_height(carried)>ROWS)
        notice="Choose an empty space for this part";
    else paint(carried);
    if(!stroke)course.grid[source_y][source_x]=carried;
    else moving=false;
    stroke=false;
}
static void change_option(int dir){
    switch(row){
    case 0:course.theme=(course.theme+theme_count+dir)%theme_count;break;
    case 1:{
        int n=course.width+dir*16;
        if(n<48 || n>COLS)return;
        if(n>course.width)memset(&course.grid[19][course.width],GROUND,n-course.width);
        course.width=n;course.gx=n-16;
        if(course.sx>=n-16)course.sx=2;
        focus();break;
    }
    case 2:draft.rooms[0].timer=(draft.rooms[0].timer+dir+8)%9+1;break;
    case 3:draft.rooms[0].power=(draft.rooms[0].power+dir+6)%6;break;
    case 4:switch_room((area+dir+3)%3);return;
    default:return;
    }
    remember();
}
// DS button bits, with ZL and ZR above the standard mask.
int editor_step(unsigned down,unsigned held,int tx,int ty,bool tap,void *data,void *terrain){
    int dx=!!(down&16)-!!(down&32),dy=!!(down&128)-!!(down&64);
    int shoulder=!!(down&256)-!!(down&512);
    if(down || tap)notice=NULL;
    if(tx<0){
        if(from_bar && drop){if(tool==MOVE_TOOL)move_part();else paint(tool);}
        dragging=from_bar=drop=false;
    }
    if(mode==LIBRARY || mode==COPY){
        int prev=slot;
        if(tap && tx>=540 && tx<760 && ty<70)down|=2;
        if(tap && tx>=64 && tx<1216 && ty>=106 && ty<616){
            slot=slot/9*9+((ty-106)/170)*3+(tx-64)/384;
            down|=1;
        }else slot=(slot+SLOTS+dx+3*dy+9*shoulder)%SLOTS;
        if(slot/9!=prev/9)page_read();
        if(mode==COPY){
            if(down&2){slot=copy_from;mode=BUILD;}
            else if(down&1){
                if(status[slot%9])notice="Choose an empty slot";
                else if(store_level())mode=BUILD;
            }
            return 0;
        }
        if(down&2)return -1;
        if(down&(1|8)){
            if(status[slot%9]<0){notice="This file could not be read";return 0;}
            bool launch=(down&8) && status[slot%9];
            open_slot();
            if(launch)return play_level(data,terrain);
        }
        return 0;
    }
    if(mode==EXIT_EDITOR){
        choice=(choice+3+dy)%3;
        if(tap && tx>=370 && tx<910 && ty>=270 && ty<480){choice=(ty-270)/70;down|=1;}
        if(down&2)mode=BUILD;
        else if(down&1){
            if(choice==1 || (!choice && store_level()))return -1;
            if(choice==2)mode=BUILD;
        }
        return 0;
    }
    if(mode==DISCARD || mode==RESET){
        if(down&2)mode=mode==RESET?OPTIONS:BUILD;
        else if(down&1){
            if(mode==RESET){room_new(&course,area);remember();focus();mode=BUILD;}
            else{mode=LIBRARY;page_read();}
        }
        return 0;
    }
    if(mode==CONTENT){
        int id=course.grid[cy][cx];
        bool brick=base_tool(id)==BRICK || id==MULTI || id==STARBRICK;
        int n=brick?CONTENTS:CONTENTS-1;
        choice=(choice+n+dx+dy*3)%n;
        if(tap && tx>=160 && tx<1120 && ty>=184 && ty<504){
            int k=(ty-184)/80*3+(tx-160)/320;
            if(k<n){choice=k;down|=1;}
        }
        if(down&1){
            course.grid[cy][cx]=(brick?BBASE:QBASE)+choice;
            remember();
        }
        if(down&(1|2|1024|65536))mode=BUILD;
        return 0;
    }
    if(mode==PALETTE){
        choice=(choice+TOOLS+dx+dy*7)%TOOLS;
        if(tap && tx>=52 && tx<1228 && ty>=124 && ty<556){
            int id=(ty-124)/54*7+(tx-52)/168;
            if(id<TOOLS){choice=id;down|=1;}
        }
        if(down&1)tool=choice;
        if(down&(1|2|1024))mode=BUILD;
        return 0;
    }
    if(mode==OPTIONS){
        if(down&(2|2048)){mode=BUILD;return 0;}
        row=(row+8+dy)%8;
        if(tap && tx>=310 && tx<970 && ty>=132 && ty<612){
            row=(ty-132)/60;
            if(row<5)dx=tx<640?-1:1;else down|=1;
        }
        if(row<5 && (dx || (down&1)))change_option(dx?dx:1);
        if(down&1){
            if(row==5){copy_from=slot;mode=COPY;page_read();}
            if(row==6)mode=RESET;
            if(row==7){mode=dirty?DISCARD:LIBRARY;if(!dirty)page_read();}
        }
        return 0;
    }
    if((down&131072) || (tap && tx>=1150 && ty>=578 && ty<646)){
        if(!dirty)return -1;
        choice=0;mode=EXIT_EDITOR;return 0;
    }
    if(moving && (down&2)){moving=false;return 0;}
    if((down&(1024|2048|4096|8192|65536)) || shoulder || (tap && (ty<80 || tx>=1150)))moving=false;
    if(tap && ty<80){
        if(tx<196)down|=2048;
        else if(tx<1076){
            tool=tool/11*11+(tx-196)/80;
            from_bar=true;drop=stroke=false;
            return 0;
        }
        else if(tx<1150)tool=(tool+11)%TOOLS;
        else down|=1024;
    }else if(tap && tx>=1150 && ty>=86 && ty<646){
        static const unsigned actions[]={2048,4096,8192,0,4,8};
        int which=(ty-86)/82;
        if(which==3)tool=EMPTY;else down|=actions[which];
    }
    if(!(held&3) && tx<0)stroke=false;
    // A on an existing matching tool reopens its settings. Keep drawing
    // strokes separate so holding A across a row never opens a menu.
    int px=cx,py=cy,under=anchor(&px,&py);
    bool same=(under==PIPE || under==UNDERPIPE || under==VINE) && under==tool;
    if(block_content(under)>=0 && block_content(tool)>=0){
        bool was_brick=base_tool(under)==BRICK || under==MULTI || under==STARBRICK;
        bool is_brick=tool==BRICK || tool==MULTI || tool==STARBRICK;
        same=was_brick==is_brick;
    }
    if((down&65536) || ((down&1) && same) || (tap && ty>=650 && tx<270)){
        int ax=cx,ay=cy;
        int part_id=anchor(&ax,&ay);
        if(area && cx>=course.gx && cx<=course.gx+1 && cy>=course.gy-2 && cy<=course.gy){
            int link=area==1?UNDERPIPE:VINE;
            switch_room(0);
            for(int y=0;y<ROWS;y++)for(int x=0;x<course.width;x++)if(course.grid[y][x]==link){cx=x;cy=y;focus();}
            return 0;
        }
        if(!area && (part_id==PIPE || part_id==UNDERPIPE || part_id==VINE)){
            if(part_id==PIPE){
                cx=ax;cy=ay;stroke=false;paint(UNDERPIPE);
                if(course.grid[ay][ax]!=UNDERPIPE)return 0;
            }
            switch_room(part_id==VINE?2:1);
            tool=GROUND;
            notice="Edit this room. Goal moves the return pipe. Y > Room changes rooms.";
            return 0;
        }
        int k=block_content(course.grid[cy][cx]);
        if(k<0)notice="Point to a question block or brick to select its contents";
        else{mode=CONTENT;choice=k;}
        return 0;
    }
    if(down&1024){mode=PALETTE;choice=tool;stroke=false;return 0;}
    if(down&2048){mode=OPTIONS;row=0;stroke=false;return 0;}
    if(down&4){store_level();return 0;}
    if(down&8)return play_level(data,terrain);
    if(down&(4096|8192)){
        int next=current+((down&4096)?-1:1);
        if(next>=0 && next<=total){current=next;draft=history[current];dirty=true;focus();}
        stroke=false;return 0;
    }
    if(shoulder)tool=(tool+TOOLS+shoulder)%TOOLS;
    if(from_bar){
        drop=tx>=GX && tx<GX+VISIBLE*CELL && ty>=GY && ty<GY+HIGH*CELL;
        if(drop){cx=scroll+(tx-GX)/CELL;cy=top_row+(ty-GY)/CELL;}
        return 0;
    }
    if(tx>=270 && tx<1030 && ty>=650 && ty<695){
        cx=(tx-270)*course.width/760;
        scroll=cx-VISIBLE/2;focus();return 0;
    }
    if(down&(16384|32768)){
        cx+=down&16384?-16:16;scroll=cx-VISIBLE/2;focus();
    }
    bool touched=tx>=GX && tx<GX+VISIBLE*CELL && ty>=GY && ty<GY+HIGH*CELL;
    if(tap)dragging=touched;
    touched=touched && dragging;
    if(touched){
        int x=scroll+(tx-GX)/CELL,y=top_row+(ty-GY)/CELL;
        if(stroke && tool<PIPE){
            while(cx!=x || cy!=y){
                cx+=(x>cx)-(x<cx);cy+=(y>cy)-(y<cy);
                paint((held&2)?EMPTY:tool);
            }
        }
        cx=x;cy=y;
    }
    else{cx+=dx;cy+=dy;focus();}
    if(tool==MOVE_TOOL){
        if((down&1) || (touched && tap))move_part();
        return 0;
    }
    // A held after choosing a tool or confirming contents must not repaint it.
    if(touched || (down&3) || ((dx || dy) && (held&3)))paint((held&2)?EMPTY:tool);
    return 0;
}
static void button(int x,int y,int w,int h,uint32_t fill){
    box(x,y,w,h,13,ink);
    box(x+3,y+3,w-6,h-8,11,fill);
    box(x+9,y+5,w-18,3,1,0xffefb5ff);
}
static void pencil(int x,int y){
    // Pixel pencil over a construction block, drawn at two pixels per dot.
    box(x,y+9,34,32,5,ink);box(x+3,y+12,28,25,3,0xe68c24ff);
    box(x+5,y+14,24,3,1,gold);box(x+6,y+30,4,4,1,ink);
    for(int i=0;i<17;i++){
        int k=i<4?i+1:5,u=x+9+i*2,v=y+28-i*2;
        box(u-k,v-k,2*k+4,2*k+4,0,ink);
    }
    for(int i=2;i<17;i++){
        int k=i<4?i:4,u=x+10+i*2,v=y+29-i*2;
        box(u-k,v-k,2*k,2*k,0,i<5?paper:i>13?0xf66b58ff:i==13?paper:gold);
    }
}
static const uint32_t paint_color[TOOLS]={
 0xfff8dfff,0x82ce42ff,0xd4e1e4ff,0xca622bff,0xffbd18ff,0xff961aff,0xffdd38ff,0x45ce52ff,
 0xb56531ff,0x5bbc32ff,0xec4337ff,0x425179ff,0xfb5947ff,0x559554ff,0xee7044ff,0x6097cbff,
 0xdcd6b9ff,0x8695adff,0xff6e54ff,0xffc434ff,0x32d4b8ff,0xf84348ff,0x33a95eff,0x77de42ff,0xef4030ff,0xfc80dfff,0x3e9eefff,0x4ab538ff,0x419841ff,0xfaaa42ff,0xba7b52ff,0xc96a32ff,0xe5a137ff,
 0xfff8dfff,0x93d938ff,0x93d938ff,0x93d938ff,0x93d938ff,0xb2763dff,0xb2763dff,0x93d938ff,0x59d686ff,0x93d938ff,0x93d938ff,
 0xe63c33ff,0xff9632ff,0xffd833ff,0x34ce66ff,0x63acffff,0x3775faff,0xff9a32ff,0xb2763dff,0xb2763dff,0xb2763dff,0xb2763dff};
static void fallback_icon(int x,int y,int id){
    static const char *const marks[]={"-","","","","?","!","","","G","K","K","B","=","H","F","B","D","T","F","*","S",""};
    if(id==GOAL){box(x+17,y,3,25,0,paper);box(x+2,y+2,16,11,2,ink);box(x+16,y,5,5,2,gold);return;}
    int round=id==COIN || (id>=GOOMBA && id<START)?10:3;
    int pad=id==COIN?5:1;
    box(x+pad,y+1,26-pad*2,24,round,ink);
    box(x+pad+2,y+3,22-pad*2,20,round-2,paint_color[base_tool(id)]);
    if(id==GROUND){box(x+3,y+12,20,11,1,0xb2763dff);box(x+4,y+4,18,3,1,0xc3ee64ff);}
    if(id==BRICK){box(x+2,y+12,22,2,0,ink);box(x+12,y+2,2,10,0,ink);}
    if(id==COIN)box(x+11,y+6,3,13,1,0xfff8bcff);
    if(id==PIPE){box(x,y+2,26,9,2,ink);box(x+2,y+3,22,6,2,0x9fe652ff);}
    if(*marks[id])label(x+13,y+19,16,ink,marks[id],true);
}


#include "editor_canvas.inc"
void editor_draw(uint32_t *pixels){
    surface=pixels;
    memset(surface,0,PANEL_W*PANEL_H*4);
    if(!editor_active){
        button(982,628,274,68,gold);pencil(994,640);
        label(1050,671,25,ink,"Level Editor",false);
        box(1202,642,38,38,18,ink);label(1221,670,24,paper,"X",true);
        return;
    }
    char text[96];
    box(0,0,1280,720,0,0x24314fff);
    for(int y=0;y<720;y+=32)for(int x=0;x<1280;x+=32)
        if((x+y)%64)box(x,y,32,y==704?16:32,0,0x293755ff);
    box(0,0,1280,69,0,gold);box(0,66,1280,4,0,ink);
    pencil(24,13);
    label(84,46,32,ink,mode==COPY?"Save a copy":"Level Editor",false);
    if(mode==LIBRARY || mode==COPY){
        button(540,5,220,58,paper);label(650,42,22,ink,mode==COPY?"B   Back":"B   Exit",true);
        snprintf(text,sizeof text,"L    Page %02d / 11    R",slot/9+1);label(1100,45,24,ink,text,true);
        for(int i=0;i<9;i++){
            int n=slot/9*9+i,x=64+i%3*384,y=106+i/3*170;
            Room *l=cards[i].rooms;
            button(x,y,364,151,n==slot?gold:paper);
            snprintf(text,sizeof text,"%02d",n+1);label(x+18,y+39,25,ink,text,false);
            label(x+77,y+38,21,ink,status[i]==1?themes[l->theme].name:status[i]?"Unreadable":"New course",false);
            if(status[i]==1){
                landscape(l->theme,x+16,y+52,332,80,0);
                for(int v=0;v<ROWS;v++)for(int u=0;u<l->width;u++){
                    int id=l->grid[v][u];
                    if(id)box(x+16+u*332/l->width,y+52+v*4,(332+l->width-1)/l->width,4,0,paint_color[base_tool(id)]);
                }
                box(x+16+l->gx*332/l->width,y+58,3,68,0,paper);
            }else label(x+182,y+106,45,ink,status[i]?"!":"+",true);
        }
        label(640,653,24,paper,mode==COPY?"A   Save in empty slot       B   Cancel":"A   Create or edit        +   Play        B   Title screen",true);
    }else{
        canvas();
        if(mode==CONTENT){
            button(125,94,1030,494,paper);
            int id=course.grid[cy][cx];
            bool brick=base_tool(id)==BRICK || id==MULTI || id==STARBRICK;
            label(640,153,29,ink,brick?"Brick contents":"Question block contents",true);
            for(int i=0;i<(brick?CONTENTS:CONTENTS-1);i++){
                int x=160+i%3*320,y=184+i/3*80;
                box(x,y,308,71,10,choice==i?gold:0xefe3c6ff);
                label(x+154,y+44,22,ink,contents[i],true);
            }
            label(640,551,20,ink,"A   Apply       B   Cancel",true);
        }else if(mode==PALETTE){
            button(35,78,1210,536,paper);
            label(640,112,23,ink,"Choose a tool",true);
            for(int i=0;i<TOOLS;i++){
                int x=52+(i%7)*168,y=124+i/7*54;
                box(x,y,164,50,10,choice==i?gold:0xefe3c6ff);
                part(x+5,y+5,i,39,false);label(x+47,y+31,14,ink,tools[i],false);
            }
            label(640,587,20,ink,"A   Select      B   Back",true);
        }else if(mode==OPTIONS){
            button(280,76,720,578,paper);
            label(640,116,24,ink,"Course settings",true);
            static const char *const rows[]={"Theme","Width","Time","Start power","Room","Save a copy","Reset layout","Course library"};
            for(int i=0;i<8;i++){
                int y=132+i*60;
                box(310,y,660,54,10,i==row?gold:0xefe3c6ff);
                label(334,y+36,23,ink,rows[i],false);
                if(i==0)snprintf(text,sizeof text,"<   %s   >",themes[course.theme].name);
                if(i==1)snprintf(text,sizeof text,"<   %d tiles   >",course.width);
                if(i==2)snprintf(text,sizeof text,"<   %d   >",draft.rooms[0].timer*100);
                if(i==3)snprintf(text,sizeof text,"<   %s   >",powers[draft.rooms[0].power]);
                if(i==4)snprintf(text,sizeof text,"<   %s   >",room_names[area]);
                if(i<5)label(763,y+36,22,ink,text,true);
            }
            label(640,633,20,ink,"Left / Right   Change       A   Choose       B   Back",true);
        }else if(mode==EXIT_EDITOR){
            button(335,184,610,345,paper);
            label(640,243,29,ink,"Exit Level Editor?",true);
            const char *items[]={"Save and exit","Exit without saving","Keep editing"};
            for(int i=0;i<3;i++){
                box(370,270+i*70,540,62,10,choice==i?gold:0xefe3c6ff);
                label(640,311+i*70,23,ink,items[i],true);
            }
        }else if(mode==DISCARD || mode==RESET){
            button(280,245,720,205,paper);
            label(640,325,30,ink,mode==RESET?"Reset this room?":"Discard unsaved changes?",true);
            label(640,396,24,ink,"A   Confirm       B   Cancel",true);
        }
    }
    if(notice)label(640,706,21,gold,notice,true);
}

