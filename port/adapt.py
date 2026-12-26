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
        # Commit all three for this camera before switching to the other one.
        s='extern "C" unsigned nx_match,nx_course;\n'+s
        s=s.replace('        SuspendUntilIrqCountThenCallback();','''        bool split=nx_match==1 && nx_course;
        if(split)WriteBgScrollThenBuildAndUploadOam();
        SuspendUntilIrqCountThenCallback();''')
        s=s.replace('        WriteBgScrollThenBuildAndUploadOam();','        if(!split)WriteBgScrollThenBuildAndUploadOam();')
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
        s='extern "C" void nx_marker(int,int);\n'+s
        s='extern "C" unsigned nx_match,nx_margin;\n'+s.replace('gOwnParticipantIndex','gCurrentSlot')
        # Refill the visible span for the active camera. Include an extra
        # column at either edge for unaligned scroll and tile updates.
        anchor='    AdvanceBg2ScreenFillAndLineScroll(currentSlot);'
        s=s.replace(anchor,anchor+'''
    if(nx_match==1 && !gMirrorTransitionState){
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
    s32 cursor=left-pad,end=left+width+pad;
    while(cursor<end){
        s32 next=(cursor&~0xffff)+0x1b0000;
        if(next>end)next=end;
        gViewLeft[slot]=cursor;
        gViewWidth[slot]=next-cursor;
        RefreshQuadGridCells(slot);
        DrawQuadGrid(slot);
        cursor=next;
    }
    gViewLeft[slot]=left;
    gViewWidth[slot]=width;''')
    if p.name=='tile_map_view_ov000.cpp':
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
        s='extern "C" unsigned short nx_split_tiles[];\n'+s
        anchor='u16 *TileMapView::GetBg2ScreenEntryPtr(u16 pixelX, u16 pixelY) {'
        s=s.replace(anchor,'''// The shortest arena wraps after 512 pixels. Its two visible
// copies must fetch the same animated blocks and pipes.
static unsigned nx_quad_bank(unsigned x){
    return nx_match==1 ? (x & (gWrapMask>>12) & 0x200)<<1 : 0;
}
'''+anchor+'''
    if(nx_match==1 && gMirrorTransitionState<4)
        return nx_split_tiles+((pixelX&0x3f8)>>3)+((pixelY&0x1f8)<<4);''')
        s=s.replace('gQuadGridCellValues = (u8 *) AcquireHeapBlockInActiveSlots(0x400);',
                    'gQuadGridCellValues = (u8 *) AcquireHeapBlockInActiveSlots(nx_match==1?0x800:0x400);')
        s=s.replace('i < 0x400; i++) {\n        gQuadGridCellValues[i]',
                    'i < (nx_match==1?0x800:0x400); i++) {\n        gQuadGridCellValues[i]')
        for base in ('cellIndexBase','cellIndex'):
            anchor='cellIndex = '+base+' + ((pixelX & 0xf0) >> 4);'
            s=s.replace(anchor,anchor[:-1]+' + nx_quad_bank(pixelX);')
        s=s.replace('[column & 0x100];','[(column & 0x100) + nx_quad_bank(column)];')
    if p.name=='tile_map_view_display_layers.cpp':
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
            s='extern "C" void nx_world_ui(int,const u8*);\n'.replace('u8','unsigned char')+s
            a='s32 WorldMapScene::AdvanceOnExecute() {\n    UpdateSlotInputBits();'
            s=s.replace(a,a+'''
    static int browse=-1;
    if(nx_newer){
        unsigned pressed=gParticipantInputBits[gOwnParticipantInputIndex].mPressedBits;
        if(browse<0 && (pressed&4) && gIsWorldTouchEnabled && !gIsEnterPending){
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
                nx_world_ui(-1,0);
                return 1;
            }
        }
        if(browse>=0){
            nx_world_ui(browse,&gSaveCache.mFirstEntryFlags.mFlagsByEntry[0][0]);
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
        s='extern "C" int nx_course_anim();\n'+s
        s=s.replace('if (OS_GetTick() - mStartTick > 0xee8f6)', 'if (nx_newer ? nx_course_anim() : OS_GetTick() - mStartTick > 0xee8f6)')
        a='s32 CourseIntroScreen::TryInitOnCreate() {'
        s=s.replace(a,a+'''
    if(nx_newer)nx_ui(3,(gSaveCache.mWorldIndex*24+gNodeKind) |
        (GetSlotLivesRemaining(0)<<8) | (GetSlotCharacter(0)==1?32768:0));''')
        s=s.replace('    gSoundRequestBlockFlags &= ~1;', '    nx_ui(0,0);\n    gSoundRequestBlockFlags &= ~1;')
    if p.name in ('peach.cpp','title_koopajr.cpp') and 'ov009' in str(p):
        s='extern "C" unsigned nx_newer,nx_opening;\n'+s
        peach=p.name=='peach.cpp'
        if not peach:
            s=s.replace('FILE_ENEMY_KOOPAJR_TTL_NSBCA','(nx_newer?0x57d:FILE_ENEMY_KOOPAJR_TTL_NSBCA)')
        model='mPeachNsbmdAndPeachTtlNsbca' if peach else 'mKoopajrDemoNsbmdAndKoopajrTtlNsbca'
        name='Peach' if peach else 'TitleKoopajr'
        a='s32 '+name+'::AdvanceOnExecute() {'
        s=s.replace(a,a+'''
    if(nx_opening){
        if(mStateNumber!=-1)MODEL.StartAnimation(ANIM,0,0x1000,0);
        mStateNumber=-1;
        mPos.x=((int)nx_opening*3-144)*4096;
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
        s=s.replace(a,a+'\n    if(nx_newer){AcquireHeapFileInActiveSlots(0x6e4,1);AcquireHeapFileInActiveSlots(0x6e1,1);}')
    if p.name=='title_character_model.cpp':
        s='extern "C" unsigned nx_newer;\n'+s
        s=s.replace('FindSlotFileData(tableRow->mFileId);','''FindSlotFileData(nx_newer && animationIndex==2?(mCharacterIndex?0x6e1:0x6e4):tableRow->mFileId);
    if(nx_newer && animationIndex==2)fileAnimationIndex=0;''')
        s=s.replace('tableRow->mAnimationSpeed, startFrame','nx_newer && animationIndex==2?0x1500:tableRow->mAnimationSpeed, startFrame')
    if p.name=='title_character.cpp':
        s='extern "C" unsigned nx_runners,nx_opening;\n'+s
        s=s.replace('if (mCreator->mChildrenHidden != 0)', 'if (!nx_runners && mCreator->mChildrenHidden != 0)')
        a='s32 TitleCharacter::AdvanceOnExecute() {'
        s=s.replace(a,a+'''
    if(nx_runners || nx_opening){
        int luigi=mCreationParam&1;
        int x=luigi?92:156;
        int anim=2;
        if(nx_opening){
            int dt=(int)nx_opening-120;
            x=(luigi?44:60)+(dt>0?dt*3:0);
            if(dt<=0)anim=0;
        }
        if(mModel.mAnimationIndex!=anim)mModel.StartAnimation(anim,0);
        mRotation.mAngleY=0x3000;
        mScale.x=mScale.y=mScale.z=nx_opening?0x1800:0x1d00;
        mPos.x=x*4096;
        mPos.y=-0xa0000;
        mPos.z=0;
        mModel.AdvanceAnimation();
        return TRUE;
    }''')
    if p.name=='title_menu.cpp':
        s='''extern "C" unsigned nx_runners,nx_opening,nx_file_music,nx_keys;
extern "C" void nx_title_frame(unsigned),nx_file_frame(unsigned),nx_story_frame(unsigned);
extern "C" int nx_title_can_enter();
'''+s
        s=s.replace('void TitleSequence::AdvanceNoInputFrames() {','void TitleSequence::AdvanceNoInputFrames() {\n    if(nx_newer)return;')
        s=s.replace('    mLogo.Draw();','    if(!nx_newer)mLogo.Draw();')
        s=s.replace('    mScrollOffset += mScrollSpeed;', '''    if(nx_runners){
        // Keep parallax layers independent when the 512px foreground wraps.
        static unsigned distance;
        distance+=0x2000;
        gBgScrollBaseX[2]=distance&0x1fffff;
        gBgScrollBaseX[3]=(distance/5)&0x1fffff;
        gBgScrollBaseY[2]=gBgScrollBaseY[3]=0x120000;
        return;
    }
    mScrollOffset += mScrollSpeed;''')
        a='s32 TitleMenu::Release() {'
        s=s.replace(a,a+'\n    nx_runners=nx_opening=nx_file_music=0; nx_ui(0,0);')
        a='s32 TitleMenu::AdvanceOnExecute() {'
        assert a in s
        s=s.replace(a,a+'\n'+Path(__file__).with_name('newer_menu.inc').read_text())
        s=s.replace('s32 TitleMenu::DrawObject() {','s32 TitleMenu::DrawObject() {\n    if(nx_newer && (mCreationParam || mState<2 || !mStep))return 1;')
        s=s.replace('mFirstCharacterIndex = gCharacterIndex;', 'mFirstCharacterIndex = nx_newer?0:gCharacterIndex;')
    if p.name=='sound_requests.cpp':
        s='extern "C" unsigned nx_newer;\n'+s.replace('#define SOUND_HEAP_SIZE 0xc0000','#define SOUND_HEAP_SIZE (nx_newer?0x180000:0xc0000)')
    if p.name=='reactive_object.cpp':
        # Newer reserves sprite rows 1..19 for its own actors. Vanilla's
        # unused rows alias SlotPlayer and must never create player clones.
        s='extern "C" unsigned nx_newer;\n'+s
        for index in ('kindIndex','entry->mKindIndex'):
            a='if (gProcessKindsByKindIndex['+index+'] == 0x145)'
            s=s.replace(a,'if(nx_newer && '+index+'<20)return NULL;\n    '+a)
        i=s.index('BOOL ResolveTileStrike(')
        s=s[:i]+Path(__file__).with_name('newer_blocks.inc').read_text()+'\n'+s[i:]
        a='    u32 unwrappedPosX = posX;'
        s=s.replace(a,'    if(nx_newer && nx_strike_triple(posX>>12,-(posY>>12),valueAtBit18))return TRUE;\n'+a,1)
        a='if(nx_newer && entry->mKindIndex<20)'
        s=s.replace(a,'if(nx_newer && entry->mKindIndex==6)nx_triple(entry,entryFlags);\n    '+a)
    if p.name=='tile_map_view_ov000.cpp':
        a='void TileMapView::LoadFilesAndUploadBgPalettes() {'
        s='extern "C" void nx_reset_triples();\n'+s.replace(a,a+'\n    nx_reset_triples();')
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
        s='extern "C" int nx_pair(void);\n'+s.replace('mSelectedOpponentKind = pressedIndex;',
            'if(pressedIndex==0 && !nx_pair())return;\n            mSelectedOpponentKind = pressedIndex;')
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
        s='extern "C" unsigned nx_margin;\n'+s.replace(w,'('+w+'+2*'+pad+')').replace(x,'('+x+'-'+pad+')')
    if str(p)=='src/ov008/world_map.cpp':
        # OS_SPrintf walks the original ARM stack. Format the only game
        # call directly so each road uses its own material on AArch64.
        s=s.replace('OS_SPrintf((char *) nameBuffer, "move%02d", i);',
                    'const char pathName[] = "move00"; for(int k=0;k<7;k++) nameBuffer[k]=pathName[k]; nameBuffer[4]+=i/10; nameBuffer[5]+=i%10;')
    if str(p)=='src/ov000/course_scene.cpp':
        s='extern "C" unsigned nx_course;\n'+s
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
    if p.name=='emitter_managers.cpp':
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
    if p.name=='sequence_archive_slot_control.c':
        s='extern unsigned nx_newer;\n'+s
        a='    if (!(gCurrentSeqNo == a && IsCurrentSeqHandleSet())'
        s=s.replace(a,'    if(nx_newer && a==27 && gCurrentSeqNo==27){StopCurrentSeqAndClearState(0);gCurrentSeqNo=-1;}\n'+a)
    if p.name=='sound_archive_item_loading.c':
        a='    NNSi_SndPlayerStartSeq(p, seqArc +'
        s=s.replace(a,'''    extern unsigned nx_file_music;
    extern void nx_log(const char*,unsigned);
    if(nx_file_music)nx_log("Newer file effect",(seqArcNo<<16)|index);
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
