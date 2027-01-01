    if((nx_cheats[0] || nx_cheats[1]) && !mPaused && !mOwnerSlot && !gCourseEndFlags){
        if(ACTIVE_CHEAT(LIVES99))SetLivesRemaining(0,99);
        if(ACTIVE_CHEAT(ONE))SetLivesRemaining(0,1);
        if(ACTIVE_CHEAT(FIVE) && GetSlotLivesRemaining(0)<5)SetLivesRemaining(0,5);
        if(ACTIVE_CHEAT(COINS99))SetCoinCount(0,99);
        if(ACTIVE_CHEAT(ZERO))SetCoinCount(0,0);
        if(ACTIVE_CHEAT(BANK) && GetCoinCount(0)<50)SetCoinCount(0,50);
        if(ACTIVE_CHEAT(MAX))SetScore(0,99999900);
        if(ACTIVE_CHEAT(NOSCORE))SetScore(0,0);
        if(ACTIVE_CHEAT(BONUS) && GetScore(0)<99999900)SetScore(0,GetScore(0)+100);
        if(ACTIVE_CHEAT(SHIELD) && mSecondInvulnerableTimer<2)mSecondInvulnerableTimer=2;
        if(ACTIVE_CHEAT(GIANT) && gColorTimers[0]>0 && mPower==3)gColorTimers[0]=600;
        if(ACTIVE_CHEAT(STAR) && gInvincibleTimers[0]>0)gInvincibleTimers[0]=600;
        if(ACTIVE_CHEAT(EMPTY) && GetSlotStoredPower(0))SetSlotPowerAndStartBoxState(0,0);
        if(!GetSlotStoredPower(0)){
            static unsigned nextItem;
            unsigned item=0;
            for(unsigned i=C_MUSH;i<=C_MEGA;i++)
                if(nx_cheats[0]&(1u<<i))item=i-C_MUSH+1;
            if(ACTIVE_CHEAT(MIX))item=nextItem++%5+1;
            if(item)SetSlotPowerAndStartBoxState(0,item);
        }
        if(!(mActionFlags&PLAYER_FLAG_CONTROL_LOCKED)){
            if((mPressedBits&0x200) && !mPowerChangeTimer && mPower!=SLOT_PLAYER_STATE_POWER_GIANT){
                if(ACTIVE_CHEAT(SMALL_L))TryRequestPower(0);
                if(ACTIVE_CHEAT(SUPER_L))TryRequestPower(1);
                if(ACTIVE_CHEAT(FIRE_L))TryRequestPower(SLOT_PLAYER_STATE_POWER_PROJECTILE);
                if(ACTIVE_CHEAT(MEGA_L))TryRequestAllowedPower(SLOT_PLAYER_STATE_POWER_GIANT);
                if(ACTIVE_CHEAT(MINI_L))TryRequestPower(SLOT_PLAYER_STATE_POWER_TINY);
                if(ACTIVE_CHEAT(SHELL_L))TryRequestPower(SLOT_PLAYER_STATE_POWER_BLUE_SHELL);
                if(ACTIVE_CHEAT(CYCLE_L)){
                    static const unsigned next[]={1,2,5,0,0,4};
                    if((unsigned)mPower<6)TryRequestPower(next[mPower]);
                }
                if(ACTIVE_CHEAT(STAR_L))StartInvincibleTimer(600);
            }
            if(mPressedBits&0x100){
                if(ACTIVE_CHEAT(ROCKET_R))mVelocity.y=0x5000;
                if(ACTIVE_CHEAT(REVERSE_R)){
                    mMoveSpeed=-mMoveSpeed;
                    mVelocity.x=-mVelocity.x;
                }
                if(ACTIVE_CHEAT(TIME_R) && gTimeRemaining>0 && gTimeRemaining<999*4096)
                    gTimeRemaining=gTimeRemaining>969*4096?999*4096:gTimeRemaining+30*4096;
                if(ACTIVE_CHEAT(COIN_R)){
                    unsigned coins=GetCoinCount(0);
                    SetCoinCount(0,coins>89?99:coins+10);
                }
            }
            if(mDownBits&0x100){
                if(ACTIVE_CHEAT(STOP_R))mMoveSpeed=mVelocity.x=0;
                if(ACTIVE_CHEAT(GLIDE_R) && mVelocity.y<-0x600)mVelocity.y=-0x600;
            }
            if(ACTIVE_CHEAT(HIGH) && mVelocity.y>0 && IsJumpKeyPressed())mVelocity.y=0x5000;
            if(ACTIVE_CHEAT(AIR) && IsJumpKeyPressed())mVelocity.y=0x3800;
            if(ACTIVE_CHEAT(JET) && IsJumpKeyDown())mVelocity.y=0x2800;
            if(ACTIVE_CHEAT(SHORT) && mVelocity.y>0x1800)mVelocity.y=0x1800;
            if(ACTIVE_CHEAT(FLOAT) && mVelocity.y<-0x800)mVelocity.y=-0x800;
            if(ACTIVE_CHEAT(HEAVY) && mVelocity.y<0 && mVelocity.y>-0x5000)mVelocity.y-=0x500;
            if(ACTIVE_CHEAT(HOVER) && (mDownBits&64) && mVelocity.y<0)mVelocity.y=0;
            if(ACTIVE_CHEAT(DIVE) && (mDownBits&128) && mVelocity.y<0)mVelocity.y=-0x5000;
            if(ACTIVE_CHEAT(DASH) && IsRunKeyDown() && (mDownBits&48))mMoveSpeed=(mDownBits&16)?0x4800:-0x4800;
            if(ACTIVE_CHEAT(WALK)){
                if(mMoveSpeed>0x1000)mMoveSpeed=0x1000;
                if(mMoveSpeed<-0x1000)mMoveSpeed=-0x1000;
            }
            if(ACTIVE_CHEAT(BRAKE) && !(mDownBits&48))mMoveSpeed=mVelocity.x=0;
            if(ACTIVE_CHEAT(ICE) && !(mDownBits&48) && mMoveSpeed)mMoveSpeed=mMoveSpeed>0?0x2000:-0x2000;
            if(ACTIVE_CHEAT(WALL))mWallJumpLeftTimer=mWallJumpRightTimer=3;
            if(ACTIVE_CHEAT(CHAIN))mJumpChainTimer=30;
            if(ACTIVE_CHEAT(REPEAT))mWallJumpRepeatTimer=0;
        }
    }
