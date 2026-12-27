// Newer sprite 6 is one solid, animated object. Tile strikes on the two
// neighbouring bricks must not substitute for a hit on its underside.
#include "main/rect_records.h"
#include "main/sound_ids.h"
class NxTripleBlock : public ReactiveObject {
    Bounds bounds;
    unsigned file,phase,hits,bump;
    bool down,spent,listed;

    void strike(bool groundPound){
        if(spent || bump)return;
        down=groundPound;
        spent=!(mCreationParam&0x100000) || ++hits>=10;
        bump=1;
        mPos.z=0x2000;
        Vector pos(mPos.x+0x28000,mPos.y,0);
        for(unsigned i=0;i<3;i++){
            unsigned item=(mCreationParam>>(4*i))&15;
            CreateWithStartValues(PROCESS_KIND_CONTENT_OBJECT,item|(down?0xc0000:0),&pos,NULL,NULL,NULL);
            StartSoundId(item==2?SE_OBJ_GET_COIN:SE_OBJ_ITEM_APPEAR,&pos);
            pos.x-=0x10000;
        }
    }
    static void top(void *self,void *other){
        SlotPlayer *p=GetObjectBySlot(0);
        if(p && p==other && (p->mStatusFlags&PLAYER_FLAG_GROUND_POUND_FALL))
            ((NxTripleBlock*)self)->strike(true);
    }
    static void bottom(void *self,void *other){
        if(other==GetObjectBySlot(0))((NxTripleBlock*)self)->strike(false);
    }
    static void side(void *self,void *other){
        unsigned kind=((WorldObject*)other)->mKindNumber;
        if(kind==94 || kind==95 || kind==54)((NxTripleBlock*)self)->strike(false);
    }
public:
    s32 TryInitOnCreate(){
        listed=false;
        if(mCreationParam&0x10000000)return FALSE;
        unsigned theme=GetRectBg3BackgroundId(mContainingRectId);
        file=2667-131+(theme<=3?theme:0);
        AcquireHeapFileInActiveSlots(file,0);
        phase=hits=bump=0;
        down=spent=false;
        mPos.y-=0x10000;
        if(mCreationParam&0x10000)mPos.x+=0x8000;
        if(mCreationParam&0x20000)mPos.y+=0x8000;
        mViewBoundsSize.mX=mViewBoundsSize.mY=0x80;
        BoundsRecord box={0,0x10000,0x30000,0,(void*)top,bottom,side};
        bounds.InitFromRecord(this,&box,0,0,NULL);
        bounds.AddToList();
        listed=true;
        nx_log("Newer triple block",mCreationParam);
        return TRUE;
    }
    s32 Release(){
        if(listed)bounds.RemoveFromList();
        return TRUE;
    }
    void RequestEndOnEvent(SlotPlayer *){}
    BOOL AdvanceNormalState(){
        if(bump){
            mPos.y+=(bump<=5?1:-1)*(down?-0x1000:0x1000);
            if(++bump>10)bump=0;
            bounds.RefreshBounds();
        }else if(!spent){
            phase=(phase+1)&63;
            if(hits && !(phase&31))hits++;
        }
        return TRUE;
    }
    s32 DrawObject(){
        nx_flag_quad(file,spent,mPos.x,mPos.y,mPos.z,48,16,32,16,
                     spent?0:phase/8,0,spent && file!=2537);
        return TRUE;
    }
};

Process *nx_create_triple(){return new NxTripleBlock();}
