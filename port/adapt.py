"""Translate platform entry points in the generated tree. Keep game logic in decomp."""
import re
from pathlib import Path

hooks = dict.fromkeys('''
InitTickAlarmThreadThenSetHandler InitTouchAndClearSourcePointers UpdateSleep PM_Init OS_InitTick
OS_InitIrqTable OS_WakeupThread OS_UnlockMutex OS_LockMutex MI_StopDma MI_WaitDma
CARD_Init CARD_LockBackup CARD_UnlockBackup InitConnectionState AdvanceConnection
WriteOwnRecordAndExchangeBytes InitPXI PXI_Init CreateCaptureThreadAndStartEffect
G3X_ClearFifo NNS_SndCaptureCreateThread NNS_SndCaptureStopOutputEffect
'''.split(),'')
hooks.update({
    'GetHeapBlockSizeWrapper':'',
    'SetCaptureOutputEffectUnguarded':'',
    'NNS_SndCaptureStartOutputEffect':'return 0;',
    'StopDmaSendPxiThenWaitForReset':'''extern void nx_restart(unsigned);
    nx_restart(a);''',
    'PXI_SendWordByFifo':'''extern unsigned host(unsigned,unsigned,unsigned,unsigned);
    if(fifotag!=7)return -1;
    if(data)host(7,data,0,0);
    return 0;''',
    'StartThreadOrRunDirectly':'threadFunction(threadArgument); return 1;',
    'UpdateTouchRecords':'''SetTouchRecordFromBytes(0,nx_touch>>16,nx_touch>>8,nx_touch);
    gTouchRecordIndex=0;''',
    'InitOsCardCallbackAndMainHeap':'gHeapOptionFlags=1; nx_heap();',
    'FSi_InitRom':'''u32 *h=(u32*)nx_rom;
    FS_InitArchive(&fsi_arc_rom);
    FS_RegisterArchiveName(&fsi_arc_rom,gRomArchiveLabel,3);
    FS_LoadArchive(&fsi_arc_rom,nx_rom,h[18],h[19],h[16],h[17],0,0);''',
    'FS_LoadOverlayInfo':'''u32 *h=(u32*)nx_rom; if(index>=h[21]/32)return 0;
    nx_copy(nx_rom+h[20]+32*index,info,32); return 1;''',
    'FS_LoadOverlay':'return 1;',
    'FS_UnloadOverlay':'return 1;',
    'CARD_GetBackupTotalSize':'return 8192;',
    'CARD_IdentifyBackup':'return 1;',
    'CARDi_RequestStreamCommand':'return nx_save(src,dst,len,reqType);',
    'OS_SetIrqFunction':'if(intrBit&1) nx_irq=function;',
    'OS_GetTick':'return nx_ticks;',
    'OS_GetTickLo':'return (unsigned)nx_ticks;',
    'OS_TryLockMutex':'return 1;',
    'OS_SleepThread':'nx_frame();',
    'GetParticipantDownBits':'extern unsigned nx_second; return participantIndex==0 ? nx_keys : participantIndex==1 ? nx_second : 0;',
    'ConnectionMB_IsMultiBootChild':'return 0;',
    'MI_DmaFill32':'nx_fill(data,dest,size);',
    'MI_DmaFill32Async':'nx_fill(data,dest,size); if(callback)callback(arg);',
    'MI_DmaCopy32':'nx_copy(src,dest,size);',
    'MI_DmaCopy16':'nx_copy(src,dest,size);',
    'MI_DmaCopy32Async':'nx_copy(src,dest,size); if(callback)callback(arg);',
    'MI_SendGXCommandAsync':'nx_fifo(src,commandLength); if(callback)callback(arg);',
    'MI_SendGXCommandAsyncFast':'nx_fifo(src,commandLength); if(callback)callback(arg);',
})
pattern = re.compile(r'^((?:void|u32|s32|u64|BOOL|u8|u16) ('+'|'.join(hooks)+r')\([^;{}]*\) \{).*?^}',re.M|re.S)
prefix = '''
#ifdef __cplusplus
extern "C" {
#endif
extern unsigned char *nx_rom;
extern unsigned nx_keys;
extern unsigned nx_touch;
void nx_gx(unsigned,unsigned);
unsigned long long nx_div(int);
unsigned nx_sqrt(void);
extern unsigned long long nx_ticks;
extern void (*nx_irq)(unsigned);
void nx_frame(void);
void nx_heap(void);
void nx_fifo(const void *,unsigned);
void nx_copy(const void *,void *,unsigned);
void nx_fill(unsigned,void *,unsigned);
int nx_save(unsigned,unsigned,unsigned,unsigned);
void nx_log(const char*,unsigned);
#ifdef __cplusplus
}
#endif
'''
def adapt(p,s):
    from adventure import adventure
    s=adventure(p,s)
    # Newer's D01_1 alone spans 132 tile pages. The indices are bytes,
    # but the original globals and cleanup loops only cover 128 pages.
    if p.name in ('tile_contact_find.h','tile_map_view_ov000.cpp','tile_map_view_display_layers.cpp'):
        s=s.replace('gTilePages[128]','gTilePages[256]').replace('gAttributePages[128]','gAttributePages[256]')
        s=s.replace('i < 0x80; i++) {\n        gTilePages[i]', 'i < 256; i++) {\n        gTilePages[i]')
        s=s.replace('i < 128; i++) {\n        if (gTilePages[i]', 'i < 256; i++) {\n        if (gTilePages[i]')
        # A course can opt into a cycle for only one of its backgrounds.
        s=s.replace('    if (mFirstPaletteFrames >= 16) {','    if (gFirstPaletteTable && mFirstPaletteFrames >= 16) {')
        s=s.replace('    if (mSecondPaletteFrames < 8) {','    if (!gSecondPaletteTable || mSecondPaletteFrames < 8) {')
        s=s.replace('void TileMapView::CycleFourBgPalettes() {','void TileMapView::CycleFourBgPalettes() {\n    if(!gPaletteCycleTable)return;')
    if p.name in ('title_menu.cpp','course_intro_screen.cpp','course_scene.cpp','slot_players.cpp',
                  'slot_player.cpp','slot_player_state.cpp','tile_map_view_display_layers.cpp'):
        s='''extern "C" unsigned nx_demo,nx_title_input,nx_title_time,nx_title_world,nx_title_confirm;
extern "C" void nx_title_transition();
extern "C" void nx_title_reset(),nx_title_frame(unsigned);
'''+s
    if p.name=='frame_counter.cpp' and 's32 FillSubgroupTableAndFindRemembered(' in s:
        # A title course always uses the explicit area and entrance. Never
        # substitute a checkpoint from the currently selected save.
        s='extern "C" unsigned nx_demo;\n'+s.replace('if (IsRememberedCourseCurrent()) {','if (!nx_demo && IsRememberedCourseCurrent()) {')
    if p.name=='frame_counter.cpp' and 'BOOL TryLoadCourseTables(' in s:
        a='    if (flatIndex < 185 && gCourseTableFileIds[flatIndex] != FILE_TABLE_ENTRY_END_FILE_ID) {'
        assert a in s
        s='extern "C" unsigned nx_custom,nx_level[];\nextern "C" void nx_load_area(unsigned);\n'+s.replace(a,'''    if(nx_custom && (unsigned)flatIndex<3){nx_load_area(flatIndex);courseFileData=(CourseFileTableEntry*)nx_level;}
    else '''+a)
    if str(p)=='src/main/course_entries.cpp':
        a='u32 StopSeqAndRequestEntryFadeOut(void) {'
        s='extern "C" unsigned nx_custom,nx_warp;\n'+s.replace(a,a+'\n    if(nx_custom)nx_warp=1;')
    if str(p)=='src/ov000/reactive_object.cpp':
        # Newer's shell block gives Small/Mini a mushroom and other
        # forms the Hammer Suit (the native shell power slot).
        a='    originalTileCode = tileCode;'
        assert s.count(a)==1
        s='extern "C" unsigned nx_newer;\n'+s.replace(a,a+'''
    // Underside hits retain only six bits. Check the tile itself so
    // unrelated blocks with the same low bits keep their original reward.
    const bool hammerBlock=nx_newer && !tableKind && (tileCode&63)==0x35 &&
                           GetTileValueAtFixedPos(posX,posY)==0x50435;
    if(hammerBlock)originalTileCode=tileCode=0;''')
        a='    tilePos.x = posX;'
        assert s.count(a)==1
        s=s.replace(a,'''    if(hammerBlock && slotObject->mPower!=0 && slotObject->mPower!=SLOT_PLAYER_STATE_POWER_TINY)
        tileCode=11;
'''+a)
        a='    createdObject = CreateWithStartValuesAs<BumpingBlock>(PROCESS_KIND_CONTENT_BLOCK,'
        assert s.count(a)==1
        s='extern "C" unsigned nx_custom;\nextern "C" int nx_block(int,int,int);\n'+s.replace(a,'    tileCode=nx_block(posX,posY,tileCode);\n    if(nx_custom && tileCode==4)tableKind=1;\n'+a)
    if p.name=='slot_player.cpp':
        a='void SlotPlayer::RemoveLifeAndStartAction() {'
        s='extern "C" unsigned nx_lost,nx_custom;\n'+s.replace(a,a+'\n    if(nx_custom)nx_lost=1;')
    if p.name=='rect_records.cpp' and 'u32 TryLoadIndexedFile(' in s:
        a='u32 TryLoadIndexedFile(u32 index, void *destination) {'
        s='extern "C" unsigned nx_custom,nx_terrain[];\n'+s.replace(a,a+'''
    if(nx_custom && index<3){
        for(int i=0;i<4096;i++)((unsigned*)destination)[i]=nx_terrain[i];
        return 1;
    }''')
    if p.name=='slot_players.cpp':
        s=s.replace('!nx_party && GetSlotCount() == 1','!nx_demo && !nx_party && GetSlotCount() == 1')
        a='void CreateSlotObject(u32 slotIndex, u32 character, u32 paramUpperBits, Vector *position, Rotation *rotation) {'
        s=s.replace(a,a+'''
    if(nx_demo==1 && slotIndex==0){
        Vector second=*position;
        second.x-=64*4096;
        CreateWithStartValues(gSlotPlayerObjectIds[1],(paramUpperBits&~255u)|16,&second,rotation,NULL,NULL);
    }''')
    if p.name=='slot_player_state.cpp':
        a='void SlotPlayerState::RefreshInputBits() {'
        s=s.replace(a,a+'''
    if(nx_demo==1){
        unsigned t=nx_title_time;
        unsigned keys=t>=21 && t<46 ? 17 : t>=60 ? 16 : 0;
        mPressedBits=keys&~mDownBits;
        mDownBits=keys;
        return;
    }''')
    if p.name=='character_model.cpp' and 'gPartTexPlttBaseOffsets[paletteRow]' in s:
        # Newer ov011 0212e534 gives both head materials a third palette.
        s='extern "C" unsigned nx_newer;\n'+s.replace('gPartTexPlttBaseOffsets[paletteRow]',
            '(nx_newer && paletteRow==2 ? 0x40 : gPartTexPlttBaseOffsets[paletteRow])')
    if p.name=='slot_player.cpp':
        s=s.replace('mPaletteRow = powerRow->mPaletteRow;', 'mPaletteRow = nx_newer && mPower==5 ? 2 : powerRow->mPaletteRow;')
        s=s.replace('mPaletteRow = gPowerTable[mPower].mPaletteRow;', 'mPaletteRow = nx_newer && mPower==5 ? 2 : gPowerTable[mPower].mPaletteRow;')
        s='extern "C" unsigned nx_newer;\n'+s
        s=s.replace('if (absoluteSpeed >= 0x2c00) {','if (!nx_newer && absoluteSpeed >= 0x2c00) {')
        a='BOOL SlotPlayer::TryStartAddProjectile() {'
        s=s.replace(a,'bool nx_throw_hammer(SlotPlayer*,int,int,bool);\n'+a+'''
    if(nx_newer && mPower==SLOT_PLAYER_STATE_POWER_BLUE_SHELL){
        if(mActionsBlocked || mLinkedObject || IsDownKeyDownWrapper() || !IsProjectileKeyPressed() ||
           IsCurrentFuncEqualForTryStart(this,HandlerForGroup1(HANDLER_ADVANCE_ADD_PROJECTILE)))return FALSE;
        if(!nx_throw_hammer(this,mFacing&1,mMoveSpeed,IsUpKeyDown()!=0))return FALSE;
        SetCurrentFunc(HandlerForGroup1(HANDLER_ADVANCE_ADD_PROJECTILE),0);
        return TRUE;
    }''')
        a='BOOL SlotPlayer::AdvanceAddProjectile(s32 unusedArgument) {'
        s=s.replace(a,a+'''
    bool hammer=nx_newer && mPower==SLOT_PLAYER_STATE_POWER_BLUE_SHELL;''')
        s=s.replace('StartAnm(PLAYER_ANIMATION_FIRE_AT, 0, 0, 0x1000, 0);',
                    'StartAnm(PLAYER_ANIMATION_FIRE_AT, hammer, 0, hammer?0x1300:0x1000, 0);')
        s=s.replace('StartSoundStacked(0x168, &mPos);\n                AddSlotProjectile(mOwnerSlot, &projectilePosition, direction);',
                    'if(!hammer){StartSoundStacked(0x168,&mPos); AddSlotProjectile(mOwnerSlot,&projectilePosition,direction);}')
        # The title camera moves at a scripted 2 px/tick. Keep a steady
        # stride instead of multiplying the simulated ground speed by 2.5.
        a='        } else if (absoluteSpeed <= mPowerRecord->mNoRunSpeed) {\n            if (mAnimationIndex != PLAYER_ANIMATION_RUN) {'
        assert s.count(a)==1
        s=s.replace(a,a.replace('            if (mAnimationIndex', '            if(nx_demo==1)animationSpeed=0x2000;\n            if (mAnimationIndex'))
        a='    mPathProgressTracker.RefreshSlotProgress();'
        s=s.replace(a,'''    if(nx_demo==1){
        unsigned t=nx_title_time;
        int x=t<21?64:t<48?64+(t-21)*7/2:156;
        if(t>60)x+=2*(t-60);
        mPos.x=(x-((mCreationParam&16)?64:0))*4096;
        mFacing=0;
        mRotation.mAngleY=0x3000;
    }
'''+a)
    if p.name=='course_camera.cpp':
        # Move the orthographic camera and world OAM together. Keep the
        # original view for physics, events, and the goal's follow camera.
        s='extern "C" int nx_pan[2];\n'+s
        s=s.replace('gCurrentViewLeft = gViewLeft[gCurrentSlot];',
                    'gCurrentViewLeft = gViewLeft[gCurrentSlot]+nx_pan[gCurrentSlot];')
        s=s.replace('s32 viewLeft = gViewLeft[slot];','s32 viewLeft = gViewLeft[slot]+nx_pan[slot];')
    if p.name=='tile_map_view_display_layers.cpp':
        a='            RefreshViewCenter(&viewCenter, i);'
        s=s.replace(a,'''            // Compensate for the course camera's 32-pixel lead.
            if(nx_demo==1)viewCenter.x=(96+(nx_title_time>60?2*(nx_title_time-60):0))*4096;
'''+a)
    if str(p)=='src/main/main_oam_entries.cpp':
        # Object attributes only hold nine X bits. Retain the actual signed
        # position through both priority lists until the GPU takes a snapshot.
        s='''extern "C" unsigned nx_margin;
extern "C" short nx_sprite_x[128];
static short nx_pool_x[128];
static bool nx_sprite_visible(int x,int width,unsigned options){
    if(!(options&0x80) || !nx_margin)return x>=-width && x<256;
    int margin=nx_margin;
    return x+width > -margin && x < 256+margin;
}
'''+s
        s=s.replace('gMainOamRecords[destIndex].mPositionAndFlags =',
                    'nx_sprite_x[destIndex] = nx_pool_x[sourceIndex];\n            gMainOamRecords[destIndex].mPositionAndFlags =')
        s=re.sub(r'^( +)gMainEntryPool\[(gMain\w+NextIndex)\] = (\w+);',
                 r'\1nx_pool_x[\2] = x;\n\g<0>',s,flags=re.M)
        # Bit 7 is internal to the scrolled path. Menu and counter sprites
        # must retain their original bounds, even over a widescreen level.
        start=s.index('void AddMainOamEntriesScrolled(')
        end=s.index('\n}',start)
        draw=s[start:end]
        split=draw.index('    CopyBoundsRect(')
        draw=draw[:split]+'''    if(nx_margin)optionBits|=0x80;
    auto emit = [&](s32 anchorColumn) {
'''+draw[split:]+'''
    };
    emit(anchorColumn);
    // A wrapping course can be narrower than the split view. Render
    // the same sprite on the opposite edge when that copy is visible.
    if(nx_margin && gWrapLevel==2 && !(optionBits & 2)){
        int period=((s64)(gWrapMask+1)*gInverseZoomX+0x800000)>>24;
        int span=(int)nx_margin+128;
        if(period>0 && anchorColumn-period>=-span)emit(anchorColumn-period);
        if(period>0 && anchorColumn+period<256+span)emit(anchorColumn+period);
    }'''
        s=s[:start]+draw+s[end:]
        for width,flags in [('gEntrySizes[sizeIndex].mWidth','optionBits'),
                            ('entryWidth','optionBits'),('width * 2','singleEntryBits')]:
            clip='if (x >= -'+width+' && x < 256'
            assert s.count(clip)==1
            s=s.replace(clip,'if (nx_sprite_visible(x,'+width+','+flags+')')
    if p.name=='file_loading.cpp':
        # A fade may start and finish on different camera ticks. The single
        # DISPCNT register must follow the visible slot, not the last death.
        s='extern "C" unsigned nx_match,nx_course;\n'+s
        end=s.index('\n}',s.index('void ScreenTransition::UpdateTransition() {'))
        s=s[:end]+'''
    if(nx_match==1 && nx_course && mMode==SCREEN_TRANSITION_MODE_DRAWN_MODEL){
        u8 flags=mLevelFlags[currentSlot];
        if(mScreenFlags[currentSlot] & SCREEN_TRANSITION_FLAG_MAIN_SCREEN){
            if(flags & 0x40){
                reg_GX_DISPCNT &= ~0x1f00;
            }else if((reg_GX_DISPCNT & 0x1f00)==0 && !(flags & 4)){
                reg_GX_DISPCNT |= gDispcntLayerBits << 8;
                G2x_SetBlendAlpha_(&reg_G2_BLDCNT,gFadeInBlendPlane1,gFadeInBlendPlane2,
                                   gFadeInBlendEv1,gFadeInBlendEv2);
            }
        }
        if(!flags && (mScreenFlags[currentSlot] & SCREEN_TRANSITION_FLAG_SUB_SCREEN))
            G2x_SetBlendBrightness_(&reg_G2S_DB_BLDCNT,63,0);
    }'''+s[end:]
    if p.name=='system_init_and_sleep.cpp':
        # host(1) snapshots geometry, tile scroll and sprites at the IRQ wait.
        # Commit every course camera before that snapshot. Otherwise terrain
        # and sprites trail the submitted geometry by one tick while scrolling.
        s='extern "C" unsigned nx_course;\n'+s
        wait='        SuspendUntilIrqCountThenCallback();'
        commit='WriteBgScrollThenBuildAndUploadOam();'
        anchor='        WriteOwnRecordAndExchangeBytes();\n'+wait
        assert s.count(anchor)==1 and s.count(commit)==1
        s=s.replace(commit,'if(!courseFrame)'+commit)
        s=s.replace(anchor,anchor[:-len(wait)]+'''        const bool courseFrame=nx_course!=0;
        if(courseFrame)WriteBgScrollThenBuildAndUploadOam();
'''+wait)
    if str(p)=='src/ov052/settings_screen.cpp':
        s='extern "C" unsigned nx_match;\n'+s
        # Native matches skip the DS multiboot handshake. Player one
        # still owns the original arrows, OK button and course Back button.
        s=s.replace('IsMultiBootParentActive()', '(nx_match ? gOwnParticipantIndex==0 : IsMultiBootParentActive())')
        s=s.replace('gLivesLevel = 2;\n            gManualSelection', 'gLivesLevel = nx_match==1 ? 0 : 2;\n            gManualSelection',1)
    if str(p)=='src/ov010/slot_player.cpp':
        # Both views share the local participant's win/lose sprite set.
        # The currently rendered camera can change on the deciding tick.
        s='extern "C" unsigned nx_match;\n'+s
        begin=s.index('BOOL SlotPlayer::AdvanceBlockedThenCreateRoundBanner(')
        s=s[:begin]+s[begin:].replace('if (mOwnerSlot == gCurrentSlot)',
            'if (mOwnerSlot == (nx_match==1 ? 0 : gCurrentSlot))',1)
    if p.name=='file_archive_access.cpp':
        s='extern "C" unsigned nx_match;\n'+s
        s=s.replace('u32 GetParticipantCount(void) {','u32 GetParticipantCount(void) { if(nx_match)return 2;')
    if p.name=='tile_map_view_display_layers.cpp':
        s='extern "C" void nx_marker(int,int); extern "C" int nx_pan[2];\n'+s
        s='extern "C" unsigned nx_match,nx_margin,nx_party;\n'+s.replace('gOwnParticipantIndex','gCurrentSlot')
        # Refill the visible span for the active camera. Include an extra
        # column at either edge for unaligned scroll and tile updates.
        anchor='    AdvanceBg2ScreenFillAndLineScroll(currentSlot);'
        s=s.replace(anchor,anchor+'''
    if(nx_party && !gMirrorTransitionState){
        // The DS incremental fill only covers the original camera. Refill
        // the wider ring from the active course, including changed tiles.
        int width=gViewWidth[0],pad=(width>>8)*nx_margin;
        int left=gViewLeft[0]+nx_pan[0]-pad;
        int right=left+width+2*pad;
        int y=((gViewTop[0]>>12)-16)&~15;
        for(int x=(left>>12)&~15;x<(right+4095)>>12;x+=16)
            CopyColumnToBg2Screen(x,y,0);
    }else if(nx_match==1 && !gMirrorTransitionState){
        int pad=(nx_margin+31)&~15;
        u16 x=(gHorizontalScrolls[currentSlot].mMainScroll>>12)-pad;
        u16 y=(gVerticalScrolls[currentSlot].mMainScroll>>12)-128;
        for(int i=0;i<256+2*pad;i+=16)CopyColumnToBg2Screen((x&0xfff0)+i,y&0xfff0,0);
    }''')
        s=s.replace('    RefreshQuadGridCells(gCurrentSlot);\n    DrawQuadGrid(gCurrentSlot);','''    // The original cell grid holds 28 columns. Draw in aligned
    // sections so zoomed views never overflow it or change camera state.
    int slot=gCurrentSlot;
    s32 left=gViewLeft[slot],width=gViewWidth[slot];
    if(nx_match==1 && width>0){
        Vector *other=&gSlotViewCenterPos[slot^1];
        int dx=other->x-left-(width>>1);
        unsigned wrap=gWrapMask+1;
        if(wrap)dx=((dx+(wrap>>1))&(wrap-1))-(wrap>>1);
        int dy=-other->y-gViewTop[slot];
        nx_marker(128+(int)nx_margin+(s64)dx*256/width,(s64)dy*256/width);
    }
    s32 pad=(width>>8)*nx_margin;
    s32 cursor=left+nx_pan[slot]-pad,end=cursor+width+2*pad;
    // The grid has 22 rows and row zero is reserved. Cover tall
    // cameras in non-overlapping strips aligned to tile boundaries.
    int top=gViewTop[slot],height=gViewHeight[slot];
    while(cursor<end){
        s32 next=(cursor&~0xffff)+0x1b0000;
        if(next>end)next=end;
        gViewLeft[slot]=cursor;
        gViewWidth[slot]=next-cursor;
        for(int row=top;row<top+height;){
            int bottom=(row&~0xffff)+20*65536;
            if(bottom>top+height)bottom=top+height;
            gViewTop[slot]=row;
            gViewHeight[slot]=bottom-row;
            RefreshQuadGridCells(slot);
            DrawQuadGrid(slot);
            row=bottom;
        }
        cursor=next;
    }
    gViewTop[slot]=top;
    gViewHeight[slot]=height;
    gViewLeft[slot]=left;
    gViewWidth[slot]=width;''')
    if p.name in ('tile_map_view_ov000.cpp','tile_map_view_display_layers.cpp'):
        # GetUnkbyID.s repurposes the view IDs for Newer settings (e.g.
        # theme 1). The actual BG1/BG3 screens stay in the first banks.
        # Limit the override to the display lookups, not GetRect* itself.
        for layer in (1,3):
            token='GetRectBg%dBackgroundId('%layer
            assert s.count(token)==(1 if p.name=='tile_map_view_ov000.cpp' else 2)
            s=s.replace(token,'nx_newer?0:'+token)
    if p.name=='tile_map_view_ov000.cpp':
        # The 1.19 shell-block marker overlaps the DS slope flags. Keep
        # its strike ID but expose only solid question-block collision.
        a='        tileFlags = gTileFlagsBelow100[tile];'
        assert s.count(a)==1
        s=s.replace(a,a+'\n        if(nx_newer && tileFlags==0x05500435)tileFlags=0x50435;')
        s='extern "C" unsigned nx_match,nx_margin,nx_border[2]; extern "C" int nx_pan[2];\n'+s
        # Clamp the displayed span in world coordinates after zoom and
        # shake. Never feed this correction into the next gameplay tick.
        anchor='    gInverseZoomSquared[slotIndex] = FX_Div(viewLeft, gZoom[slotIndex]);'
        assert s.count(anchor)==1
        s=s.replace(anchor,anchor+'''
    nx_pan[slotIndex]=0;
    nx_border[slotIndex]=0;
    if(nx_margin && nx_match!=1 && !gMirrorTransitionState &&
       !(gCourseTables[0].mRecord->mBits & COURSE_TABLE_FLAG_WRAP)){
        s32 width=gViewWidth[slotIndex],pad=(width>>8)*nx_margin;
        s32 lo=gSlotRectLeftRightFixed[slotIndex][0];
        s32 hi=gSlotRectLeftRightFixed[slotIndex][1];
        // The DS camera already follows the temporary scroll limits. In
        // 1-2 they reset when Mario jumps, even in the middle of the room.
        // Only the fixed room edges constrain the extra widescreen area.
        if(width>0 && hi>lo){
            s32 left=gViewLeft[slotIndex];
            s32 first=lo+pad,last=hi-width-pad;
            // The camera is centered when the room cannot fill the display.
            // Report only the unused columns outside the DS playfield.
            if(first>last && width>=256){
                s32 inset=(first-last)/(2*(width>>8));
                int maxInset=nx_party?170:43;
                nx_border[slotIndex]=inset>maxInset?maxInset:inset;
            }
            s32 target=first>last ? first+(last-first)/2 :
                       left<first ? first : left>last ? last : left;
            s32 delta=target-left;
            nx_pan[slotIndex]=delta < -pad ? -pad : delta > pad ? pad : delta;
        }
    }''')
        # nx_pan is in world units. The scroll inputs are DS pixels before
        # the affine transform, which applies zoom around the view center.
        pos=s.index('void TileMapView::RefreshBg1HorizontalParallax(')
        s=s[:pos]+'''
static s32 nx_scroll_pan(int slot){
    int pan=nx_pan[slot],zoom=gZoom[slot];
    if(!pan || zoom<=0 || zoom==4096)return pan;
    // The affine registers take integer scroll coordinates. Round the
    // correction separately so fractional camera motion cannot add a pixel.
    return ((pan+(pan<0?-zoom/2:zoom/2))/zoom)*4096;
}
'''+s[pos:]
        anchor='gHorizontalScrolls[slotIndex].mMainScroll - gSlotRectLeftRightFixed[slotIndex][0]'
        assert s.count(anchor)==2
        s=s.replace(anchor,anchor+' + nx_scroll_pan(slotIndex)')
        s=s.replace('gBgScrollBaseX[2] = scrollPosition.mX;',
                    'gBgScrollBaseX[2] = scrollPosition.mX + nx_scroll_pan(slotIndex);')
        a='GetRectBg2BackgroundId(gSlotEntries[slotIndex]->mContainingRectId)'
        assert s.count(a)==1
        s=s.replace(a,'nx_newer?('+a+'==9?2:0):'+a)
        # subnoharaV2 moves the background graphics, including the
        # destinations of the animated tile uploads, by 128 4bpp tiles.
        s='extern "C" unsigned nx_newer;\n'+s
        s,n=re.subn(r'((?:charData|charBase) = BG[13]_CHAR_U8\(\));',r'\1 + (nx_newer?0x2000:0);',s)
        assert n==11
        a='    if (tile >= 0x5b0 && tile <= 0x5bb) {'
        s=s.replace(a,'''    if(nx_newer){
        static const u8 special[]={0x65,0x68,0x62,0x67,0x6a,0x64};
        if(tile>=0x540 && tile<=0x545)tableValue=special[tile-0x540];
        else if(tile>=0x530 && tile<=0x539)tableValue=0x86+tile-0x530;
        else if(tile>=0x520 && tile<=0x529)tableValue=0x7a+tile-0x520;
        else tableValue=0;
        if(tableValue){
            gQuadGridCellValues[cellIndex]=tableValue;
            return tile;
        }
    }
'''+a)
        # BG3 screen 8 has a one-off castle followed by repeating hills.
        # Keep both halves resident. The GPU picks the half per pixel, since
        # the two edges of a wide view can need different halves at once.
        s='extern "C" unsigned nx_castle_bg[2];\n'+s
        anchor='mBg3Layers[slotIndex].mScreenIndex = screenIndex;'
        s=s.replace(anchor,anchor+'\n    nx_castle_bg[slotIndex] = screenIndex == 8;')
        start=s.index('void TileMapView::RefreshBg3ParallaxAndSwapHalves(')
        end=s.index('\n}',start)
        scroll=s[start:s.index('    if (tileMapView->mBg3Layers[slotIndex].mScreenIndex != 8)',start)]
        scroll=scroll[:scroll.index('    u8 *screenSecondHalf;')]+scroll[scroll.index('    tileMapView = this;'):]
        s=s[:start]+scroll.rstrip()+s[end:]
        # A split camera sees both sides of the original 512 px ring at
        # once. Give the BG2 tiles and their animated quads a second bank.
        s='extern "C" unsigned short nx_split_tiles[]; extern "C" unsigned nx_party;\n'+s
        anchor='u16 *TileMapView::GetBg2ScreenEntryPtr(u16 pixelX, u16 pixelY) {'
        s=s.replace(anchor,'''// The shortest arena wraps after 512 pixels. Its two visible
// copies must fetch the same animated blocks and pipes.
static unsigned nx_quad_bank(unsigned x){
    return nx_party ? (x&0x200)<<1 : nx_match==1 ? (x & (gWrapMask>>12) & 0x200)<<1 : 0;
}
'''+anchor+'''
    if((nx_party || nx_match==1) && gMirrorTransitionState<4)
        return nx_split_tiles+((pixelX&0x3f8)>>3)+((pixelY&0x1f8)<<4);''')
        s=s.replace('gQuadGridCellValues = (u8 *) AcquireHeapBlockInActiveSlots(0x400);',
                    'gQuadGridCellValues = (u8 *) AcquireHeapBlockInActiveSlots((nx_party || nx_match==1)?0x800:0x400);')
        s=s.replace('i < 0x400; i++) {\n        gQuadGridCellValues[i]',
                    'i < ((nx_party || nx_match==1)?0x800:0x400); i++) {\n        gQuadGridCellValues[i]')
        for base in ('cellIndexBase','cellIndex'):
            anchor='cellIndex = '+base+' + ((pixelX & 0xf0) >> 4);'
            s=s.replace(anchor,anchor[:-1]+' + nx_quad_bank(pixelX);')
        s=s.replace('[column & 0x100];','[(column & 0x100) + nx_quad_bank(column)];')
    if p.name=='tile_map_view_display_layers.cpp':
        s='extern "C" unsigned nx_newer;\n'+s
        s=s.replace('bgCharBase + 0x9000','bgCharBase + (nx_newer?0xb000:0x9000)')
        s=s.replace('bgCharBase + 0x4000','bgCharBase + (nx_newer?0x6000:0x4000)')
        # Only private tiles move. Leave the low shared tile indices,
        # horizontal/vertical flips and palette selection alone.
        a='    FreeToHeapWrapper(gMainHeap, decompressBuffer);'
        s=s.replace(a,'''    if(nx_newer){
        u16 *screens[]={(u16*)bg1ScreenBase,(u16*)bg3ScreenBase};
        for(unsigned j=0;j<2;j++)
            for(unsigned k=0;k<0x1000;k++)
                if((screens[j][k]&0x3ff)>=0x100)screens[j][k]+=0x80;
        u16 *saved=(u16*)gSavedBg3ScreenBySlot[currentSlot];
        if(saved)for(unsigned k=0;k<0x800;k++)saved[k]+=0x80;
    }
'''+a)
        s='extern "C" unsigned nx_castle_bg[2];\n'+s
        s=s.replace('mBg3HalvesSwapped[i] = 0;', 'mBg3HalvesSwapped[i] = 0; nx_castle_bg[i] = 0;')
        # The original horizontal swap needed a 4 KiB backup. The vertical
        # effects for other backgrounds still use their own saved screens.
        start=s.index(' else if (screenIndex == 8) {',s.index('void TileMapView::LoadBg1AndBg3ScreenData('))
        end=s.index('\n            }',start)+len('\n            }')
        s=s[:start]+s[end:]
    if p.name in ('tile_map_view_ov000.cpp','wireless_connection_stages.cpp'):
        s='extern "C" unsigned nx_match;\n'+s
        for sig in ('BOOL TileMapView::TryCompleteHandshake() {','s32 DoesAllHaveSyncBitWrapper(u32 bit) {'):
            s=s.replace(sig,sig+' if(nx_match)return 1;')
    if p.name in ('world_map_scene.cpp','sub_screen_panel.cpp','tile_map_view_display_layers.cpp'):
        s='extern "C" unsigned nx_newer,nx_wallpaper;\n'+s
        # Newer 1.19 bottom UI uses five sets of tiled wallpaper assets.
        # External file IDs are FAT indices minus 0x83.
        for token,index in (
                ('FILE_UISTUDIO_D_2D_UI_O_1P_COURSE_SELECT_B_D_NCG_BIN',3102),
                ('FILE_UISTUDIO_D_2D_UI_O_1P_COURSE_SELECT_B_D_NCL_BIN',3112),
                ('gSubBg3ScreenFileIds[fileIdIndex]',3132),
                ('FILE_UISTUDIO_D_2D_UI_O_1P_GAME_IN_B_D_NCG_BIN',3107),
                ('gSubScreenPanelBg3FileIds[gSubBg3ScreenIndex]',3127)):
            wallpaper_init='nx_wallpaper=(unsigned)gSaveCache.mUnk_38%5;\n    ' if index in (3102,3107) else ''
            s=s.replace('LoadCompressedFileInto('+token+',',wallpaper_init+f'LoadCompressedFileInto(nx_newer?{index-131}+nx_wallpaper:{token},')
        s=s.replace('LoadCompressedFileToHeap(0x753)','LoadCompressedFileToHeap(nx_newer?2986+nx_wallpaper:0x753)')
        s=s.replace('AcquireHeapFileInActiveSlots(FILE_UISTUDIO_UI_O_1P_COURSE_SELECT_O_UD_NCL_BIN, 0)',
                    'AcquireHeapFileInActiveSlots(nx_newer?2991+nx_wallpaper:FILE_UISTUDIO_UI_O_1P_COURSE_SELECT_O_UD_NCL_BIN, nx_newer)')
        if p.name=='world_map_scene.cpp':
            s='extern "C" unsigned nx_autosave,nx_clear_pending;\nstatic bool nx_save_on_map;\n'+s
            # The native overlay persists across files. The panel is hidden
            # on entry, so discard the previous scene's window and selection.
            a='    mIsWindowVisible = 0;'
            assert s.count(a)==1
            s=s.replace(a,a+'''
    gWindowDrawMode=0;
    gWindowScale=0;
    gMenuSubState=0;
    gIsMapPaused=0;''')
            s=s.replace('void EnterMapMenuState(void) {','''void EnterMapMenuState(void) {
    gMenuSubState=0;
    gCanvasMessageIndex=-1;''')
            a='    u32 stateBits = gSceneStateFlags;'
            assert s.count(a)==1
            s=s.replace(a,a+'''
    nx_save_on_map=nx_clear_pending && nx_autosave;
    nx_clear_pending=0;''')
            # Wait until map initialization has committed paths and counters.
            a='s32 WorldMapScene::AdvanceOnExecute() {\n    UpdateSlotInputBits();'
            assert s.count(a)==1
            s=s.replace(a,a+'''
    if(nx_save_on_map && gIsWorldTouchEnabled && gIsMapHandlersEnabled && !gIsEnterPending){
        nx_save_on_map=false;
        CopyGameCountersToCache();
        if(!TryWriteMarkedSlotSaveBlockWrapper(gSaveCache.mSlotIndexBlock.mSlotIndex,&gSaveCache)){
            RequestSaveResetSceneAndClearFlag(0xf);
            return 1;
        }
    }''')
            # Only the Linux host runner can request an isolated room.
            a='        u8 characterIndex = gCharacterIndex;'
            s=s.replace(a,a+'''
        u8 nxEntry=0xff;
#ifdef __i386__
        extern int nx_test_room,nx_test_entry;
        if(nx_test_room>=0){
            nxEntry=nx_test_entry;
            SplitFlatItemIndex(nx_test_room,&groupIndex,&subgroupIndex,&itemIndex);
            gSaveCache.mWorldIndex=groupIndex;
            gNodeKind=(nx_test_room>=14 && nx_test_room<=16)?0xd:subgroupIndex+1;
        }
#endif''')
            s=s.replace('GetSlotPower(0), 0xff, 1, 1, 0xff, 1, 0, -1);',
                        'GetSlotPower(0), nxEntry, 1, 1, 0xff, 1, 0, -1);')
            a='s32 WorldMapScene::TryInitOnCreate() {'
            # A pre-0.1.27 tower clear could write path 32 of World 1
            # (World 2 path 2). Only discard the orphaned pending reveal
            # on first arrival. Never clear a visited world's roads.
            entry='    gSaveCache.mWorldFlags.mWords[worldIndex] |= WORLD_FLAG_MAP_ENTERED;'
            assert s.count(entry)==1
            s=s.replace(entry,'''    if(worldIndex==1 && !(gSaveCache.mWorldFlags.mWords[1]&WORLD_FLAG_MAP_ENTERED)){
        u8 *roads=gSaveCache.mSecondEntryFlags.mFlagsByEntry[1];
        const u8 *nodes=gSaveCache.mFirstEntryFlags.mFlagsByEntry[1];
        if(roads[2]==0x80 && !nodes[1] && !nodes[2] && !nodes[3]){
            if(roads[1]==0x80)roads[1]=0;
            roads[2]=0;
        }
    }
'''+entry)
            s=s.replace('void EnterSaveChoiceState(void) {','''void EnterSaveChoiceState(void) {
#ifdef __i386__
    extern int nx_tower_test;
    extern int nx_world2_test;
    if(nx_world2_test)nx_world2_test=4;
    if(nx_tower_test && gSaveCache.mCourseIndex==4 &&
       (gSaveCache.mSecondEntryFlags.mFlagsByEntry[0][5]&0xc0)==0xc0){
        nx_log("Tower save road",gSaveCache.mSecondEntryFlags.mFlagsByEntry[0][5]);
        nx_tower_test=2;
    }
#endif
    if(nx_save_on_map)return;''')
            s=s.replace(a,'void nx_reset_prizes();\n'+a+'''
    if(nx_newer)nx_reset_prizes();
#ifdef __i386__
    extern int nx_world2_test;
    if(nx_world2_test){
        mCreationParam=0x2001;
        if(nx_world2_test>=2)gSaveCache.mSecondEntryFlags.mFlagsByEntry[1][2]=0x80;
        if(nx_world2_test==5)gSaveCache.mSecondEntryFlags.mFlagsByEntry[1][1]=0x80;
    }
    extern int nx_tower_test;
    if(nx_tower_test==1){
        // Begin on the completed 1-3 node. Walk both paths into the tower.
        gSaveCache.mWorldFlags.mWords[0]|=WORLD_FLAG_INTRO_SCRIPT_STARTED;
        gSaveCache.mCourseIndex=3;
        for(int i=1;i<=4;i++){
            gSaveCache.mFirstEntryFlags.mFlagsByEntry[0][i]=i==4?0:0xd1;
            gSaveCache.mSecondEntryFlags.mFlagsByEntry[0][i]=0xc0;
        }
        nx_tower_test=3;
    }
#endif''')
            s=s.replace(a,a+'\n    nx_map=1;')
            s=s.replace('s32 WorldMapScene::Release() {','s32 WorldMapScene::Release() {\n    nx_map=0;')
            s='extern "C" unsigned nx_map,nx_map_pressed,nx_wide;\n'+s
            s='extern "C" void nx_world_ui(int,const u8*);\n'.replace('u8','unsigned char')+s
            a='s32 WorldMapScene::AdvanceOnExecute() {\n    UpdateSlotInputBits();'
            s=s.replace(a,a+'''
    int browse=nx_map>=3?(int)nx_map-3:-1;
    nx_map=gIsWorldTouchEnabled && !gIsEnterPending && gIsMapHandlersEnabled?2:1;
    if(nx_newer || nx_wide){
        unsigned pressed=nx_map_pressed;
        if(browse<0 && (pressed&4) && nx_map==2){
            browse=gSaveCache.mWorldIndex;
        }else if(browse>=0){
            if(pressed&0x330){
                for(int i=0;i<8;i++){
                    browse=(browse+((pressed&0x110)?1:7))%8;
                    if(gSaveCache.mWorldFlags.mWords[browse]&WORLD_FLAG_MAP_ENTERED)break;
                }
            }
            if(pressed&7){
                if(pressed&1)gTargetWorldIndex=browse;
                browse=-1;
                if(nx_newer)nx_world_ui(-1,0);
                return 1;
            }
        }
        if(browse>=0){
            nx_map=3+browse;
            if(nx_newer)nx_world_ui(browse,&gSaveCache.mFirstEntryFlags.mFlagsByEntry[0][0]);
            return 1;
        }
    }''')
            s=s.replace('drawOffset, worldAddend, 0x10);','drawOffset, nx_newer && worldAddend?0xf7+worldIndex:worldAddend, 0x10);')
            s=s.replace('flagAddend = 0xff;', 'flagAddend = nx_newer?0xf7:0xff;')
            s=s.replace('GX_SetBankForSubOBJ(0x100);','GX_SetBankForSubOBJ(nx_newer?8:0x100);')
            s=s.replace('LoadMainObjPalette(0x780, 0, 0);','''if(nx_newer){
        LoadMainObjExtendedPalette(0x780,0,0);
    }else LoadMainObjPalette(0x780,0,0);''')
        if p.name=='tile_map_view_display_layers.cpp':
            i=s.index('MIi_CpuCopyFast(gSubObjPaletteData',s.index('void UploadSubObjGraphicsAndPalette(void)'))
            s=s[:i]+'''if(nx_newer){
        *(volatile u8*)0x84000249=0x83;
        *(volatile u32*)0x84001000|=0x80000000u;
        MIi_CpuCopyFast(gSubObjPaletteData,(void*)0x868a0000,8192);
    }else '''+s[i:]
    if p.name=='world_map_oam_entries.cpp':
        # Newer's main world icons are 8bpp. Convert the source entries by
        # symbol, since the native linker can reorder individual arrays.
        entries=re.findall(r'^OamSourceEntry (\w+)(?:\[(\d+)\])? =',s,flags=re.M)
        s+='\nextern "C" void nx_map_icons(){\n'
        for name,count in entries:
            s+=f'    for(unsigned i=0;i<{count or 1};i++){{u16 *p=(u16*)&{name}+i*4;p[0]|=0x2000;p[2]=(p[2]&0xc00)|((p[2]&1023)*2);}}\n'
        s+='}\n'
    if p.name in ('title_menu.cpp','course_intro_screen.cpp'):
        s='extern "C" unsigned nx_newer;\nextern "C" void nx_ui(unsigned,unsigned);\n'+s
    if p.name=='course_intro_screen.cpp':
        i=s.index('ProcessKind gCourseIntroScreenKind')
        s=s[:i]+'''#include "autoload_3/course_and_remembered_game_state.h"
#include "main/sound_ids.h"
#include "particle_system.h"
extern "C" int nx_course_anim();
extern "C" void nx_intro_sound(unsigned id){
    if(id==SE_PLY_SHUFFLE)StartSoundIdUnlessRunning(id,NULL);
    else StartSoundId(id,NULL);
}
extern "C" void nx_intro_character(unsigned character){
    gCharacterIndex=character;
    SetSlotCharacter(0,character);
    SetSoundCharacterIndex(character);
    nx_log("Newer character",character);
}
'''+s[i:]
        # Newer defers the player-specific model, HUD and voice loads until
        # after confirmation. The native thread shim runs synchronously.
        s=s.replace('    gSoundRequestBlockFlags |= 1;', '''    if(nx_newer && !nx_demo){
        gSoundRequestBlockFlags &= ~1;
        LoadSoundGroupUnlessCurrent(9);
    }else gSoundRequestBlockFlags |= 1;''')
        s=s.replace('    StartThreadOrRunDirectly(', '    if(!nx_newer || nx_demo)StartThreadOrRunDirectly(')
        s=s.replace('        RequestObjectAndFadeOut(3, mCreationParam);',
                    '        if(nx_newer && !nx_demo)RunCourseLoadThread(this);\n        RequestObjectAndFadeOut(3, mCreationParam);')
        s=s.replace('if (OS_GetTick() - mStartTick > 0xee8f6)', 'if (nx_newer ? (nx_demo || nx_course_anim()) : OS_GetTick() - mStartTick > 0xee8f6)')
        a='s32 CourseIntroScreen::TryInitOnCreate() {'
        s=s.replace(a,a+'''
    if(nx_newer && !nx_demo)nx_ui(3,(gSaveCache.mWorldIndex*24+gNodeKind) |
        (GetSlotLivesRemaining(0)<<8) | (GetSlotCharacter(0)==1?32768:0));''')
        s=s.replace('\n    gSoundRequestBlockFlags &= ~1;', '\n    if(!nx_demo)nx_ui(0,0);\n    gSoundRequestBlockFlags &= ~1;')
    if p.name in ('peach.cpp','title_koopajr.cpp') and 'ov009' in str(p):
        s='extern "C" unsigned nx_newer,nx_opening;\n'+s
        peach=p.name=='peach.cpp'
        if not peach:
            # The patch reuses the title actor's process number in courses.
            a='Process *CreateTitleKoopajr(void) {'
            s=s.replace(a,'''extern "C" unsigned nx_course;
Process *nx_create_triple();
'''+a+'''
    if(nx_newer && nx_course)return nx_create_triple();''')
            s=s.replace('FILE_ENEMY_KOOPAJR_TTL_NSBCA','(nx_newer?0x57d:FILE_ENEMY_KOOPAJR_TTL_NSBCA)')
        model='mPeachNsbmdAndPeachTtlNsbca' if peach else 'mKoopajrDemoNsbmdAndKoopajrTtlNsbca'
        name='Peach' if peach else 'TitleKoopajr'
        a='s32 '+name+'::AdvanceOnExecute() {'
        s=s.replace(a,a+'''
    if(nx_opening){
        if(mStateNumber!=-1)MODEL.StartAnimation(ANIM,0,0x1000,0);
        mStateNumber=-1;
        // The scene actor starts 96 px to the right of the camera.
        mPos.x=((int)(nx_opening<200?nx_opening:200)*3-48)*4096;
        mPos.y=-0xa0000;
        mPos.z=0;
        mRotation.mAngleY=12000;
        mScale.x=mScale.y=mScale.z=0x1000;
        MODEL.mFrameIndexCounter.AdvanceFrame();
        return TRUE;
    }'''.replace('MODEL',model).replace('ANIM','6' if peach else '10'))
    if p.name=='load_mat_texture_params.cpp':
        s='extern "C" unsigned nx_newer;\n'+s
        a='    AcquireHeapFileInActiveSlots(FILE_PLAYER_PL_TTL_LZ_BIN, 1);'
        assert s.count(a)==1
        s=s.replace(a,a+'\n    if(nx_newer)AcquireHeapFileInActiveSlots(FILE_PLAYER_PL_LZ_BIN,1);')
    if p.name=='title_character_model.cpp':
        # Both brothers share the full-speed B_DASH_TWO clip (pl, entry 4).
        # Match the game's dash rate of 1.5 animation frames per pixel.
        s='#include "main/file_ids.h"\nextern "C" unsigned nx_opening;\n'+s
        a='    NNSG3dResFileHeader *animationFile = FindSlotFileData(tableRow->mFileId);'
        assert s.count(a)==1 and s.count('tableRow->mAnimationSpeed, startFrame')==1
        s=s.replace(a,'''    const bool chase=nx_opening && animationIndex==2;
    NNSG3dResFileHeader *animationFile = FindSlotFileData(chase?FILE_PLAYER_PL_LZ_BIN:tableRow->mFileId);
    if(chase)fileAnimationIndex=4;''')
        s=s.replace('tableRow->mAnimationSpeed, startFrame','chase?0x4800:tableRow->mAnimationSpeed, startFrame')
    if p.name=='title_character.cpp':
        s='extern "C" unsigned nx_opening;\n'+s
        a='s32 TitleCharacter::AdvanceOnExecute() {'
        s=s.replace(a,a+'''
    if(nx_opening){
        int luigi=mCreationParam&1;
        // The two players wait off camera, then follow the kidnappers
        // through the left edge at 3 px/tick, two blocks apart.
        int dt=(int)nx_opening-120;
        int x=(luigi?-86:-54)+(dt>0?dt*3:0);
        if(mModel.mAnimationIndex!=2)mModel.StartAnimation(2,0);
        mRotation.mAngleY=0x3000;
        mScale.x=mScale.y=mScale.z=0x1800;
        mPos.x=x*4096;
        mPos.y=-0xa0000;
        mPos.z=0;
        mModel.AdvanceAnimation();
        return TRUE;
    }''')
    if p.name=='title_menu.cpp':
        a='RequestObjectAndFadeOut(4, 1);'
        assert s.count(a)==1
        s='extern "C" unsigned nx_skip_intro;\n'+s.replace(a,
            'if(nx_skip_intro)RequestObjectAndFadeOut(9,0);else '+a)
        s='''#include "main/remembered_game_state.h"
extern "C" unsigned nx_opening,nx_file_music,nx_keys;
extern "C" void nx_title_frame(unsigned),nx_file_frame(unsigned,unsigned,unsigned,unsigned),nx_story_frame(unsigned);
extern "C" int nx_title_can_enter();
extern "C" unsigned nx_home(unsigned,unsigned,unsigned,unsigned);
'''+s
        # The title level owns its music. Do not start it during the credit
        # screen or just before the file menu takes over.
        s=s.replace('        StartSeqUnlessCurrent(BGM_SELECT, 0);','        if(!nx_newer)StartSeqUnlessCurrent(BGM_SELECT, 0);',1)
        s=s.replace('void TitleSequence::AdvanceNoInputFrames() {','void TitleSequence::AdvanceNoInputFrames() {\n    if(nx_newer)return;')
        # Show the logo briefly before the first native movie. Leave the
        # normal ten-second delay between later attract sequences intact.
        delay='gIsShortNoInputLimit == 0 ? 600 : 300'
        assert delay in s
        s=s.replace(delay,'gIsShortNoInputLimit == 0 ? 600 : 90',1)
        s=s.replace('    mLogo.Draw();','    if(!nx_newer)mLogo.Draw();')
        a='s32 TitleMenu::Release() {'
        s=s.replace(a,a+'\n    nx_home(0,0,0,0); nx_opening=nx_file_music=0; if(!nx_demo)nx_ui(0,0);')
        # Keep the game's selection sounds, slide counters and four native
        # destinations. A on row five is consumed by the Switch editor.
        s=s.replace('if (selectedBefore != 3) {','if (selectedBefore < 4) {',1)
        a='    u8 selectedBefore = gMenuSelected;'
        s=s.replace(a,a+'\n    if(selectedBefore==4 && (gParticipantInputBits[0].mPressedBits&1))return;',1)
        a='s32 TitleMenu::AdvanceOnExecute() {'
        assert a in s
        b='    mTitleSequence.Update();'
        assert b in s
        s=s.replace(b,b+'''
    if(!mCreationParam){
        bool home=!mStateUpdateStopped && !mState;
        unsigned choice=nx_home(home?mStep:0,gMenuSelected,mSlideCounter,mMenuEntryOffset);
        if(choice){
            mStateUpdateStopped=1;
            SetupCourseAndRequestObject(13,0,0,0,0,0,1,0,1,choice-1,0,1,1,255,1,0,-1);
            return 1;
        }
    }
''',1)
        s=s.replace(a,a+'\n'+Path(__file__).with_name('newer_menu.inc').read_text())
        s=s.replace('s32 TitleMenu::DrawObject() {','s32 TitleMenu::DrawObject() {\n    if(nx_newer && (mCreationParam || mState<2 || !mStep))return 1;')
        s=s.replace('mFirstCharacterIndex = gCharacterIndex;', 'mFirstCharacterIndex = nx_newer?0:gCharacterIndex;')
    if p.name=='sound_requests.cpp':
        s='extern "C" unsigned nx_newer,nx_demo;\n'+s.replace('#define SOUND_HEAP_SIZE 0xc0000','#define SOUND_HEAP_SIZE (nx_newer?0x180000:0xc0000)')
        # H08_1's background (0x3e) normally selects a small streaming
        # heap. The title sequence needs the same preloading as World 1.
        s=s.replace('if (IsScreenIndexListed(gTileMapView,','if (!nx_demo && IsScreenIndexListed(gTileMapView,')
    if p.stem=='slot_player_facing_power_acceleration':
        # Newer sets these four data records at course load (LuigiPhysics.s).
        # The giant power record and the other acceleration fields are shared.
        s=re.sub(r'const (PowerRecord gPowerRecordRow(?:0|4|s1256)|AccelerationTable gAccelerationTable)\b',r'\1',s)
        if p.suffix=='.cpp':
            s+='''
extern "C" void nx_newer_physics(bool luigi){
    gPowerRecordRow4.mJumpSpeed=gPowerRecordRow0.mJumpSpeed=
        gPowerRecordRows1256.mJumpSpeed=luigi?0x4010:0x3a80;
    AccelerationTable &t=gAccelerationTable;
    t.mDefaultAcceleration=t.mUnk_20=luigi?0x60:0x90;
    t.mRunKeyAcceleration=t.mUnk_24=luigi?0x88:0xb0;
    t.mBelowThresholdAcceleration=t.mUnk_28=luigi?0x64:0x80;
    t.mAboveThresholdAcceleration=t.mUnk_2c=luigi?0x30:0x52;
    t.mTurnAcceleration=luigi?0x70:0x180;
}
'''
    if p.name in ('checkpoint_flag.cpp','goal_flag.cpp','scrolling_quad_grid.cpp'):
        i=s.index('ProcessKindRecord g')
        s=s[:i]+Path(__file__).with_name('newer_flag.inc').read_text()+'\n'+s[i:]
    if p.name=='checkpoint_flag.cpp':
        s='extern "C" unsigned nx_custom;\nextern "C" void nx_checkpoint(unsigned);\n'+s.replace(
            '            SetRememberedCourseAndLowBits();',
            '            if(nx_custom)nx_checkpoint(mCreationParam);else SetRememberedCourseAndLowBits();')
        i=s.index('Process *CreateCheckpointFlag(void)')
        s=s[:i]+Path(__file__).with_name('newer_midpoint.inc').read_text()+'\n'+s[i:]
        a='Process *CreateCheckpointFlagOffsetY(void) {'
        s=s.replace(a,a+'\n    if(nx_newer)return new NxMidpoint();')
        a='BOOL LoadSFlagNsbmdAndNsbca(void) {'
        s=s.replace(a,a+'\n    if(nx_newer)AcquireHeapFileInActiveSlots(nx_midpoint_file(),0);')
        a='    u8 side;'
        s=s.replace(a,'''    if(nx_newer && (mCreationParam&15)){
        unsigned mode=mCreationParam&15;
        if(mode>=3)return (mFlagMask&gFlags)!=0;
        SlotPlayer *p=GetObjectBySlot(0);
        int dy=(p->mPos.y>>16)+2-(mPos.y>>16);
        return (p->mPos.x>>16)==(mPos.x>>16) && (mode==1?dy>=0:dy==0);
    }
'''+a)
        a='            mFlight.mIsVisible = 1;'
        s=s.replace(a,'''            if(nx_newer && !slotPlayer->mRequestedPower)slotPlayer->TryRequestPower(1);
'''+a)
        s=s.replace('    mFlight.DrawModel();','    if(!nx_newer)mFlight.DrawModel();')
        s=s.replace('} else if (mFlight.AdvanceFlight() != 0) {','} else if (nx_newer || mFlight.AdvanceFlight() != 0) {')
    if p.name=='cross_watcher.h':
        # Newer's camera triggers have a no-op goal callback (slot 54
        # at 0x02125094). They must not count as defeated enemies.
        a='    virtual void NotifyEndRequested();'
        s='extern "C" unsigned nx_newer;\n'+s.replace(a,a+'''
    void RequestEndOnEvent(SlotPlayer *player){
        if(!nx_newer)ReactiveObject::RequestEndOnEvent(player);
    }''')
    if p.name=='goal_flag.h':
        s=s.replace('u8 pad_758[2];','u8 mNewerCoins, pad_759;')
    if p.name=='goal_flag.cpp':
        a='BOOL LoadGoalFlagAndSFlagFiles(void) {'
        s=s.replace(a,a+'\n    if(nx_newer)AcquireHeapFileInActiveSlots(2682-131+GetSlotCharacter(0),0);')
        s=s.replace('    mAwardHandle = 0;', '    mAwardHandle = 0;\n    mNewerCoins=0;')
        a='                if (mAwardHandle == 9) {'
        s=s.replace(a,'''                if(nx_newer){
                    static const u8 coins[]={0,1,2,5,10,15,20,25,30,30};
                    mNewerCoins=coins[mAwardHandle];
                    nx_log("Newer pole coins",mNewerCoins);
                }else if (mAwardHandle == 9) {''')
        a='        if (mAwardHandle != 0) {'
        s=s.replace(a,'''        if(nx_newer && mAwardHandle){
            unsigned row=mAwardHandle==9?7:mAwardHandle-1;
            nx_flag_quad(2682-131+GetSlotCharacter(0),0,mPos.x-0x24000,mScoreIconPosY,
                         mPos.z+0x200000,32,16,32,16,row,0);
            if(mNewerCoins){
                TryAddCoin(mGrabSlot);
                StartSoundId(SE_OBJ_GET_COIN,NULL);
                AddScore(mGrabSlot,200);
                --mNewerCoins;
            }
        }else if (mAwardHandle != 0) {''')
    if p.name=='scrolling_quad_grid.cpp':
        s='#include "main/save_blocks.h"\n'+s
        # Unk2LevelMechanics_ASM swaps all three weather layers, both at
        # preload and at texture lookup. Other worlds still use snow.
        for i,letter in enumerate('ABC'):
            name='FILE_POLYGON_UNIT_EVF_SNOW1_'+letter+'_NSBTX'
            assert s.count(name)==2
            s=s.replace(name,f'(!nx_newer ? {name} : gSaveCache.mWorldIndex==0 ? {0x9ba+i} : gSaveCache.mWorldIndex>=6 ? {(0x9bc,0x9be,0x9bf)[i]} : {name})')
        a='Process *CreateTcloudFirstQuadGrid(void) {'
        inc=Path(__file__).with_name('newer_blocks.inc').read_text()
        inc+='\n'+Path(__file__).with_name('newer_prizes.inc').read_text()
        inc+='\n'+Path(__file__).with_name('newer_hammer.inc').read_text()
        s=s.replace(a,inc+'\n'+Path(__file__).with_name('newer_motion.inc').read_text()+'\n'+a+'''
    if(nx_newer)return new NxMovement();''')
    if p.name=='course_table.cpp':
        # The port links every overlay. Custom rooms can preload actors
        # from different DS banks, and explicitly place roaming blocks.
        s='extern "C" unsigned nx_custom;\n'+s
        s=s.replace('if (lookupRecord->mRequiredCourseByte != 0 &&',
            'if (!(nx_custom && (unsigned)flatIndex<3) && lookupRecord->mRequiredCourseByte != 0 &&')
        s=s.replace('if (mappedId == 0x45 || mappedId == 0x105)',
            'if (!(nx_custom && (unsigned)flatIndex<3) && (mappedId == 0x45 || mappedId == 0x105))')
        # A movement controller can be a child's only reference in a room.
        a='        seenFlags[entryCursor->mKindIndex] = 1;'
        s='extern "C" unsigned nx_newer;\n'+s.replace(a,'''        if(nx_newer && entryCursor->mKindIndex==324){
            unsigned offset=((entryCursor->mCreationParam&15)+1)*16;
            if(offset+16<=gTableSizes[13]){
                unsigned kind=*(u16*)(gCourseTables[13].mBytes+offset)&511;
                for(int j=20;j<0x146;j++){
                    if(GetProcessKindByKindIndex(j)==kind){seenFlags[j]=1;break;}
                }
            }
        }else if(nx_newer && entryCursor->mKindIndex<20){
            // These are custom actors, never SlotPlayer. Re-running the
            // player loader here stores temporary room palette addresses
            // in the permanent player materials, broken on the next warp.
            if(entryCursor->mKindIndex==18){
                unsigned type=entryCursor->mCreationParam&15;
                if(type<=4)AcquireHeapFileInActiveSlots(2648-131+type,0);
            }
        }else if(entryCursor->mKindIndex<0x146)seenFlags[entryCursor->mKindIndex]=1;''')
    if str(p)=='src/main/screen_transition_shape_model.cpp':
        # WipeFade.s, 02013C08. Only the boss and vertical wipes keep
        # their own model. The replacement character meshes are blanks.
        a='    s32 scaleFactor = gCameraZoom;'
        assert s.count(a)==1
        s='extern "C" unsigned nx_newer;\n'+s.replace(a,
            '    if(nx_newer && shapeIndex<8 && shapeIndex!=2)shapeIndex=0;\n'+a)
    if str(p)=='src/ov010/carrying_segment_chain.cpp':
        # On DS the two defaults immediately follow the four angled presets.
        a='if ((u32) lowBits < 6) {'
        assert s.count(a)==1
        s=s.replace(a,'if (lowBits < 4) {').replace('mParams = gDefaultChainParams;',
                       'mParams = &gDefaultChainParams[lowBits==5];')
        a='            carried->TryLaunchFromCarriedState('
        s=s.replace(a,'''#ifdef __i386__
            nx_log("Pipe tilt",mTiltAngle);
            nx_log("Pipe speed",mParams->mLaunchSpeed);
#endif
'''+a)
    if str(p)=='src/ov028/koopa_jr.cpp':
        a='    if (mScripted != 0 && mFirstFlagHandle != 0) {'
        s=s.replace(a,'''#ifdef __i386__
    extern int nx_boss_hit;
    if(nx_boss_hit){
        nx_boss_hit=0;
        mDamage=0x90;
        SetCurrentFunc(&gKoopaJrDefeatGroundContactsEntry);
        nx_log("boss defeat",mCreationParam);
    }
#endif
'''+a)
    if str(p)=='src/ov054/red_coin.cpp':
        s=s.replace('mIsEnabled = 1;','''mIsEnabled = 1;
#ifdef __i386__
            nx_log("red coin enabled",mFlagMask);
#endif''')
    if str(p)=='src/ov054/block.cpp':
        s='extern "C" unsigned nx_newer;\n'+s
        s=s.replace('0x10, 0, 0, (&imageScale)', '0x10, nx_newer?4:0, 0, (&imageScale)')
        s=s.replace('if (halfCellShift != 0) {','''if(nx_newer){
            if(halfCellShift&1)mPos.x+=0x8000;
            if(halfCellShift&2)mPos.y+=0x8000;
            if(halfCellShift&4)mPos.y+=0xa000;
            if(halfCellShift&8)mPos.y+=0xc000;
        }else if (halfCellShift != 0) {''')
    if str(p)=='src/ov013/tile_clear_switch.cpp':
        # All three bridge switch frames share the block sheet. The fifth
        # argument selects the palette offset, the fourth is drawing flags.
        a='gImageIndexOamEntries[gDrawEntryIndices[mTimerEndCount]], mPos.x, mPos.y, '
        assert s.count(a+'0, 0, 0,')==1
        s='extern "C" unsigned nx_newer;\n'+s.replace(a+'0, 0, 0,',a+'0, nx_newer?4:0, 0,')
    if p.name=='rotating_block.cpp':
        a='Process *CreateRotatingBlockKind253(void) {'
        s='extern "C" unsigned nx_newer;\n'+s.replace(a,'Process *nx_create_hammer();\n'+a+'\n    if(nx_newer)return nx_create_hammer();')
    if p.name=='surface.cpp':
        s='''#include "main/save_blocks.h"
extern "C" unsigned nx_newer;
'''+s
        s=s.replace('FILE_POLYGON_UNIT_W_JUNGLEKUSA_NSBTX','nx_surface_file()')
        a='BOOL LoadQuadSurfaceFiles(void) {'
        s=s.replace(a,'''static unsigned nx_surface_file(){
    if(nx_newer)switch(gSaveCache.mWorldIndex){
        case 0:return 0x9a7;
        case 6:return 0x9a6;
        case 7:return 0x9c6;
    }
    return FILE_POLYGON_UNIT_W_JUNGLEKUSA_NSBTX;
}
'''+a)
        s=s.replace('mOffsetPosition.z = 0x280000;', 'mOffsetPosition.z = nx_newer && mKindNumber==PROCESS_KIND_QUAD_SURFACE && (parameter&0xf00)?0:0x280000;')
        # USA 1.19 hook at 0216512c advances the texture instead of Y.
        a='void Surface::AdvanceMoveClampedToView() {'
        s=s.replace(a,a+'''
    if(nx_newer && mKindNumber==PROCESS_KIND_QUAD_SURFACE){
        mTextureScroll+=mSpeedPerCall;
        return;
    }''')
        s='extern "C" int nx_pan[2];\n'+s
        s=s.replace('    leftEdge = mViewLeft - 0x1000;', '''    extern unsigned nx_margin;
    leftEdge = mViewLeft + nx_pan[slot] - 0x1000 - (nx_newer ? nx_margin*4096 : 0);''')
        s=s.replace('    s32 leftEdge = mViewLeft - 0x1000;', '''    extern unsigned nx_margin;
    // All three liquid types share the same strip in both games.
    s32 leftEdge = mViewLeft + nx_pan[slot] - 0x1000 - (gViewWidth[slot]>>8)*(int)nx_margin;''')
    if p.name=='lobby_kind_screen.cpp':
        a='Process *CreateLobbyKindScreen(void) {'
        s=s.replace(a,'''extern "C" unsigned nx_newer,nx_course;
Process *nx_create_prize();
'''+a+'\n    if(nx_newer && nx_course)return nx_create_prize();')
    if p.name=='value_gauge.cpp':
        # Items.s at 0215F27C uses the same upper OBJ palette as the
        # launched 1-Up. Keep the meter and frame palettes unchanged.
        s='extern "C" unsigned nx_newer;\n'+s.replace(
            'mIconOffsetY + mIconPositions[iconIndex].y, 0, 0, 0, &inverseZoom',
            'mIconOffsetY + mIconPositions[iconIndex].y, 0, nx_newer?8:0, 0, &inverseZoom')
        s+='''
#ifdef __i386__
extern "C" void nx_test_drop(){
    Vector pos(gViewLeft[0]+0x80000,-gViewTop[0]-0x30000,0x100000);
    CreateWithStartValues(PROCESS_KIND_CONTENT_OBJECT,0x1887,&pos,NULL,NULL,NULL);
}
#endif
'''
    if p.name=='falling_block.cpp':
        # DonutBlock.s gives the red variant one tick before the fall
        # threshold (0x40). Normal yellow blocks keep their 48 ticks.
        s='extern "C" unsigned nx_newer;\n'+s.replace('mFallTimer = 0x70;',
            'mFallTimer = nx_newer && (mCreationParam & 15) ? 0x41 : 0x70;')
    if p.name=='reactive_object.cpp':
        # Newer reserves sprite rows 1..19 for its own actors. Vanilla's
        # unused rows alias SlotPlayer and must never create player clones.
        s='extern "C" unsigned nx_newer;\n'+s
        # The three red blocks over the spikes in A03_1 use tile code 3.
        # Codes 1 and 2 still refer to the ends of the double platform.
        s=s.replace('if (tileCode == 0) {\n        gTileMapView->WriteTileValueFromTable',
                    'if (tileCode == 0 || (nx_newer && tileCode == 3)) {\n        gTileMapView->WriteTileValueFromTable')
        s=s.replace('CreateWithStartValues(PROCESS_KIND_FALLING_BLOCK, 0, &spawnPos,',
                    'CreateWithStartValues(PROCESS_KIND_FALLING_BLOCK, tileCode, &spawnPos,')
        for index in ('kindIndex','entry->mKindIndex'):
            kind='gProcessKindsByKindIndex['+index+']'
            a='if ('+kind+' == 0x145)'
            s=s.replace(a,f'if(nx_newer && {index}<20 && {index}!=6 && {index}!=18)return NULL;\n    if ((!nx_newer || {index}!=18) && {kind} == 0x145)')
            # Both modes share the spawn call. Compose the overrides together
            # so adding an editor option cannot silently disable Newer's actors.
            call='CreateWithStartValues('+kind+','
            assert s.count(call)==1, call
            selected=f'nx_newer && {index}==6?PROCESS_KIND_TITLE_KOOPAJR:nx_newer && {index}==18?0x14d:{kind}'
            if index=='entry->mKindIndex':
                selected='nx_custom && entry->mKindIndex==148 && (entry->mCreationParam & 0x11000000)?PROCESS_KIND_CONTENT_OBJECT:'+selected
            s=s.replace(call,'CreateWithStartValues('+selected+',')
    if p.name=='course_scene_course_setup.cpp' and 'LoadFileTableToObjVramOnce(10);' in s:
        # Host-only fixtures start next to an object in a real course.
        a='SetSlotEntryById(gStartEntrySetup.mEntryIds[0], 0);'
        s=s.replace(a,'''
#ifdef __i386__
    extern int nx_test_x,nx_test_y;
    if(nx_test_x>=0){
        CourseEntry *entry=GetEntryById(gStartEntrySetup.mEntryIds[0]);
        entry->mPosX=nx_test_x;
        entry->mPosY=nx_test_y;
        entry->mEntranceType=0;
    }
#endif
    '''+a)
        # Newer supplies ten wide score sprites. Use the relocated OBJ base
        # on each course load, with the original wide entry as the template.
        a='    LoadFileTableToObjVramOnce(10);'
        s='#include "ov054/file_table_slot_image_oam_entries.h"\nextern "C" unsigned nx_newer;\nextern "C" void nx_newer_physics(bool);\n'+s.replace(a,a+'''
    if(nx_newer){
        nx_newer_physics(GetSlotCharacter(0)==1);
        AcquireHeapFileInActiveSlots(2629-131,0);
        unsigned base=gHandleOrKindEntries[0]->mT;
        unsigned shape=gHandleOrKindEntries[8]->mUnk_00;
        unsigned palette=GetSlotCharacter(gCurrentSlot)==1?3:1;
        for(unsigned i=0;i<10;i++){
            OamSourceEntry *entry=gHandleOrKindEntries[i];
            entry->mUnk_00=shape;
            entry->mT=base+2*i;
            entry->mAddendField=palette;
        }
    }''')
    if p.name in ('content_object.cpp','roulette_block.cpp') and 'gFileTableSlot9Tables7[' in s:
        # The item and roulette graphics use the upper extended palettes.
        s='extern "C" unsigned nx_newer;\n'+s
        s,n=re.subn(r'(AddMainOamEntriesScrolled\(gFileTableSlot9Tables7\[[^\]]+\],[^;]+?, )(toggleValue|0)(, 3, &)',r'\1nx_newer?8:\2\3',s)
        assert n==(2 if p.name=='content_object.cpp' else 1)
    if p.name=='course_scene.cpp' and 'void UploadExtendedPalettes(u8 rectId)' in s:
        s='extern "C" void nx_check_theme(unsigned,const void*);\nextern "C" unsigned nx_newer;\n'+s
        a='void UploadExtendedPalettes(u8 rectId) {'
        s=s.replace(a,'''#include "main/file_loading.h"
#include "main/rect_records.h"
#include "vram_load_2d_graphics.h"
extern u8 *gBg2CharSourceBlock;
'''+a+'''
    if(nx_newer){
        unsigned theme=GetRectBg3BackgroundId(rectId);
        unsigned tiles=theme==255?2643:2738+(theme<6?theme:0);
        if(theme>=6)theme=theme==255?3:0;
        LoadCompressedFileInto(tiles-131,(void*)0x86000000);
        if(gBg2CharSourceBlock)LoadCompressedFileInto(2744-131+theme,gBg2CharSourceBlock);
        static u32 palette[256];
        LoadCompressedFileInto(2750-131+theme,palette);
        GX_BeginLoadOBJExtPltt();
        GX_LoadOBJExtPltt(palette,0,sizeof palette);
        GX_EndLoadOBJExtPltt();
        GX_BeginLoadBGExtPltt();
        GX_LoadBGExtPltt(palette,0x4000,sizeof palette);
        GX_EndLoadBGExtPltt();
        LoadCompressedFileInto(2726-131+theme,(void*)0x86405e00);
        LoadCompressedFileInto(2732-131+theme,(void*)0x86408200);
        UploadMainObjExtendedPalette(0x69f,0x400);
        nx_check_theme(theme,palette);
        return;
    }''')
    if p.name=='text_panel.cpp':
        s='extern "C" unsigned nx_mode_step;\n'+s
        for i,label in enumerate(('Single Switch - Split Screen','Switch to Switch - LAN')):
            anchor='SetCanvasTileRecords(canvas, gTwoSubCanvasTileRecords, 4);'
            start=s.index('void TextPanel::SetupTwoSubCanvases') if not i else s.index('secondEntryIndex = 1;')
            s=s[:start]+s[start:].replace(anchor,anchor+'''
        const char *label=nx_mode_step?"'''+label+'''":"'''+('Mario vs. Luigi' if i else 'Adventure')+'''";
        u16 *dst=(u16*)canvas->mText.GetTextBuffer();
        while(*label)*dst++=*label++;
        *dst=0;''',1)
    if p.name=='opponent_search_screen.cpp':
        s='extern "C" unsigned nx_mode_step,nx_mode(unsigned);\n'+s
        a='mSelectedOpponentKind = pressedIndex;'
        s=s.replace(a,'''if(!nx_mode_step){
                if(pressedIndex==1){
                    nx_mode_step=1;
                    mSelectedOpponentKind=0;
                    RequestPageAndStartTimer(&gInitialPage,10,1);
                }else if(nx_mode(0)){
                    RequestPageAndStartTimer(NULL,10,1);
                }
                return;
            }
            '''+a,1)
        i=s.index('            RequestPageAndStartTimer(NULL, 30, 1);',s.index('void OpponentSearchScreen::AdvanceInitialPage()'))
        s=s[:i]+'''            if(nx_mode_step){
                nx_mode_step=0;
                mSelectedOpponentKind=1;
                RequestPageAndStartTimer(&gInitialPage,10,1);
                return;
            }
'''+s[i:]
        # Local players have already chosen characters in the controller panel.
        # LAN keeps its original character page for host and guest selection.
        a='mSelectedOpponentKind = pressedIndex;'
        assert s.count(a)==1
        s='extern "C" int nx_pair(void);\n'+s.replace(a,'''if(pressedIndex==0){
                int pick=nx_pair();
                if(!pick)return;
                mSelectedOpponentKind=0;
                mSelectedCharacter=pick-1;
                mLabeledButtons[0].StartNudge();
                RequestPageAndStartTimer(&gThirdPage,30,1);
                return;
            }
            '''+a)
        s='extern "C" int nx_search(unsigned,unsigned,unsigned);\n'+s
        # Both consoles run the full game. Keep the character-specific
        # search messages and remove the old Download Play path.
        start=s.index('    if (mSearchKind == OPPONENT_SEARCH_KIND_UNDECIDED)',s.index('void OpponentSearchScreen::EnterThirdPage'))
        s=s[:start]+'''    mSearchKind = mSelectedCharacter ? OPPONENT_SEARCH_KIND_FIND_ENTRY : OPPONENT_SEARCH_KIND_MESSAGE_THREAD;
'''+s[s.index('    messageIndex = gSearchMessageByKind',start):]
        sig='void OpponentSearchScreen::AdvanceThirdPage() {'
        start=s.index(sig)+len(sig)
        s=s[:start]+'''
    int result=nx_search(mSelectedOpponentKind,mSelectedCharacter,
                         gParticipantInputBits[0].mPressedBits & 2);
    if(result<=0){
        if(result<0)RequestPageAndStartTimer(&gSecondPage,30,1);
        else mTextPanel.AdvanceCycle();
        return;
    }
    gConnectionLevel=2;
    gPresentParticipantCount=2;
    gLinkSessionKind=1;
    gOwnParticipantIndex=mSelectedOpponentKind ? mSelectedCharacter : 0;
    gParticipantCharacterIndices[0]=mSelectedOpponentKind ? 0 : mSelectedCharacter;
    gParticipantCharacterIndices[1]=1-gParticipantCharacterIndices[0];
    if(mSelectedOpponentKind)gButtonLayouts[0]=0;
    gButtonLayouts[1]=gButtonLayouts[0];
    InitMainScreenThreadEntry(0);
    InitByteExchangeRandomState();
    ClearSeqIdOverride();
    RequestObjectAndFadeOut(5,1);
    StopSeqAndClearRequest(FRAMES_PER_SECOND / 2);
    mPage.mHandlerFunc=NULL;
'''+s[s.index('\n}',start):]
    if p.name in ('reactive_object.cpp','view_bounds_checks.cpp'):
        # Grow both sides of the entry scan and object lifetime checks in
        # world units, including zoom, without changing camera constraints.
        idx='slot' if p.name=='reactive_object.cpp' else 'slotIndex'
        w='gViewWidth['+idx+']'
        x='gViewLeft['+idx+']'
        pad='(('+w+' >> 8)*(int)nx_margin)'
        # Let Newer draw the wider viewport without spawning or retiring
        # objects early. Otherwise even the first Goomba changes the route.
        split=s.index('BOOL IsBoundsOutsideView(') if idx=='slotIndex' else len(s)
        if idx=='slot':
            # Course creation can run before the first wide frame. Edge
            # scans alone then skip every tile between the old and new edge.
            s='static unsigned nx_entry_margin[2];\n'+s
            sig='void CreateEntryObjectsForSlot(s32 slot, BOOL useRectTable) {'
            assert s.count(sig)==1
            s=s.replace(sig,sig+'\n    nx_entry_margin[slot]=nx_margin;')
            sig='void CreateEntryObjectsForSlotView(s32 slot) {'
            assert s.count(sig)==1
            s=s.replace(sig,sig+'''
    if(!nx_newer && nx_margin>nx_entry_margin[slot]){
        // The native scan skips entries already instantiated in this view.
        CreateEntryObjectsByRectId(slot);
    }
    nx_entry_margin[slot]=nx_margin;''')
            split=len(s)
        def expand_view(src,margin,shift=''):
            extra=pad.replace('nx_margin',margin)
            return src.replace(w,'('+w+'+2*'+extra+')').replace(x,'('+x+shift+'-'+extra+')')
        s=('extern "C" unsigned nx_margin,nx_newer; extern "C" int nx_pan[2];\n'+
           expand_view(s[:split],'(nx_newer?0:nx_margin)')+expand_view(s[split:],'nx_margin','+nx_pan[slotIndex]'))
    if str(p)=='src/ov008/world_map.cpp':
        # DS address 02085ad0 is the return route, separate from the
        # exit selector at 02085ac8. Native link order puts the selector
        # immediately AFTER gSceneStateFlags, where EnterTravel wrote.
        for offset,field in enumerate(('node','reversed','path'),4):
            ref=f'((u8 *) &gSceneStateFlags)[{offset}]'
            assert s.count(ref)==2
            s=s.replace(ref,'nx_return_route.'+field)
        s='static struct { unsigned char node,reversed,path; } nx_return_route;\n'+s
        # Both path and focus tables have exactly two rows per level.
        anchor='    SetNodeKindFromNode(this, courseIndex);\n    if ((gWorldMapFlags & 0x100)'
        assert s.count(anchor)==1
        s=s.replace(anchor,'    if(gRevealSetIndices[0]>1)gRevealSetIndices[0]=0;\n'+anchor)
        anchor='            if (revealPathIndex == 0) {'
        assert s.count(anchor)==1
        s=s.replace(anchor,'            if (!revealPathIndex || revealPathIndex>=gCurrentPathCount || revealPathIndex>=30) {')
        a='void WorldMap::AdvanceInput() {'
        s=s.replace(a,a+'''
#ifdef __i386__
    extern int nx_tower_test;
    extern int nx_world2_test;
    if(nx_world2_test){
        const u8 *roads=gSaveCache.mSecondEntryFlags.mFlagsByEntry[1];
        if(gSaveCache.mWorldIndex!=1 || !(roads[0]&0x40) || roads[1] || roads[2] ||
           gSaveCache.mCourseIndex>1)nx_world2_test=99;
        else if(gSaveCache.mCourseIndex==1)nx_world2_test=3;
    }
    if(nx_tower_test==3 && gSaveCache.mCourseIndex==4){
        nx_log("Tower arrival exit",gRevealSetIndices[0]);
        nx_tower_test=gRevealSetIndices[0]?99:5;
    }
    if(nx_tower_test==2 && gSaveCache.mCourseIndex==5)nx_tower_test=4;
#endif''')
        # OS_SPrintf walks the original ARM stack. Format the only game
        # call directly so each road uses its own material on AArch64.
        s=s.replace('OS_SPrintf((char *) nameBuffer, "move%02d", i);',
                    'const char pathName[] = "move00"; for(int k=0;k<7;k++) nameBuffer[k]=pathName[k]; nameBuffer[4]+=i/10; nameBuffer[5]+=i%10;')
    if str(p)=='src/ov000/course_scene.cpp':
        s='extern "C" unsigned nx_course;\n'+s
        a='s32 CourseScene::AdvanceOnExecute() {'
        s=s.replace(a,a+'''
    if(nx_demo==1){
        if(!(gExecuteBlockedMask&6)){
            nx_title_frame(nx_title_world);
            ++nx_title_time;
        }
        if(nx_title_time>190 && nx_title_input && !nx_title_confirm){
            nx_title_confirm=1;
            StartSoundId(SE_VOC_OPDM_YES,NULL);
        }
        if((nx_title_confirm && ++nx_title_confirm>=30) || nx_title_time>=3912){
            nx_demo=nx_title_confirm?2:3;
            nx_title_transition();
            RequestObjectAndFadeOut(4,0);
            return TRUE;
        }
    }else if(nx_demo>=2)return TRUE;''')
        s='extern "C" void nx_leave_custom();\n'+s.replace('s32 CourseScene::Release() {','s32 CourseScene::Release() {\n    nx_leave_custom();')
        for fn,value in [('TryInitOnCreate',1),('Release',0)]:
            sig='s32 CourseScene::'+fn+'() {'
            s=s.replace(sig,sig+'\n    nx_course='+str(value)+';')
    if p.name=='tile_contact_itcm.cpp':
        s='extern "C" void nx_lines(const void *, const void *);\n'+s
        s=s.replace('void TileMapView::StopOrResetDmaChannels() {', '''void TileMapView::StopOrResetDmaChannels() {
    bool second=gLineScrollBufferIndex==1;
    nx_lines(gLineScrollBufferIndex && gBg1LineScrollKinds[gCurrentSlot] ?
             (second ? gSecondBg1LineScrollBuffer : gFirstBg1LineScrollBuffer) : NULL,
             gLineScrollBufferIndex && gBg3LineScrollKinds[gCurrentSlot] ?
             (second ? gSecondBg3LineScrollBuffer : gFirstBg3LineScrollBuffer) : NULL);''')
    s=re.sub(r'^((?:s32|BOOL) (?:\w+::ReactToHazard|ReactiveObject::(?:ClearContactHandler|AdvanceOnExecute))\(\) \{)(.*?)(^}|\})',lambda m:m[0] if '\n' in m[2] else m[1]+m[2]+' return 1;}',s,flags=re.M|re.S)
    s=re.sub(r'^((?:s32|BOOL) (?:\w+::ReactToHazard|ReactiveObject::(?:ClearContactHandler|AdvanceOnExecute))\(\) \{\n.*?)(^})',r'\1    return 1;\n}',s,flags=re.M|re.S)
    if p.name=='camera_process.cpp':
        s=s.replace('u16 gArchiveHeap;', 'void *gArchiveHeap;')
    if p.name=='particle_system.c':
        s=s.replace('/ (255 - g)', '/ (g==255 ? 1 : 255-g)')
    if p.name=='vram_bank_display_setup_4.c':
        # Both sub OBJ banks occupy the same CPU window. Preserve the active
        # bank when the pause menu borrows the window for its own sprites.
        for fn,incoming in [('GX_SetBankForSubOBJ(s32 subObj)','subObj'),
                            ('GX_ResetBankForSubOBJ(void)','0'),
                            ('GX_DisableBankForSubOBJ(void)','0')]:
            s=s.replace(fn+' {',fn+' {\n    extern void nx_sub_obj(unsigned,unsigned);\n'
                        '    nx_sub_obj(gVramBankMasks.mUnk_14,'+incoming+');')
    if p.name=='draw_opcodes_and_render_init.c':
        # The original linker placed these arrays contiguously in command
        # order. GCC can pad or reorder them, especially across object files.
        for stem,basis in [('gSbcBillboard','Matrix'),('gSbcBillboardY','Axes')]:
            def send(field, size):
                return f'MIi_CpuSend32({stem}{field}, &reg_G3X_GXFIFO, {size});'
            matrix=[send(basis,36),send('Position',12),send('Scale',12)]
            s=s.replace(send(basis,60),'\n            '.join(matrix))
            s=s.replace(send('PackedOps',72),'\n            '.join(
                [send('PackedOps',4),send('OpArgs',8)]+matrix))
    if str(p)=='src/ov000/course_scene.cpp':
        # A world transition can clear bit 4 before the next map loads.
        a='SetCurrentCourseFirstEntryFlags();'
        assert s.count(a)==1
        s='extern "C" unsigned nx_clear_pending,nx_autosave,nx_custom,nx_match;\n'+s.replace(a,a+'''
            nx_clear_pending=nx_autosave && !nx_demo && !nx_custom && !nx_match;''')
    if p.name=='emitter_managers.cpp':
        # Newer B09_3 uses the Mega Goomba encounter from Vanilla D09_3.
        # Its footstep emitter IDs select sand in the World 2 particle bank.
        lookup='u32 LookupSecondResourceFileId(void) {'
        assert s.count(lookup)==1
        s='extern "C" unsigned nx_newer;\n'+s.replace(lookup,lookup+'''
    if (nx_newer && gCurrentFlatItemIndex == 42)
        return FindSecondResourceRow(86)->mFileId;''')
        # The DS reuses an overlay address for a course callback and the
        # minigame palette allocator. Both functions coexist in the native build.
        s='#include "ov127/scene.h"\n'+s
        s=s.replace('(s32(*)(s32, s32)) RefreshRectIdAtWrapper',
                    '[](s32 size,s32 front){return (s32)AllocPaletteVramOffset(size,front);}')
    if p.name=='kind_overlays.cpp':
        s=s.replace('    AdvanceRandomState(&gByteExchangeRandomState.mStateWord);','    return AdvanceRandomState(&gByteExchangeRandomState.mStateWord);')
    if str(p)=='src/itcm/process.cpp':
        s=re.sub(r'\*\(Process\w+Fn \*\) g(\w+)Method',r'&Process::\1',s)
    # CodeWarrior materializes these constants, GCC would return dangling references.
    s=re.sub(r'const (\w+Fn)\s*&\s*(?=[\w:]+\()', r'\1 ',s)
    if p.name=='save_blocks.cpp':
        # Newer displays all collected Star Coins, including spent ones.
        a='            summaries->mTotalsDifference = ComputeTotalsDifference();'
        assert s.count(a)==1
        s='extern "C" unsigned nx_newer;\n'+s.replace(a,
            '            summaries->mTotalsDifference = nx_newer ? gSaveCache.mFirstLowBitTotal : ComputeTotalsDifference();')
    if p.name in ('save_blocks.cpp','sound_requests.cpp'):
        # Newer SoundGroups.s extends the archive and its invalid ID.
        s='extern "C" unsigned nx_newer;\n'+s.replace('gCurrentGroupId = 57;', 'gCurrentGroupId = nx_newer?59:57;')
        s=s.replace('if (groupId >= 57)', 'if (groupId >= (nx_newer?59:57))')
    if p.name=='sequence_archive_slot_control.c':
        s='extern unsigned nx_newer;\n'+s
        a='    if (!(gCurrentSeqNo == a && IsCurrentSeqHandleSet())'
        s=s.replace(a,'    if(nx_newer && a==27 && gCurrentSeqNo==27){StopCurrentSeqAndClearState(0);gCurrentSeqNo=-1;}\n'+a)
    if p.name=='sound_archive_item_loading.c':
        s='extern unsigned nx_demo,nx_intro_active;\nextern void *nx_title_effect(int),*nx_intro_effect(int);\n'+s
        a='    r = NNS_SndArcGetFileAddress(*k);'
        s=s.replace(a,'''    r = nx_demo==1 && seqArcNo==28 ? nx_title_effect(0) :
        nx_intro_active && seqArcNo==29 ? nx_intro_effect(0) : NNS_SndArcGetFileAddress(*k);''',1)
        a='    if (NNSi_SndArcLoadBank(bankNo, 6, NNSi_SndPlayerAllocHeap(playerNo, p), 0, &r) != 0) {'
        i=s.index(a,s.index('s32 StartSeqArc(void *handle,',s.index('s32 NNS_SndArcPlayerStartSeqArc(')))
        s=s[:i]+'''    if(nx_intro_active && seqArcNo==29)r=nx_intro_effect(1);
    else if(nx_demo==1 && seqArcNo==28)r=nx_title_effect(1);
    else '''+s[i:]
        a='    NNSi_SndPlayerStartSeq(p, seqArc +'
        s=s.replace(a,'''    extern unsigned nx_file_music;
    extern void nx_log(const char*,unsigned);
    if(nx_file_music)nx_log("Newer file effect",(seqArcNo<<16)|index);
    if(nx_intro_active)nx_log("Newer intro effect",(seqArcNo<<16)|index);
'''+a)
        s=s.replace('    NNSi_SndPlayerStartSeq(p, s +', '    extern void nx_scene_audio(int,void**,void**);\n    nx_scene_audio(seqNo,&s,&r);\n    NNSi_SndPlayerStartSeq(p, s +')
        # The native mixer uses bit 31 of the sequence offset to identify
        # standalone music sequences, including when an effect has offset 0.
        s=s.replace('s)->mUnk_18, 0, r);','s)->mUnk_18, 0x80000000u, r);')
    if p.name=='node_marker.cpp':
        # BG0 masks the secret branches. BG1 also draws the entire regular
        # route in blue, even when its exits are still closed.
        s=s.replace('void NodeTileWriter::InitTiles()', r'''
static void nx_route_colors(u32 paths) {
    const NodePositionTable &table = gNodePositionTables[RemapWorldIndex(gSaveCache.mWorldIndex)];
    if (!table.mPositions || !gCurrentNodes) return;
    u16 *layers[] = {SUB_BG0_SCR_U16(), SUB_BG1_SCR_U16()};
    volatile u16 *pal = SUB_BG_PLTT_VU16;
    // Spare palette in the course-select resource. Leave other art intact.
    for (int i=0; i<16; ++i) pal[192+i] = pal[i];
    pal[192+10] = 0x4a52;
    pal[192+2] = 0x6318;
    for (int layer=0; layer<2; ++layer) {
    u16 *map=layers[layer];
    for (int i=0; i<2048; ++i)
        if ((map[i] >> 12) == 0) map[i] |= 0xc000;
    int count = table.mPositionCount;
    if (count > gCurrentNodeCount) count = gCurrentNodeCount;
    for (int i=0; i<count; ++i) {
        const WorldMapNodeExit *exit = gCurrentNodes[i].mRecords;
        if (!exit) continue;
        for (int j=0; j<4 && exit[j].mDestinationNodeIndex!=WORLD_MAP_NODE_EXIT_LIST_END; ++j) {
            unsigned path = exit[j].mPathIndex;
            int dest = exit[j].mDestinationNodeIndex;
            if (dest>=count || path>=32 || !(paths & (1u<<path))) continue;
            NodePosition a=table.mPositions[i], b=table.mPositions[dest];
            // Marker origins precede their centres by 9 pixels, plus BG scroll.
            if (a.mX>b.mX) { int x=a.mX; a.mX=b.mX; b.mX=x; }
            if (a.mY>b.mY) { int y=a.mY; a.mY=b.mY; b.mY=y; }
            for (int y=(a.mY+10)/8; y<=(b.mY+16)/8 && y<16; ++y)
                for (int x=(a.mX+6)/8; x<=(b.mX+12)/8 && x<64; ++x) {
                    if (x<0 || y<0) continue;
                    u16 &tile=map[(x/32)*1024+y*32+x%32];
                    if ((tile>>12)==12) tile &= 0xfff;
                }
        }
    }
    }
}
void NodeTileWriter::InitTiles()''')
        s=s.replace('WriteSubBg0ScrTileIndicesForNewBits(flaggedMask);', 'WriteSubBg0ScrTileIndicesForNewBits(flaggedMask); nx_route_colors(flaggedMask);')
    if p.name=='kuribo.cpp':
        s=s.replace('{0x4000, 0, 0}};', '{0x4000}};')
    if p.name=='course_intro_screen.cpp':
        s=s.replace('gCourseIntroEntriesByWorld[','gCourseIntroEntriesByNodeKind[1+')
    if p.name=='animation_file.h':
        s=s.replace('#include "types.h"', '#include "types.h"\n#include "ov130/menu_widgets.h"')
        for cls in ('ModelFile','AnimationFile'):
            s=s.replace(f'{cls}(u32 a);',f'{cls}(u32 a) {{ Init{cls}AndReturn(this,a); }}')
            s=s.replace(f'~{cls}();',f'~{cls}() {{ Set{cls}IdGlobalAndReturnFile(this); }}')
    if p.name in ['zero_rotation.h','zero_vector.h','wiggler.h']:
        s=re.sub(r'(~?(?:WigglerTexturePatternAnimation|Ribbon)|~ZeroVector|~ZeroRotation)\((u32 a)?\);',r'\1(\2) {}',s)
    s=s.replace('inline Ribbon::Ribbon()', 'Ribbon::Ribbon()')
    if p.name=='registers.h':
        s=re.sub(r'^#define reg_CP_DIV_RESULT .*', '#define reg_CP_DIV_RESULT nx_div(0)',s,flags=re.M)
        s=re.sub(r'^#define reg_CP_DIV_RESULT_L .*', '#define reg_CP_DIV_RESULT_L ((u32)nx_div(0))',s,flags=re.M)
        s=re.sub(r'^#define reg_CP_DIVREM_RESULT_L .*', '#define reg_CP_DIVREM_RESULT_L ((u32)nx_div(1))',s,flags=re.M)
        s=re.sub(r'^#define reg_CP_SQRT_RESULT .*', '#define reg_CP_SQRT_RESULT nx_sqrt()',s,flags=re.M)
    # Only remap hardware addresses, not flags and game fixed-point constants.
    def remap(m):
        x=int(m[0],16)
        before=s[s.rfind('\n',0,m.start())+1:m.start()]
        if before.rstrip().endswith('&'):
            return m[0]
        if (p.name=='registers.h' or '*)' in before or '* )' in before or
            0x27e0000<=x<0x2800000 or 0x6000000<=x<=0x68a4000 and
            (('vram' in p.name or 'background_pointer' in p.name or 'VRAM' in before)
            or x in (0x6200000,0x6400000,0x6600000,0x6800000))):
            return hex(x+0x80000000)+'u'
        return m[0]
    s=re.sub(r'0x0?[24567][a-fA-F0-9]{6}\b',remap,s)
    if p.name=='irq_wake.cpp' or p.name=='halt_screen_and_irq_wait.cpp':
        s=s.replace('words[0x3fe] |= 1;', '').replace('wordBase[0x3fe] |= 1;', '')
    if p.name=='overlay_ids.h':
        s=re.sub(r'extern char (SDK_OVERLAY_OV(\d+)_ID)\[\];',lambda m:f'#define {m[1]} {int(m[2])}',s)
    if p.suffix in ('.cpp','.c'):
        s=pattern.sub(lambda m:m[1]+'\n    '+hooks[m[2]]+'\n}',s)
        s=prefix+s
    # Inline helpers in geometry_write.h and g3_state.h also issue commands.
    s=re.sub(r'\b(reg_G3_\w+|reg_G3X_GXFIFO)\s*=(?!=)\s*([^;]+);',r'nx_gx((unsigned)&\1, \2);',s)
    return s
