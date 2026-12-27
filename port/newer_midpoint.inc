// Newer uses entry 132 for the visible flag and entry 131 for the
// checkpoint trigger. They are separate objects and communicate by event.
static unsigned nx_midpoint_file(){
    unsigned world=gSaveCache.mWorldIndex;
    return 2672-131+world+(world==7 && gNodeKind>4 && gNodeKind!=13 && gNodeKind!=14);
}

class NxMidpoint : public ReactiveObject {
    bool taken;
    int shake,angle;
    static void touch(Collider *own,Collider *other){
        NxMidpoint *flag=(NxMidpoint*)own->mOwner;
        if(flag->taken || other->mOwner!=GetObjectBySlot(0))return;
        flag->taken=true;
        flag->shake=720;
        unsigned event=flag->mCreationParam&255;
        if(event && event<=64)gFlags|=(u64)1<<(event-1);
        int s=FX_SinIdx((u16)flag->angle),c=FX_CosIdx((u16)flag->angle);
        Vector pos(flag->mPos.x+8*c-40*s,flag->mPos.y+8*s+40*c,0);
        CreateEmitterAt(0x41,&pos);
        nx_log("Newer midpoint",event);
    }
public:
    s32 TryInitOnCreate(){
        taken=gIsRememberedGameStateSet || IsRememberedCourseCurrent();
        shake=-1;
        mPos.y-=0x2c000;
        if(mCreationParam&0x10000)mPos.x+=0x8000;
        if(mCreationParam&0x20000)mPos.y+=0x8000;
        unsigned rotation=(mCreationParam>>8)&255;
        angle=-(int)rotation*128;
        ColliderParams box={0,0,0x10000,0x18000,4,0,3,0x400,0,touch};
        if(!(rotation&63)){
            bool horizontal=rotation&64;
            box.mOffsetX=horizontal?0x24000:0x8000;
            box.mOffsetY=horizontal?0x8000:0x24000;
            box.mHalfWidth=horizontal?0x19000:0x3000;
            box.mHalfHeight=horizontal?0x3000:0x19000;
            if(rotation&128)box.mOffsetX=-box.mOffsetX;
            if(!!(rotation&128)!=horizontal)box.mOffsetY=-box.mOffsetY;
        }else{
            int s=FX_SinIdx((u16)angle),c=FX_CosIdx((u16)angle);
            box.mOffsetX=8*c-36*s;
            box.mOffsetY=8*s+36*c;
        }
        mCollider.SetupCollider(this,&box,0);
        mCollider.AddToColliderList();
        return TRUE;
    }
    BOOL AdvanceNormalState(){
        if(shake==360)StartSoundId(GetSlotCharacter(0)?SE_VOC_LU_JUMP_03:SE_VOC_MA_JUMP_03,NULL);
        if(shake>=0)shake-=20;
        // The DS retains the midpoint until the course ends. Its goal
        // callback still runs when the flag is well behind the camera.
        return TRUE;
    }
    s32 DrawObject(){
        int a=angle;
        if(shake>0)a+=FX_CosIdx((u16)(shake*65536/360))*shake*3/8192;
        int s=FX_SinIdx((u16)a),c=FX_CosIdx((u16)a);
        nx_flag_quad(nx_midpoint_file(),0,mPos.x,mPos.y,mPos.z,54,64,48,64,0,a);
        nx_flag_quad(nx_midpoint_file(),taken?GetSlotCharacter(0)+1:3,
                     mPos.x+9*c-40*s,mPos.y+9*s+40*c,mPos.z-0x500,34,19,32,16,0,a);
        return TRUE;
    }
};
