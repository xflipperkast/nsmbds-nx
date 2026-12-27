// Newer 1.19 reuses the first thundercloud process (entry 324). The
// movement settings follow the 16 overlay selectors in course block 14.
extern "C" unsigned nx_newer;
class NxMovement : public ReactiveObject {
    struct Settings {
        u16 kind;
        u8 count,depth;
        u32 param;
        u8 multiplier,unused,rotation,offset,x,y,event2,event1;
    };
    const Settings *settings;
    int ids[16];
    unsigned tick,dead;
    bool active;

    bool in_range(){
        SlotPlayer *p=GetObjectBySlot(0);
        if(!p)return false;
        int extra=settings->kind>>12;
        if(extra>=14)return true;
        int dx=p->mPos.x-mPos.x,dy=p->mPos.y-mPos.y;
        int rx=(3+(mCreationParam>>28)+extra)*65536+gZoom[0]*128;
        int ry=(38+((mCreationParam>>24)&15)+extra)*65536;
        return dx>=-rx && dx<=rx && dy>=-ry && dy<=ry;
    }

    void place(ReactiveObject *obj,unsigned i){
        int speed=(mCreationParam>>8)&15;
        if(speed>=8)speed-=16;
        speed*=settings->multiplier+1;
        int phase=((mCreationParam>>16)&15)*4096;
        phase+=(65536*i)/settings->count;
        phase+=(int)(tick%800)*speed*65536/800;
        int unit=(settings->offset&4)?8:16;
        int x=settings->x*16+((settings->offset&1)?8:0);
        int y=settings->y*16+((settings->offset&2)?8:0);
        obj->mPos.x=mPos.x+x*4096+(mCreationParam>>28)*unit*FX_SinIdx((u16)phase);
        obj->mPos.y=mPos.y+y*4096+((mCreationParam>>24)&15)*unit*FX_CosIdx((u16)phase);
        obj->mPos.z=mPos.z;
    }

    void update(){
        bool near=in_range();
        if(!near && !active)return;
        for(unsigned i=0;i<settings->count;i++){
            if(dead&(1u<<i))continue;
            ReactiveObject *obj;
            if(!active){
                // Match course spawning. RedCoin reads the global mask during
                // creation, then uses its own copy for the ring timer.
                CreationFlagHandles savedHandles=gCreationFlagHandles;
                u64 savedMask=gCreationFlagMask;
                gCreationFlagHandles.mFlagHandleBytes[0]=settings->event1;
                gCreationFlagHandles.mFlagHandleBytes[1]=settings->event2;
                u64 mask=0;
                for(int j=0;j<2;j++){
                    unsigned event=gCreationFlagHandles.mFlagHandleBytes[j];
                    if(event && event<=64)mask|=(u64)1<<(event-1);
                }
                gCreationFlagMask=mask;
                obj=(ReactiveObject*)CreateWithStartValues(settings->kind&511,settings->param,
                                                         &mPos,NULL,NULL,NULL);
                gCreationFlagHandles=savedHandles;
                gCreationFlagMask=savedMask;
                if(!obj){dead|=1u<<i;continue;}
                ids[i]=obj->mId;
                obj->mFirstFlagHandle=settings->event1;
                obj->mSecondFlagHandle=settings->event2;
                obj->mFlagMask=mask;
                int extra=settings->kind>>12;
                int distance=2000+100*extra;
                obj->mEndBoundsSize.mX=obj->mEndBoundsSize.mY=extra>=14?65535:distance;
                obj->mViewBoundsSize.mX=obj->mViewBoundsSize.mY=extra==15?65535:extra==14?256:distance/11;
            }else{
                obj=FindObjectById<ReactiveObject>(ids[i]);
                if(!obj || obj->mEndRequested){dead|=1u<<i;continue;}
                if(!near){obj->RequestEnd();continue;}
            }
            if(!active || !(settings->offset&8))place(obj,i);
        }
        if(active && near && (!mFirstFlagHandle || (mFlagMask&gFlags)))tick++;
        active=near;
        if(dead==(1u<<settings->count)-1)RequestEndAndAdjustEntry(1);
    }
public:
    s32 TryInitOnCreate(){
        unsigned offset=((mCreationParam&15)+1)*16;
        if(offset+16>gTableSizes[13])return FALSE;
        settings=(const Settings*)(gCourseTables[13].mBytes+offset);
        // All controllers in the USA 1.19 courses use a constant-speed
        // ellipse (zero height gives a horizontal oscillation).
        unsigned kind=settings->kind&511;
        if(!settings->count || settings->count>16 || (mCreationParam&0xb0) ||
           (kind!=66 && kind!=67 && kind!=77 && kind!=80 && kind!=162))return FALSE;
        tick=dead=0;
        active=false;
        mPos.y-=65536;
        mPos.z=settings->depth*10000;
        nx_log("Newer movement",kind);
        update();
        return TRUE;
    }
    BOOL AdvanceNormalState(){update();return TRUE;}
    s32 DrawObject(){return TRUE;}
};
