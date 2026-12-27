// ExtraPrize uses one actor for Dragon Coins, clocks, 3-UPs and ten-coins.
// The Dragon Coin IDs belong to the course, including its side rooms.
static unsigned dragon_mask,dragon_count;
void nx_reset_prizes(){dragon_mask=dragon_count=0;}

class NxPrize : public ReactiveObject {
    unsigned type,bit,frame;
    int age;
    static void touch(Collider *own,Collider *other){
        NxPrize *p=(NxPrize*)own->mOwner;
        if(p->age<0 && other->mOwner==GetObjectBySlot(0))p->age=0;
    }
    void award(){
        if(type==3){
            if(dragon_mask&bit){RequestEnd();return;}
            dragon_mask|=bit;
            StartSoundId(SE_OBJ_COIN_BOUND,&mPos);
            AddScoreAtOffsetUnlessTwoSlots(4+dragon_count,0xb000,0x28000,0);
            KeepEmitter156At(mPos.x+0x8000,mPos.y+0x10000,0);
            dragon_count=(dragon_count+1)%5;
            nx_log("Newer dragon mask",dragon_mask);
        }else if(type==4){
            KeepEmitter156At(mPos.x+0x10000,mPos.y+0x10000,0);
            Vector pos(mPos.x+0xb000,mPos.y+0x20000,0);
            AddTransientForSlotToPool(9,&pos,0);
        }else if(type){
            Vector pos(mPos.x+0x8000,mPos.y+0x10000,0);
            StartSoundId(SE_SYS_SWITCH_CT_LAST,&pos);
            AddScoreAtOffsetUnlessTwoSlots(type==1?9:0,0xb000,0x18000,0);
            int time=gTimeRemaining+4096*(type==1?10:100);
            if(gTimeRemaining<409600 && time/4096>100)TrySetTempoRatio(256);
            gTimeRemaining=time/4096>999?4091904:time;
        }else{
            for(int i=-1;i<=1;i++)
                AddScoreAtOffsetUnlessTwoSlots(8,0x8000+i*0x20000,i?0x18000:0x28000,0);
        }
    }
public:
    s32 TryInitOnCreate(){
        type=mCreationParam&15;
        bit=1u<<((mCreationParam>>12)&15);
        if(type>4 || (type==3 && (dragon_mask&bit)))return FALSE;
        age=-1;
        frame=0;
        mPos.x+=(mCreationParam&0x100)?0x4000:-0x4000;
        mPos.y-=(mCreationParam&0x200)?0x8000:0x10000;
        mPos.z=(mCreationParam&0x400)?0x200000:0;
        mViewBoundsSize.mX=mViewBoundsSize.mY=100;
        int w=type>=3?7:6,h=type==3?10:type?7:6;
        mScale.x=0x10000*w/5;
        mScale.y=0x10000*h/5;
        mScale.z=0x10000*6/5;
        ColliderParams box={0x9000*w/5,0x8000*h/5,0x7800*w/5,0x7000*h/5,
                            6,0,0x93,0x400,0x8000,touch};
        mCollider.SetupCollider(this,&box,0);
        mCollider.AddToColliderList();
        if(type==3)nx_log("Newer dragon spawn",bit);
        return TRUE;
    }
    BOOL AdvanceNormalState(){
        if(age<0)return !RequestEndIfOutOfBounds(0);
        if(!age)award();
        if(type==3 && dragon_count && (age==3 || age==6 || age==9))
            StartSoundId(SE_OBJ_COIN_BOUND,&mPos);
        if(type==4 && age<10){
            AddScore(0,100);
            TryAddCoin(0);
            StartSoundId(SE_OBJ_GET_COIN,&mPos);
        }
        if(!type && (age==30 || age==60))StartSoundId(SE_SYS_ONE_UP,&mPos);
        static const int lifetime[]={90,200,200,20,11};
        if(age++==lifetime[type])RequestEnd();
        return TRUE;
    }
    void RequestEndOnEvent(SlotPlayer *){}
    s32 DrawObject(){
        if(age>=0)return TRUE;
        // A unit quad with the patch's fixed-point scale keeps the
        // fractional 19.2 and 22.4 pixel sizes at higher resolutions.
        nx_flag_quad(2648-131+type,0,mPos.x,mPos.y,mPos.z,128,128,
                     32,32,type?frame/8:0,0,-1,mScale.x,mScale.y);
        if(!gExecuteBlockedMask && !gMenuOpen)frame=(frame+1)%31;
        return TRUE;
    }
};
Process *nx_create_prize(){return new NxPrize();}
