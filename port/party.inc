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
extern "C" void nx_party_end(unsigned flags){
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
    for(unsigned i=0;i<nx_party;i++){
        if(i==index || !playing(i))continue;
        SlotPlayer *other=party_player(i);
        if(other->mPaused || other->mKind==SLOT_PLAYER_KIND_DEATH)continue;
        int dx=player->mPos.x-other->mPos.x;
        int dy=player->mPos.y-other->mPos.y;
        if(party_abs(dx)>=13*4096)continue;
        int height=other->mPower==0?17:28;
        int own=player->mPower==0?17:28;
        if(dy>height*4096 || dy< -own*4096)continue;
        if(dy>=(height-7)*4096 && player->mVelocity.y<0){
            player->mPos.y=other->mPos.y+height*4096;
            player->mVelocity.y=player->IsJumpKeyDown()?0x5600:0x3800;
            player->mNoGravityTimer=3;
        }else if(dy<(height-7)*4096 && dy> -(own-7)*4096){
            int dir=dx? (dx>0?1:-1) : (index>i?1:-1);
            int push=party_clamp((13*4096-party_abs(dx))/2,0,2*4096);
            player->mPos.x+=dir*push;
            if(player->mMoveSpeed*dir<0)player->mMoveSpeed/=2;
        }
    }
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
    if(nx_party!=4)return 0;
    SlotPlayer *p=party_player(0),*q=party_player(1),*r=party_player(3);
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
        q->mPos.x=p->mPos.x+9*4096;
        q->mPos.y=p->mPos.y;
        party_contacts(q,1);
        if(q->mPos.x<=p->mPos.x+9*4096)return 47;
        if(!nx_guest_life(q->mPos.x,q->mPos.y) || nx_lives[1]!=5)return 52;
        q->mPos.x=p->mPos.x;
        q->mPos.y=p->mPos.y+15*4096;
        q->mVelocity.y=-4096;
        party_contacts(q,1);
        if(q->mVelocity.y<=0)return 48;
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
