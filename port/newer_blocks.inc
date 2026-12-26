// Sprite 6 spans three tile columns. Use the existing tile collision
// system so the block participates in strikes from players and shells.
struct NxTriple { int x,y; unsigned contents; };
static NxTriple nx_triples[64];
static int nx_count;
extern "C" void nx_reset_triples(){nx_count=0;}
extern "C" void nx_log(const char*,unsigned);
static void nx_triple(ObjectEntry *e,u8 *flags){
    if(*flags&1)return;
    *flags|=1;
    unsigned data=e->mCreationParam;
    if(data&0x10000000 || nx_count==64)return;
    int x=e->mTileX*16,y=e->mTileY*16;
    if(x>0xffd0 || y>0xfff0)return;
    for(int i=0;i<nx_count;i++)if(nx_triples[i].x==x && nx_triples[i].y==y)return;
    nx_triples[nx_count++]={x,y,data};
    for(int i=0;i<3;i++)gTileMapView->WriteTileValueFromTable(x+16*i,y,10,0);
    nx_log("Newer triple block",data);
}
static bool nx_strike_triple(int x,int y,int direction){
    for(int i=0;i<nx_count;i++){
        NxTriple &block=nx_triples[i];
        if(block.y!=y || (unsigned)(x-block.x)>=48)continue;
        int left=block.x;
        block.y=-1;
        for(int j=0;j<3;j++){
            int col=left+32-16*j;
            gTileMapView->WriteTileValueFromTable(col,y,1,0);
            Vector pos((col+8)*4096,-(y+16)*4096,0);
            unsigned param=(block.contents>>(4*j))&15;
            if(direction==3)param|=0xc0000;
            CreateWithStartValues(31,param,&pos,NULL,NULL,NULL);
        }
        return true;
    }
    return false;
}
