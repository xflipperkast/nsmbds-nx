// USA 1.19 hammer.c. The projectile uses a separate enemy contact table
// and travels on a parabola whose width depends on the player's speed.
static int nx_hammers[2];
class NxHammer : public ReactiveObject {
    int originX,originY,speed,sign,angle;
    float a,b;
    bool spent;
    static void hit(Collider *own,Collider *other){
        NxHammer *h=(NxHammer*)own->mOwner;
        unsigned kind=other->mOwner->mKindNumber;
        static const unsigned actions[]={
            0,0x15554000,0x15a5a440,0x00055000,0x00181500,0x50550544,
            0x41109561,0x50419409,0x40010a9a,0x02441555,0,0x00080000,
            0,0x4000,0xa0000000,0x40000000
        };
        if(h->spent || kind>=256)return;
        unsigned action=(actions[kind/16]>>(2*(kind%16)))&3;
        if(action!=1 && action!=2)return;
        ReactiveObject *enemy=(ReactiveObject*)other->mOwner;
        h->spent=true;
        StartSoundId(0x70,&h->mPos);
        if(action==1 && !(kind==54 && (enemy->mCreationParam&4096)) &&
           !(kind==136 && (enemy->mCreationParam&16))){
            enemy->mContactSide=h->mPos.x<enemy->mPos.x?0:1;
            enemy->SetOwnerSlot(0);
            enemy->mPendingReactions|=PENDING_REACTION_ENEMY_CONTACT;
            other->mDisabledBits|=COLLIDER_DISABLED_UNTIL_CONTACTS_CLEARED;
            Vector score(enemy->mPos.x,enemy->mPos.y+0x18000,0);
            AddScore(0,200);
            AddTransientForSlotToPool(1,&score,0);
            nx_log("Newer hammer hit",kind);
        }
        h->RequestEnd();
    }
public:
    s32 TryInitOnCreate(){
        sign=(mCreationParam&1)?-1:1;
        int velocity=mCreationParam>>2;
        float width=0x38000+15*velocity;
        float height=(mCreationParam&2)?0x18000:0x10000;
        b=4*height/width;
        a=-b/width;
        speed=10000+velocity/2;
        originX=mPos.x+sign*0x10000;
        originY=mPos.y+0x10000;
        angle=0;
        spent=false;
        mPos.z=0x200000;
        mViewBoundsSize.mX=mViewBoundsSize.mY=32;
        mEndBoundsSize.mX=mEndBoundsSize.mY=128;
        ColliderParams box={0x8000,0,0x6000,0x6000,1,0,0x930,0,0,hit};
        mCollider.SetupCollider(this,&box,0);
        mCollider.AddToColliderList();
        StartSoundId(SE_EMY_HAMMER,&mPos);
        nx_log("Newer hammer throw",mCreationParam);
        return TRUE;
    }
    BOOL AdvanceNormalState(){
        float x=sign*(mPos.x-originX);
        int rate=(int)((2*a*x+b)*100);
        int step=speed-15*(rate<0?-rate:rate);
        if(step<10)step=10;
        x+=step;
        mPos.x+=sign*step;
        mPos.y=originY+(int)(a*x*x+b*x);
        angle+=sign*0x300;
        if(!(angle%0x6000))StartSoundId(SE_EMY_HAMMER,&mPos);
        if(mPos.y<originY-0x180000)RequestEnd();
        return !RequestEndIfOutOfBounds(0);
    }
    s32 DrawObject(){
        int c=FX_CosIdx((u16)angle),s=FX_SinIdx((u16)angle);
        nx_flag_quad(2629-131,0,mPos.x+0x8000-8*(sign*c-s),mPos.y-8*(sign*s+c),
                     mPos.z,sign*16,16,16,16,0,angle);
        return TRUE;
    }
};
Process *nx_create_hammer(){return new NxHammer();}
bool nx_throw_hammer(SlotPlayer *player,int facing,int velocity,bool up){
    for(int i=0;i<2;i++){
        if(nx_hammers[i] && FindObjectById<ReactiveObject>(nx_hammers[i]))continue;
        Vector pos(player->mPos.x+(facing?-0x9000:0x9000),
                   player->mPos.y+0x13000+(up?0x8000:0),0x200000);
        unsigned param=facing|(up?2:0)|((velocity<0?-velocity:velocity)<<2);
        Process *p=CreateWithStartValues(253,param,&pos,NULL,NULL,NULL);
        if(!p)return false;
        nx_hammers[i]=p->mId;
        return true;
    }
    return false;
}
