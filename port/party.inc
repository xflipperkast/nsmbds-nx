// Included beside SlotPlayer::AdvanceOnExecute in the native build.
// Camera positions are 20.12 fixed point. Keep the two original DS slots
// intact and identify party members by the spare creation parameter bits.
extern "C" unsigned nx_margin,nx_boss;
static int party_abs(int n){return n<0?-n:n;}
static int party_clamp(int n,int low,int high){return n<low?low:n>high?high:n;}
static SlotPlayer *party_player(unsigned index){
    return (SlotPlayer*)nx_players[index];
}
static bool playing(unsigned i){
    // Invulnerability flickers the model every few frames. It must not
    // remove a live player from camera tracking or respawn selection.
    return party_player(i) && !(nx_dead&(1u<<i)) && !(party_player(i)->mActionFlags&PLAYER_FLAG_HIDDEN);
}
static unsigned party_lives(unsigned i){return i?nx_lives[i]:GetSlotLivesRemaining(0);}
static const unsigned party_wait=5*60;
static struct PartyPassage {
    SlotPlayer *owner;
    unsigned ticks;
    bool ready,door;
    int x,y;
    unsigned inside;
} passage;
static unsigned finish_ticks;
struct PartyCamera {
    // At 2.5x the 16:9 view spans 855x480 pixels. Leave space in the
    // 1024x512 ring for alignment and one extra row of terrain.
    enum { maxScale=10240 };
    int scale,hold,centerX,centerY;
    bool active;
    static int follow(int current,int target,int zone){
        int delta=target-current;
        int d=party_abs(delta)-zone*4096;
        if(d<=0)return current;
        int step=party_clamp((d+5)/6,0,6*4096);
        return current+(delta<0?-step:step);
    }
    void frame(int left,int right,int top,int bottom,int width,int x,int y,unsigned count){
        // Frame the extremes with breathing room on both sides. A taller
        // separation needs additional clearance for jumps and landing.
        int dx=(right-left+width*2048)/width;
        int dy=(bottom-top+96*4096)/192;
        int target=party_clamp(dx>dy?dx:dy,4096,maxScale);
        if(nx_fixed_zoom){target=4096;hold=0;}
        target=(target+8)&~15;
        if(target>=scale)hold=20;
        else if(hold){--hold;target=scale;}
        int delta=target-scale;
        if(party_abs(delta)>16)delta/=5;
        scale+=party_clamp(delta,-32,96);
        scale=(scale+8)&~15; // BG affine coefficients use 8.8 fixed point.
        if(party_abs(target-scale)<48)scale=(target+8)&~15;
        active=count>1 || scale>4096;
        centerX=follow(x,left+(right-left)/2,dx>4096?4:12);
        centerY=follow(y,top+(bottom-top)/2-12*4096,dy>4096?8:24);
    }
};
static PartyCamera camera={4096};
static void party_lead(unsigned index){
    nx_leader=index;
    gObjectBySlot[0]=party_player(index);
}
static void party_enter(SlotPlayer *player,bool door=false){
    if(passage.owner || finish_ticks)return;
#ifndef __aarch64__
    if(door)nx_log("first door",(player->mCreationParam>>8)&3);
#endif
    passage.owner=player;
    passage.door=door;
    if(door){
        passage.x=player->mTargetPos.x;
        passage.y=player->mTargetPos.y;
    }
    passage.ticks=party_wait;
    party_lead((player->mCreationParam>>8)&3);
}
extern "C" int nx_same_door(int x,int y){
    return nx_party && passage.door && passage.ticks && x==passage.x && (y&~4095)==passage.y;
}
extern "C" int nx_entry_locked(){
    return nx_party && (passage.owner || finish_ticks);
}
extern "C" void nx_entry_tick(){
    if(!nx_party || !passage.ticks)return;
    if(passage.door && passage.ready){
        unsigned owner=1u<<((passage.owner->mCreationParam>>8)&3);
        unsigned waiting=((1u<<nx_party)-1)&~(nx_dead|passage.inside|owner);
        if(!waiting)passage.ticks=1;
    }
    if(--passage.ticks)return;
    if(passage.ready)passage.owner->StartEntranceOrEndLevel(0);
}
extern "C" void nx_party_finish(unsigned winner){
    passage={};
    party_lead(winner);
    finish_ticks=party_wait;
}
extern "C" void nx_finish_tick(){
    if(!nx_party || !finish_ticks)return;
    if(--finish_ticks)gCourseEndFlags&=~0x10u;
    else gCourseEndFlags|=0x10;
}
extern "C" void nx_party_end(unsigned flags){
    passage={};
    finish_ticks=0;
    camera={4096};
    nx_boss=0;
    if(!nx_party)return;
    if(flags&1){
        for(unsigned i=0;i<nx_party;i++)if(!party_lives(i) && (nx_dead&(1u<<i))){
            if(i)nx_lives[i]=4;
            else SetLivesRemaining(0,4);
        }
        nx_dead=0;
    }
}
extern "C" int nx_guest_life(int x,int y){
    if(!nx_party || !nx_players[0])return 0;
    int nearest=0,best=0x7fffffff;
    for(unsigned i=0;i<nx_party;i++)if(playing(i)){
        if(nx_item_actor==party_player(i)){nearest=i;break;}
        int d=party_abs(x-party_player(i)->mPos.x)+party_abs(y-party_player(i)->mPos.y);
        if(d<best){best=d;nearest=i;}
    }
    if(!nearest)return 0;
    if(nx_lives[nearest]<99)++nx_lives[nearest];
    return 1;
}
static bool party_recover(SlotPlayer *player,bool fell){
    unsigned index=(player->mCreationParam>>8)&3;
    if(player!=party_player(index))return false;
    unsigned anchor=0;
    while(anchor<nx_party && (anchor==index || !playing(anchor)))++anchor;
    if(nx_dead&(1u<<index))return true;
    // A hidden player inside a pipe is still alive during the countdown.
    if(anchor==nx_party && passage.owner && passage.owner!=player)
        anchor=(passage.owner->mCreationParam>>8)&3;
    if(anchor==nx_party)return false;
    if(!fell && player->mInvulnerableTimer)return true;
    if(!index)RemoveLifeFromSlot(0);
    else if(nx_lives[index])--nx_lives[index];
    nx_dead|=1u<<index;
    nx_held|=1u<<index;
    player->mCollider.RemoveFromColliderList();
    if(player->mPower){
        player->SwitchPowerAtOnce(0);
        player->RefreshColliderFromPowerTable();
        player->RefreshCollidersByAnimation(0);
    }
    if(index)nx_powers[index]=0;
    player->StartDeadPose();
    player->StartSoundStacked(0x152,&player->mPos);
    nx_dying[index]=1;
    if(index==nx_leader){
        nx_leader=anchor;
        gObjectBySlot[0]=party_player(anchor);
    }
    return true;
}
// Use the original pose, rise, gravity and animation without pausing the
// surviving players or starting the single-player scene transition.
static void party_animate_death(SlotPlayer *player,unsigned index){
    unsigned tick=++nx_dying[index];
    if(tick==32)player->StartDeathRise(0);
    if(tick>32 && player->AdvanceDeathRiseAndFall()){
        player->mCharacterModel.mDrawFlags&=~CHARACTER_MODEL_DRAW_FLAG_PART_HIGH;
        player->mIsVisible=0;
        nx_dying[index]=0;
    }
    player->AdvanceAnimation();
}
static bool party_rejoin(SlotPlayer *player,unsigned index,bool down){
    unsigned bit=1u<<index;
    bool pressed=down && !(nx_held&bit);
    if(down)nx_held|=bit;else nx_held&=~bit;
    if(!pressed || nx_dying[index] || nx_boss || !party_lives(index) || !playing(nx_leader) ||
       (gCourseEndFlags&0x80000001u))return false;
    nx_dead&=~bit;
    player->mPos=party_player(nx_leader)->mPos;
    player->mIsVisible=1;
    if(!index){nx_leader=0;gObjectBySlot[0]=player;}
    player->mVelocity.x=player->mVelocity.y=0;
    player->mInvulnerableTimer=SLOT_PLAYER_POWER_LOSS_INVULNERABLE;
    player->TryForceJumpWithSpeed(0x3000);
    return true;
}
// Shared camera targets are in world coordinates, with positive Y down.
extern "C" int nx_camera_center(int *x,int *y){
    if(!camera.active)return 0;
    *x=camera.centerX;
    *y=camera.centerY;
    return 1;
}
extern int gViewHeight[2],gViewLeftBeforeShake[2],gViewTopBeforeShake[2];
extern "C" void nx_party_focus(int *scale,int allowed){
    camera.active=false;
    if(!allowed || !nx_party || !playing(nx_leader) || passage.owner || finish_ticks ||
       nx_boss || *scale<4096 || *scale>PartyCamera::maxScale || !gViewWidth[0])return;
    int left=party_player(nx_leader)->mPos.x,right=left;
    int bottom=-party_player(nx_leader)->mPos.y,top=bottom;
    unsigned count=0;
    for(unsigned i=0;i<nx_party;i++)if(playing(i)){
        SlotPlayer *p=party_player(i);
        int x=p->mPos.x,y=-p->mPos.y;
        if(x<left)left=x;
        if(x>right)right=x;
        if(y<top)top=y;
        if(y>bottom)bottom=y;
        ++count;
    }
    camera.frame(left,right,top,bottom,256+2*(int)nx_margin,
                 gViewLeftBeforeShake[0]+gViewWidth[0]/2,
                 gViewTopBeforeShake[0]+gViewHeight[0]/2,count);
    *scale=camera.scale;
}

