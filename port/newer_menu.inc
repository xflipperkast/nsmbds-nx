// Compiled into TitleMenu::AdvanceOnExecute in the native build.
// Keep slot I/O and the map transition, bypass the original menu handlers.
if(nx_newer){
    RefreshTouchState();
    unsigned keys=gParticipantInputBits[gOwnParticipantInputIndex].mPressedBits;
    bool touched=gTouchDown[0] && gTouchChanged[0];
    if(mCreationParam==1){
        unsigned t=++nx_opening;
        mTitleSequence.mChildrenHidden=0;
        mTitleSequence.mSkipUpdate=1;
        if(t==1)nx_ui(7,0);
        if(t==5)StartSoundId(SE_EMY_KPJR_LAUGH,NULL);
        if(t==120)StartSoundId(SE_VOC_MA_OTOTO,NULL);
        if(t==140)StartSoundId(SE_VOC_MA_WOOO,NULL);
        if(t==262)StartSoundId(SE_OBJ_COIN_SUBSTANT,NULL);
        nx_story_frame(t);
        if(t==790 || (t>260 && (keys&8)))RequestObjectAndFadeOut(9,0);
        return 1;
    }
    mTitleSequence.Update();
    if(mState==TITLE_MENU_STATE_SLOT_PAIR || mState==TITLE_MENU_STATE_SINGLE_SLOT){
        if(mState==TITLE_MENU_STATE_SLOT_PAIR)AdvanceSlotPair();
        else AdvanceSingleSlot();
        if(mState!=TITLE_MENU_STATE_SLOT_LIST)return 1;
        mSlotListSelected=0;
        mStepTimer=0;
        RefreshSlotInfos();
    }
    if(mState==0){
        nx_runners=1;
        nx_title_frame(gSaveCache.mWorldIndex&7);
        if(!nx_title_can_enter() || (!(keys&9) && !touched))return 1;
        nx_runners=0;
        mState=1;
        mStepTimer=0;
        mSlotListSelected=0;
        RefreshSlotInfos();
        StartSoundId(SE_SYS_DECIDE,NULL);
        nx_file_music=1;
        StartSeqUnlessCurrent(BGM_SELECT,1);
    }else if(mStepTimer){
        if(!--mStepTimer)AdvanceSlotListOpenSelected();
        return 1;
    }else{
        unsigned before=mSlotListSelected;
        bool confirm=keys&1;
        if(keys&2){
            StartSoundId(SE_SYS_BACK,NULL);
            mState=0;
            nx_file_music=0;
            StartSeqUnlessCurrent(BGM_SELECT,1);
            nx_title_frame(gSaveCache.mWorldIndex&7);
            return 1;
        }
        bool erase=(keys&1024) || (touched && gTouchY[0]>=160 && gTouchX[0]<96);
        bool copy=(keys&2048) || (touched && gTouchY[0]>=160 && gTouchX[0]>=160);
        if(erase || copy){
            if(!IsAnySlotInUse()){
                StartSoundId(SE_SYS_WARNING,NULL);
                return 1;
            }
            StartSoundId(SE_SYS_DECIDE,NULL);
            LoadMenuSelectSubScreenFiles();
            ClearRecordArrays();
            mState=erase?TITLE_MENU_STATE_SINGLE_SLOT:TITLE_MENU_STATE_SLOT_PAIR;
            mStep=0;
            nx_ui(0,0);
            return 1;
        }
        if(keys&0x90)mSlotListSelected=(before+1)%3;
        else if(keys&0x60)mSlotListSelected=(before+2)%3;
        if(touched){
            for(int i=0;i<3;i++){
                if((unsigned)(gTouchX[0]-12-76*i)<80 && (unsigned)(gTouchY[0]-6-54*(i&1))<80){
                    mSlotListSelected=i;
                    confirm=before==(unsigned)i;
                }
            }
        }
        if(mSlotListSelected!=before)StartSoundId(SE_SYS_CURSOR,NULL);
        else if(confirm){
            StartSoundId(SE_SYS_FILE_SELECTED,NULL);
            StartSoundId(SE_SYS_DECIDE,NULL);
            StopSeqAndClearRequest(30);
            mStepTimer=30;
            mIsBackEntry=0;
            gCharacterIndex=(nx_keys&0x300)==0x300;
            SetSoundCharacterIndex(gCharacterIndex);
        }
    }
    unsigned key=mSlotListSelected;
    for(int i=0;i<3;i++)if(mSlotInfos[i].mStatusBits&SLOT_SUMMARY_FLAG_WRITTEN)
        key|=((mSlotInfos[i].mWorldIndex&7)+1)<<(4+4*i);
    nx_file_frame(key);
    return 1;
}
