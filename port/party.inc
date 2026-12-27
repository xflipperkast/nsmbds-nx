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
    return party_player(i) && !(nx_dead&(1u<<i)) && party_player(i)->mIsVisible;
}
static unsigned party_lives(unsigned i){return i?nx_lives[i]:GetSlotLivesRemaining(0);}
static const unsigned party_wait=5*60;
static struct PartyPassage {
    SlotPlayer *owner;
    unsigned ticks;
    bool ready;
} passage;
static unsigned finish_ticks;
static void party_lead(unsigned index){
    nx_leader=index;
    gObjectBySlot[0]=party_player(index);
}
static void party_enter(SlotPlayer *player){
    if(passage.owner || finish_ticks)return;
    passage.owner=player;
    passage.ticks=party_wait;
    party_lead((player->mCreationParam>>8)&3);
}
extern "C" int nx_entry_locked(){
    return nx_party && (passage.owner || finish_ticks);
}
extern "C" void nx_entry_tick(){
    if(!nx_party || !passage.ticks || --passage.ticks)return;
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
extern "C" int nx_party_focus(int focus,int *scale){
    if(!nx_party || !playing(nx_leader))return focus;
    int left=focus,right=focus;
    for(unsigned i=0;i<nx_party;i++)if(playing(i)){
        int x=party_player(i)->mPos.x;
        if(x<left)left=x;
        if(x>right)right=x;
    }
    // Reserve room on each side so we start pulling back before a player
    // touches the edge. Once fully zoomed out, the leader can push the view.
    int width=256+2*(int)nx_margin;
    int target=party_clamp((right-left+112*4096)/width,4096,5120);
    if(*scale>=4096 && *scale<=5120)
        *scale+=party_clamp(target-*scale,-24,48);
    int radius=width*(*scale)/2-36*4096;
    if(right-left<=radius*2)return party_clamp(focus,right-radius,left+radius);
    return party_clamp(focus,left+radius,right-radius);
}

static void party_contacts(SlotPlayer *player,unsigned index){
    if(!playing(index) || player->mPaused || player->mKind==SLOT_PLAYER_KIND_DEATH ||
       (player->mActionFlags&(PLAYER_FLAG_HIDDEN|PLAYER_FLAG_DRIVEN_POS_X_AND_ANGLE)))return;
    // Pin the character to the moving edge, retaining vertical physics.
    if(gViewWidth[0]>0){
        int pad=(int)nx_margin*gZoom[0]-9*4096;
        int lo=gViewLeft[0]-pad,hi=gViewLeft[0]+gViewWidth[0]+pad;
        if(player->mPos.x<lo || player->mPos.x>hi){
            int x=party_clamp(player->mPos.x,lo,hi);
            if((x>player->mPos.x)==(player->mMoveSpeed<0))player->mMoveSpeed=0;
            player->mPos.x=x;
        }
    }
    player->ClampPosXToBounds();
}
#ifndef __aarch64__
// Exercise the real contact and camera code on a flat stretch of World 1-1.
extern "C" int nx_party_probe(unsigned frame){
    // Approach the real 1-1 pole from the left so the level spawns it.
    // P2 grabs it normally in a pair and destroys it in a trio.
    if(nx_party==2 || nx_party==3){
        if(frame==3140 && nx_party==3 && !party_player(1)->TryRequestAllowedPower(SLOT_PLAYER_STATE_POWER_GIANT))return 80;
        if(frame>=3200 && frame<3470 && !finish_ticks){
            for(unsigned i=0;i<nx_party;i++){
                SlotPlayer *v=party_player(i);
                if(!v)return 79;
                int x=3100+(frame-3200)*10;
                if(x>4032)x=4032;
                v->mPos.x=(i==1?x:x-42-i*14)*4096;
                v->mPos.y=-400*4096;
                v->mVelocity.x=v->mVelocity.y=0;
            }
        }
        if(frame==3280 && nx_party==3 && party_player(1)->mPower!=SLOT_PLAYER_STATE_POWER_GIANT)return 81;
        if(frame==3470 && (!finish_ticks || nx_leader!=1))return 77;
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
        for(unsigned i=0;i<4;i++){
            if(!playing(i) || party_abs(party_player(i)->mPos.x-p->mPos.x)>100*4096)return 76;
        }
    }
    if(!p || !q || !r)return 46;
    if(frame==3130){
        int original=GetSlotLivesRemaining(0);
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
        if(q->mPos.x<=touch)return 47;
        if(!nx_guest_life(q->mPos.x,q->mPos.y) || nx_lives[1]!=5)return 52;
        q->mPos.x=p->mPos.x;
        q->mPos.y=p->mPos.y+a.mOffsetY-b.mOffsetY+a.mHalfHeight+b.mHalfHeight-4096;
        q->mVelocity.y=-4096;
        if(!gOverlapFuncs[0](&p->mCollider,&q->mCollider))return 63;
        SlotPlayer::ResolveSlotObjectContact(&p->mCollider,&q->mCollider);
        if(q->mVelocity.y<=0)return 48;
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
        r->mPos.x=p->mPos.x+340*4096;
        r->mPos.y=p->mPos.y;
        party_contacts(r,3);
        if(r->mPos.x>gViewLeft[0]+gViewWidth[0]+(int)nx_margin*gZoom[0])return 49;
        if(frame==3189 && gZoom[0]!=5120)return 50;
    }
    return 0;
}
#endif