// Forced camera motion must not tunnel through terrain. Resolve each pixel
// against the same side contacts as a normal player push, including platforms.
static bool party_push(SlotPlayer *player,int target){
    int dir=target>player->mPos.x?1:-1;
    while(player->mPos.x!=target){
        int x=player->mPos.x;
        int step=party_clamp(target-x,-4096,4096);
        if(!player->TryAddPosX(step) || (player->mPos.x-x)*dir<=0)return false;
        if((player->mPos.x-target)*dir>=0)return true;
    }
    return true;
}
static void party_contacts(SlotPlayer *player,unsigned index){
    if(!playing(index) || player->mPaused || player->mKind==SLOT_PLAYER_KIND_DEATH ||
       (player->mActionFlags&(PLAYER_FLAG_HIDDEN|PLAYER_FLAG_DRIVEN_POS_X_AND_ANGLE)))return;
    if(gViewWidth[0]>0 && !passage.owner && !finish_ticks && !nx_boss &&
       (camera.active || gPathScrollNextPointIndex[0]>=2)){
        int pad=(int)nx_margin*(gViewWidth[0]>>8)-9*4096;
        extern int nx_pan[2];
        int left=gViewLeftBeforeShake[0]+nx_pan[0];
        int target=party_clamp(player->mPos.x,left-pad,left+gViewWidth[0]+pad);
        if(player->mPos.x!=target){
            if((target>player->mPos.x)==(player->mMoveSpeed<0))player->mMoveSpeed=0;
            if(!party_push(player,target) && party_recover(player,true))return;
        }
    }
    player->ClampPosXToBounds();
}
#ifndef __aarch64__
#include "sequence_archive_slot_control.h"
extern "C" int nx_item_probe(unsigned tick){
    if(tick==0){
        SlotPlayer *p=party_player(1);
        Vector pos=p->mPos;
        PartyItemActor source(p);
        party_player(0)->mPower=1;
        p->mPower=SLOT_PLAYER_STATE_POWER_TINY;
        ContentObject *item=CreateWithStartValuesAs<ContentObject>(PROCESS_KIND_CONTENT_OBJECT,0,&pos,NULL,NULL,NULL);
        if(!item || item->mKind!=0 || item->mPartyCarrier!=1)return 201;
        item->RequestEnd();
        party_player(0)->mPower=p->mPower=0;
        for(unsigned i=0;i<4;i++){
            SlotPlayer *user=party_player(i);
            unsigned lives=party_lives(i);
            item=CreateWithStartValuesAs<ContentObject>(PROCESS_KIND_CONTENT_OBJECT,7,&pos,NULL,NULL,NULL);
            if(!item)return 202;
            item->mCollisionObject=user;
            item->mCollisionSlotIndex=0;
            if(!item->TryGiveToPlayer() || party_lives(i)!=lives+1)return 203+i;
            user->mPower=user->mRequestedPower=SLOT_PLAYER_STATE_POWER_PROJECTILE;
            item=CreateWithStartValuesAs<ContentObject>(PROCESS_KIND_CONTENT_OBJECT,9,&pos,NULL,NULL,NULL);
            if(!item)return 207;
            item->mCollisionObject=user;
            item->mCollisionSlotIndex=0;
            if(!item->TryGiveToPlayer() || (i?nx_reserve[i]:GetSlotStoredPower(0))!=2)return 208+i;
            user->mPower=user->mRequestedPower=0;
        }
    }
    if(tick==12 && (nx_reserve[1] || !nx_reserve[2] || nx_reserve[3] || !GetSlotStoredPower(0)))return 212;
    if(tick==24 && (nx_reserve[2] || GetSlotStoredPower(0)))return 213;
    return 0;
}
// Drop the chosen player onto a real Goomba. The other three stay grounded.
extern "C" int nx_stomp_probe(unsigned tick,unsigned member){
    if(member>=nx_party || !member)return 192;
    SlotPlayer *p=party_player(member);
    if(!tick){
        Vector pos=p->mPos;
        pos.x=180*4096;
        if(!CreateObjectByKind(148,0,&pos))return 192;
        p->mPos=pos;
        p->mPos.y+=18*4096;
        p->mVelocity.y=-0x2000;
    }
    if(tick==5){
        for(unsigned i=0;i<nx_party;i++){
            SlotPlayer *v=party_player(i);
            nx_log("stomp velocity",v->mVelocity.y);
            if((v->mVelocity.y>0)!=(i==member))return 193;
        }
    }
    // Throw at the leader and also check a guest-to-guest hit.
    unsigned target=member==3?1:0;
    if(tick==60){
        int x=52;
        for(unsigned i=0;i<nx_party;i++)if(i!=member && i!=target){
            party_player(i)->mPos.x=x*4096;
            x+=16;
        }
        party_player(target)->mPos.x=92*4096;
        p->mPos.x=128*4096;
        p->mFacing=1;
        p->mDownBits=0x802; // Hold Run for pickup, then let normal input release it.
        Vector pos=p->mPos;
        auto *shell=CreateObjectByKind(149,0x10,&pos);
        if(!shell || !shell->TryStartBeingCarriedBy(p) || nx_dead)return 194;
    }
    if(tick==63 && (!p->mLinkedObject || party_abs(p->mLinkedObject->mPos.x-p->mPos.x)>24*4096))return 204;
    if(tick==77 && nx_dead)return 205;
    if(tick==90 && nx_dead!=(1u<<target))return 195;
    return 0;
}
extern "C" int nx_mega_probe(unsigned tick,unsigned member){
    if(member>=nx_party)return 196;
    SlotPlayer *p=party_player(member);
    if(!tick){
        for(unsigned i=0;i<nx_party;i++)party_player(i)->mPos.x=(48+i*40)*4096;
        if(!p->TryRequestAllowedPower(SLOT_PLAYER_STATE_POWER_GIANT))return 196;
    }
    if(tick==120){
        nx_log("mega timer",GetColorTimer(0));
        if(p->mPower!=SLOT_PLAYER_STATE_POWER_GIANT || gCurrentSeqId!=3)return 197;
        for(unsigned i=0;i<nx_party;i++)if(i!=member){
            SlotPlayer *other=party_player(i);
            other->mPos=p->mPos;
            other->mPos.x+=12*4096;
        }
    }
    if(tick==125){
        if(nx_dead)return 198;
        for(unsigned i=0;i<nx_party;i++)if(i!=member){
            party_player(i)->mPos.x=(48+i*40)*4096;
            party_player(i)->SwitchPowerAtOnce(1);
        }
    }
    if(tick==600 && (p->mPower!=SLOT_PLAYER_STATE_POWER_GIANT || gCurrentSeqId!=3))return 199;
    // Overlap two pickups in the P1 case. Only the last expiry ends the music.
    if(!member && tick==300 && !party_player(1)->TryRequestAllowedPower(SLOT_PLAYER_STATE_POWER_GIANT))return 206;
    if(!member && tick==1080 && (p->mPower!=1 ||
       party_player(1)->mPower!=SLOT_PLAYER_STATE_POWER_GIANT || gCurrentSeqId!=3))return 207;
    if(tick==(member?1080:1380)){
        nx_log("after mega sequence",gCurrentSeqId);
        if(p->mPower!=1 || GetColorTimer(0) || gCurrentSeqId==3 ||
           gCurrentSeqId!=gRememberedSeqId || IsCurrentSeqSlotEmpty())return 200;
    }
    return 0;
}
extern "C" int nx_spread_probe(unsigned tick,int vertical){
    SlotPlayer *p=party_player(0),*q=party_player(1);
    if(!p || !q || nx_dead)return 186;
    int scale=gViewWidth[0]/256;
    if(!(tick%30))nx_log("spread scale",scale);
    if(tick==210 && scale!=PartyCamera::maxScale)return 187;
    if(tick==210 && !vertical){
        // Check the volume actually handed to the sequence player at both edges.
        for(unsigned i=0;i<2;i++){
            SlotPlayer *v=party_player(i);
            if(!StartSoundId(0x6e,&v->mPos))return 201;
            auto *slot=FindPlayingSeqArcSlot(gSoundSeqArcTable[0x6e][0],gSoundSeqArcTable[0x6e][1]);
            if(!slot)return 202;
            nx_log("spread volume",slot->mUnk_00.mPlayer->mExtVolume);
            if(!slot->mUnk_00.mPlayer->mExtVolume)return 203;
        }
    }
    if(tick>=190 && tick<=220){
        extern int nx_pan[2];
        int left=gViewLeft[0]+nx_pan[0]-(int)nx_margin*scale;
        int right=left+(256+2*(int)nx_margin)*scale;
        if(p->mPos.x<left || q->mPos.x>=right ||
           -q->mPos.y<gViewTop[0] || -p->mPos.y>=gViewTop[0]+gViewHeight[0])return 190;
    }
    if(tick==520 && scale!=4096)return 188;
    int distance=party_clamp(tick<220?(int)tick:440-(int)tick,0,180);
    for(unsigned i=0;i<2;i++){
        SlotPlayer *v=party_player(i);
        v->mInvulnerableTimer=180;
        v->mPos.x=(84+i*(32+(vertical?0:4*distance)))*4096;
        v->mPos.y=(vertical?-464+(int)i*(distance*13/6):-352)*4096;
        v->mVelocity.x=v->mVelocity.y=v->mMoveSpeed=0;
    }
    return 0;
}
extern "C" int nx_camera_probe(unsigned tick){
    SlotPlayer *p=party_player(0),*q=party_player(1);
    if(!p || !q || nx_dead)return 180;
    static int initialY,prevY,prevScale;
    int cy=gViewTop[0]+gViewHeight[0]/2;
    if(!tick)initialY=cy;
    int scale=gViewHeight[0]/192;
    if(!(tick%10)){nx_log("party zoom",scale);nx_log("party center",cy);}
    if(tick && (party_abs(cy-prevY)>9*4096 || party_abs(scale-prevScale)>96))return 181;
    if(tick==60 && (scale<5400 || cy>=initialY-12*4096))return 182;
    if(tick>=165 && (scale!=4096 || party_abs(cy-prevY)>4096))return 183;
    prevY=cy;
    prevScale=scale;
    q->mVelocity.y=0;
    q->mPos.y=p->mPos.y+(tick<65?180*4096:0);
    if(tick==200){
        // Find a real wall above the ground in the first course. Force the
        // trailing player against it and check the other player keeps a life.
        int wall=128;
        while(wall<1024 && !IsSolidOrInsideAnyBounds(wall*4096,p->mPos.y+6*4096))wall+=16;
        if(wall==1024)return 184;
        nx_log("party wall",wall);
        q->mPos.x=(wall-12)*4096;
        q->mContactFlags=0;
        int lives=GetSlotLivesRemaining(0);
        extern int nx_pan[2];
        gViewLeftBeforeShake[0]=(wall+8)*4096-nx_pan[0]+(int)nx_margin*4096;
        party_contacts(q,1);
        if(q->mPos.x>=wall*4096 || nx_dead!=2 || nx_lives[1]!=4 ||
           GetSlotLivesRemaining(0)!=lives)return 185;
    }
    return 0;
}
// Exercise the real contact and camera code on a flat stretch of World 1-1.
extern "C" int nx_party_probe(unsigned frame){
    // Approach the real 1-1 pole from the left so the level spawns it.
    // P2 grabs it normally in a pair and destroys it in a trio.
    if(nx_party==2 || nx_party==3){
        if(frame==3140 && nx_party==3 && !party_player(1)->TryRequestAllowedPower(SLOT_PLAYER_STATE_POWER_GIANT))return 80;
        // Move the camera with the initial teleport, then approach at its
        // tracking speed so the test doesn't crush the trailing players.
        if(frame==3200)gViewLeftBeforeShake[0]=gViewLeft[0]=(3100-128)*4096;
        if(frame>=3200 && frame<3470 && !finish_ticks){
            for(unsigned i=0;i<nx_party;i++){
                SlotPlayer *v=party_player(i);
                if(!v)return 79;
                int x=3100+(frame-3200)*6;
                if(x>4032)x=4032;
                v->mPos.x=(i==1?x:x-42-i*14)*4096;
                v->mPos.y=-400*4096;
                v->mVelocity.x=v->mVelocity.y=0;
            }
        }
        if(frame==3280 && nx_party==3 && party_player(1)->mPower!=SLOT_PLAYER_STATE_POWER_GIANT)return 81;
        if(frame==3470 && (!finish_ticks || nx_leader!=1 || nx_dead))return 77;
        if(frame==3800 && party_player(0))return 78;
        return 0;
    }
    if(nx_party!=4)return 0;
    SlotPlayer *p=party_player(0),*q=party_player(1),*r=party_player(3);
    // In the extended run send P2 through 1-1's underground entrance.
    static int outside;
    if(frame==3200){
        for(unsigned i=0;i<4;i++){
            SlotPlayer *v=party_player(i);
            v->mInvulnerableTimer=360;
            v->mPos.x=(96+20*i)*4096;
        }
        p->SwitchPowerAtOnce(1);
        q->SwitchPowerAtOnce(2);
        outside=gCurrentFlatItemIndex;
        SetFlatItemIndexAndEntryId(0,3);
        SetSlotEntryById(0,0);
        party_enter(q);
        q->StartEntranceOrEndLevel(3);
    }
    if(frame>=3200 && frame<3499){
        if(!passage.ready || passage.owner!=q || gCurrentFlatItemIndex!=outside)return 68;
    }
    if(frame>=3499 && frame<3800)return 0;
    if(frame==3800){
        if(passage.owner || outside==gCurrentFlatItemIndex)return 69;
        nx_log("party powers",p->mPower<<8|q->mPower);
        if(p->mPower!=1 || q->mPower!=2 || party_player(2)->mPower!=0 || r->mPower!=0)return 136;
        for(unsigned i=0;i<4;i++){
            if(!playing(i) || !party_player(i)->mIsVisible ||
               party_abs(party_player(i)->mPos.x-p->mPos.x)>100*4096)return 76;
        }
    }
    if(!p || !q || !r)return 46;
    if(frame==3130){
        int original=GetSlotLivesRemaining(0);
        q->SwitchPowerAtOnce(2);
        if(!party_recover(q,true) || nx_lives[1]!=4 || nx_lives[2]!=5 || nx_lives[3]!=5 ||
           GetSlotLivesRemaining(0)!=original)return 51;
        if(playing(1) || party_rejoin(q,1,true))return 53;
        int base=q->mPos.y,top=base;
        for(int t=0;t<120 && nx_dying[1];t++){
            party_animate_death(q,1);
            if(q->mPos.y>top)top=q->mPos.y;
        }
        if(nx_dying[1] || top<=base || q->mIsVisible)return 61;
        unsigned flags=gCourseEndFlags;
        nx_boss=1;
        party_rejoin(q,1,false);
        if(party_rejoin(q,1,true))return 60;
        nx_boss=0;
        gCourseEndFlags|=0x80000000u;
        party_rejoin(q,1,false);
        if(party_rejoin(q,1,true))return 54;
        gCourseEndFlags=flags;
        party_rejoin(q,1,false);
        if(!party_rejoin(q,1,true) || !playing(1))return 55;
        if(q->mPower || nx_powers[1])return 135;
        nx_lives[3]=1;
        if(!party_recover(r,true))return 56;
        for(int t=0;t<120 && nx_dying[3];t++)party_animate_death(r,3);
        party_rejoin(r,3,false);
        if(party_rejoin(r,3,true))return 57;
        nx_party_end(0);
        if(nx_lives[3])return 58;
        nx_party_end(1);
        if(nx_lives[3]!=4 || nx_lives[1]!=4 || nx_lives[2]!=5)return 59;
        r->mIsVisible=1;
        const ColliderParams &a=p->mCollider.mParams,&b=q->mCollider.mParams;
        int touch=p->mPos.x+a.mOffsetX-b.mOffsetX+a.mHalfWidth+b.mHalfWidth-3*4096;
        q->mPos.x=touch;
        q->mPos.y=p->mPos.y;
        q->mInvulnerableTimer=p->mInvulnerableTimer=0;
        if(!gOverlapFuncs[0](&p->mCollider,&q->mCollider))return 62;
        SlotPlayer::ResolveSlotObjectContact(&p->mCollider,&q->mCollider);
        if(nx_no_contact ? q->mPos.x!=touch : q->mPos.x<=touch)return 47;
        if(!nx_guest_life(q->mPos.x,q->mPos.y) || nx_lives[1]!=5)return 52;
        q->mPos.x=p->mPos.x;
        q->mPos.y=p->mPos.y+a.mOffsetY-b.mOffsetY+a.mHalfHeight+b.mHalfHeight-4096;
        q->mVelocity.y=-4096;
        // Either player can be submerged at the surface. Check both stack orders.
        auto pf=p->mContactFlags,qf=q->mContactFlags;
        int py=p->mPos.y,qy=q->mPos.y,pv=p->mVelocity.y;
        for(int order=0;order<2;order++){
            p->mPos.y=order?qy:py;
            q->mPos.y=order?py:qy;
            for(int wet=1;wet<=3;wet++){
                p->mContactFlags=pf|((wet&1)?SLOT_PLAYER_CONTACT_CENTER_UNDER_SURFACE:0);
                q->mContactFlags=qf|((wet&2)?SLOT_PLAYER_CONTACT_CENTER_UNDER_SURFACE:0);
                p->mVelocity.y=order?-4096:0;
                q->mVelocity.y=order?0:-4096;
                if(!gOverlapFuncs[0](&p->mCollider,&q->mCollider))return 140;
                SlotPlayer::ResolveSlotObjectContact(&p->mCollider,&q->mCollider);
                if(p->mVelocity.y!=(order?-4096:0) || q->mVelocity.y!=(order?0:-4096))return 141;
            }
        }
        p->mContactFlags=pf;q->mContactFlags=qf;
        p->mPos.y=py;q->mPos.y=qy;
        p->mVelocity.y=pv;q->mVelocity.y=-4096;
        if(!gOverlapFuncs[0](&p->mCollider,&q->mCollider))return 63;
        SlotPlayer::ResolveSlotObjectContact(&p->mCollider,&q->mCollider);
        if(nx_no_contact ? q->mVelocity.y!=-4096 : q->mVelocity.y<=0)return 48;
        for(unsigned i=0;i<4;i++)party_player(i)->mInvulnerableTimer=180;
        party_enter(q);
        party_enter(r);
        for(unsigned t=1;t<party_wait;t++)nx_entry_tick();
        if(passage.ticks!=1 || passage.owner!=q || !nx_entry_locked())return 64;
        nx_entry_tick();
        if(passage.ticks)return 65;
        nx_party_finish(3);
        gCourseEndFlags|=0x10;
        for(unsigned t=1;t<party_wait;t++)nx_finish_tick();
        if((gCourseEndFlags&0x10) || nx_leader!=3)return 66;
        nx_finish_tick();
        if(!(gCourseEndFlags&0x10))return 67;
        gCourseEndFlags=flags;
        party_lead(0);
    }
    if(frame>=3140 && frame<3190){
        // Isolate camera separation from the Goomba now in spawn range.
        for(unsigned i=0;i<4;i++)party_player(i)->mInvulnerableTimer=180;
        r->mPos.x=p->mPos.x+340*4096;
        r->mPos.y=p->mPos.y;
        party_contacts(r,3);
        extern int nx_pan[2];
        if(r->mPos.x>gViewLeft[0]+nx_pan[0]+gViewWidth[0]+(int)nx_margin*gZoom[0])return 49;
        if(frame==3189){
            nx_log("party width",gViewWidth[0]);
            if(nx_fixed_zoom ? gViewWidth[0]!=4096*256 :
               (gViewWidth[0]<=5632*256 || gViewWidth[0]>PartyCamera::maxScale*256))return 50;
        }
    }
    return 0;
}
#endif
