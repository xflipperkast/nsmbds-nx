"""Native shared-camera campaign hooks for the private build tree."""
from pathlib import Path
import hashlib, struct, subprocess

def unpack_obj(data):
    if data[0]!=16:raise ValueError('Expected LZ10 OBJ data')
    size=int.from_bytes(data[1:4],'little')
    src=iter(data[4:])
    out=bytearray()
    while len(out)<size:
        flags=next(src)
        for bit in range(7,-1,-1):
            if len(out)==size:break
            if flags&(1<<bit):
                pair=next(src)*256+next(src)
                for _ in range((pair>>12)+3):out.append(out[-1-(pair&4095)])
            else:out.append(next(src))
    return out

def model_data():
    base=Path(__file__).resolve().parents[1]/'decomp/extract'
    patch=base/'Wario and Waluigi models.xdelta'
    if not patch.exists():
        base=Path('decomp/extract')
        patch=base/patch.name
    if hashlib.sha256(patch.read_bytes()).hexdigest()!='58403d7d8611a8724990035608db642dd131ffc255d8d137872bed55b6b2e67e':
        raise ValueError('Unexpected Wario and Waluigi patch')
    tool=Path('tmp/usr/bin/xdelta3')
    rom=subprocess.check_output([str(tool) if tool.exists() else 'xdelta3','-dc','-s',base/'baserom_nsmb_usa.nds',patch])
    fat=struct.unpack_from('<I',rom,72)[0]
    cases=[]
    # Only the two bodies and their head variants. No levels, code, audio or menus.
    for i in (1876,1877,1878,1879,1881,1882,1883,1884,1885,1887):
        a,b=struct.unpack_from('<II',rom,fat+i*8)
        data=rom[a:b]
        if data[0]!=16 or data[5:9]!=b'BMD0': raise ValueError(i)
        cases.append('case %d: { static const unsigned char model[] __attribute__((aligned(4)))={%s}; return model; }'%
                     (0x76d1+i-1876,','.join(map(str,data))))
    def obj(index):
        a,b=struct.unpack_from('<II',rom,fat+8*index)
        return unpack_obj(rom[a:b])
    # The original 1P OBJ layout uses nine tiles per face and palette 7.
    icons=obj(2057)[118*32:136*32]+obj(2013)[224:256]
    return ('extern "C" const unsigned char nx_icons[]={'+','.join(map(str,icons))+'};\n'+
            'static const unsigned char *nx_model(unsigned id){switch(id){'+'\n'.join(cases)+'}return 0;}\n')

def adventure(p,s):
    bosses={'KoopaNew','KoopaJr','KoopaJrDemo','BossPackun','SandWorm','Bosspuku',
            'ThunderJugem','Chorotank','Kuribo'}
    if str(p).startswith(('src/ov013/','src/ov014/','src/ov015/','src/ov016/','src/ov017/',
                          'src/ov018/','src/ov019/','src/ov028/','src/ov040/')):
        for boss in bosses:
            a='s32 '+boss+'::TryInitOnCreate() {'
            if a in s:
                return 'extern "C" unsigned nx_boss;\n'+s.replace(a,a+'\n    nx_boss=1;')
    if p.name=='tile_contact.cpp':
        # The first entrant already resolved the shared slot's destination.
        a='        if (ResolveEntryAtPositionForSlot(position->x, position->y + 0x1000, mOwnerSlot) != 0) {'
        assert s.count(a)==1
        return 'extern "C" int nx_same_door(int,int);\n'+s.replace(a,'''        if(nx_same_door(position->x,position->y))
            return gDoorEntranceResultByTileValue[tileValue & 0xff];
'''+a)
    if p.name=='course_entries.cpp':
        a='u32 ResolveEntryAtPositionForSlot(s32 positionX, s32 positionY, s32 slot) {'
        return 'extern "C" int nx_entry_locked();\n'+s.replace(a,a+'\n    if(nx_entry_locked())return 0;')
    if p.name=='goal_flag.cpp':
        a='    mCollider.SetupCollider(this, &gGoalFlagColliderParams, 0);'
        s=s.replace(a,a+'''
    if(nx_party)mCollider.mParams.mContactCallback=nx_pole_contact;''')
        a='BOOL GoalFlag::TryStartGrabAndAward() {'
        s=s.replace(a,'''extern "C" unsigned nx_party;
extern "C" void *nx_players[4];
extern "C" void nx_party_finish(unsigned);
static Collider *nx_touched_pole;
static unsigned nx_grabber;
static void nx_pole_contact(Collider *pole,Collider *actor){
    for(unsigned i=0;i<nx_party;i++)
        if(actor->mOwner==nx_players[i]){
            if(((SlotPlayer*)actor->mOwner)->mActionsBlocked)return;
            nx_touched_pole=pole;
            nx_grabber=i;
        }
}
'''+a)
        a='        mGrabSlot = mCollider.mContactSlot;'
        s=s.replace(a,'''        unsigned winner=(unsigned)mCollider.mContactSlot;
        if(nx_party){
            if(nx_touched_pole!=&mCollider || nx_grabber>=nx_party || !nx_players[nx_grabber])return FALSE;
            winner=nx_grabber;
        }
        mGrabSlot = nx_party?0:winner;''')
        s=s.replace('SlotPlayer *player = GetObjectBySlot(mGrabSlot);',
                    'SlotPlayer *player = nx_party?(SlotPlayer*)nx_players[winner]:GetObjectBySlot(mGrabSlot);',1)
        a='            gCourseEndFlags |= 1 << mGrabSlot;'
        return s.replace(a,a+'\n            if(nx_party)nx_party_finish(winner);')
    if p.name=='course_scene.cpp':
        a='        gCourseFrames += 1;'
        s='extern "C" void nx_entry_tick();\nextern "C" void nx_finish_tick();\n'+s.replace(a,a+'\n        nx_entry_tick();',1)
        a='    if (gCourseEndFlags & 0x10) {'
        s=s.replace(a,'    nx_finish_tick();\n'+a)
        a='s32 CourseScene::Release() {'
        return 'extern "C" void nx_party_end(unsigned);\n'+s.replace(a,a+'\n    nx_party_end(gCourseEndFlags);')
    if p.name=='reactive_object.cpp':
        # These score paths only carry the shared DS slot. Route a 1-Up
        # to the closest active character at the original award position.
        return 'extern "C" int nx_guest_life(int,int);\n'+s.replace(
            '        AddLifeToSlot(slot);',
            '        if(!nx_guest_life(position->x,position->y))AddLifeToSlot(slot);')
    if p.name=='tile_map_view_display_layers.cpp':
        a='void Upload1PGameInSubObjGraphics(void) {'
        s='extern "C" void nx_hud_data(const void*,const void*);\n'+s.replace(a,a+'\n    nx_hud_data(gSubObjGraphicsData,gSubObjPaletteData);')
        a='            RefreshViewCenter(&viewCenter, i);'
        return 'extern "C" int nx_party_focus(int,int*);\n'+s.replace(a,'''
            int playerX=viewCenter.x;
            if(!i && !gViewScrollMode && !gDeathStartedForScroll[0] &&
               !gHorizontalToTargetActive && gPathScrollNextPointIndex[0]<2)
                viewCenter.x=nx_party_focus(viewCenter.x,&gZoom[0]);
'''+a).replace('            ActivateRegionPartAtPlayer(&viewCenter, i);',
                '            viewCenter.x=playerX;\n            ActivateRegionPartAtPlayer(&viewCenter, i);')
    if p.name not in ('file_loading.cpp','slot_players.cpp','slot_player.cpp','slot_player_state.cpp','character_model.cpp','title_menu.cpp'):
        return s
    if p.name=='file_loading.cpp':
        a='void *LoadCompressedFileToHeap(u32 fileId) {'
        return model_data()+s.replace(a,a+'''
    if(const unsigned char *data=nx_model(fileId)){
        void *out=AllocFromCurrentHeap(GetUncompressedSize((u32*)data));
        if(out)UncompressToHalfwords((void*)data,out);
        return out;
    }''')
    s='''extern "C" unsigned nx_party,nx_skin,nx_pads[4],nx_lives[4];
extern "C" unsigned nx_dead,nx_held,nx_leader,nx_powers[4];
extern "C" unsigned nx_roster[4],nx_dying[4];
extern "C" unsigned nx_mode(unsigned);
extern "C" void nx_title(unsigned);
extern "C" void *nx_players[4];
static unsigned nx_model_id(unsigned id){return nx_skin ? (id&65535)+0x7000 : id;}
'''+s
    if p.name=='title_menu.cpp':
        a='void TitleMenu::AdvanceMenuSelectionInput() {'
        s='extern "C" unsigned nx_mode_step;\n'+s.replace(a,a+'\n    nx_party=nx_mode_step=0;')
        a='        mStep = 2;\n        gIsMenuSelectionConfirmed = 0;'
        s=s.replace(a,a+'''
        if(nx_party && gPreviousKind==6){
            gMenuSelected=0;
            mStep=3;
            gIsMenuSelectionConfirmed=1;
        }''',1)
        a='LoadCompressedFileInto(FILE_UISTUDIO_UI_O_MENU_TITLE_O_D_NCG_BIN, SUB_OBJ_VRAM_PTR);'
        assert a in s
        s=s.replace(a,a+'\n    nx_title((unsigned)SUB_OBJ_VRAM_PTR);')
    if p.name=='slot_players.cpp':
        a='    if (GetSlotCount() == 1) {'
        s=s.replace(a,'    if (!nx_party && GetSlotCount() == 1) {',1)
        s=s.replace('    LoadTwoMatTextureParams();','''    if(nx_party){
        nx_skin=1;
        for(unsigned k=0;k<nx_party;k++){
            if(nx_roster[k]==2)LoadLuigiMatTextureParams();
            if(nx_roster[k]==3)LoadMarioMatTextureParams();
        }
        nx_skin=0;
    }
    LoadTwoMatTextureParams();''',1)
        import re
        s=re.sub(r'AcquireHeapFileInActiveSlots\((0xc52[0-9a-f]06d[12346789ac]),',r'AcquireHeapFileInActiveSlots(nx_model_id(\1),',s)
        s='static unsigned guestPal[16],guestTex[40];\n'+s
        for array,guest in [('gMatTexPlttBaseTable','guestPal'),('gMatTexImageParamTable','guestTex')]:
            s=s.replace('return '+array+'[index];','return nx_skin ? '+guest+'[index] : '+array+'[index];')
            value='plttBase' if guest=='guestPal' else 'imageParam'
            assign=array+'[index] = '+value+';'
            s=s.replace(assign,'if(nx_skin) '+guest+'[index] = '+value+'; else '+assign)
        a='void CreateSlotObject(u32 slotIndex, u32 character, u32 paramUpperBits, Vector *position, Rotation *rotation) {'
        s=s.replace(a,a+'''
    if(nx_party && !slotIndex){
        nx_held=15;
        nx_leader=0;
        while(nx_leader<nx_party && (nx_dead&(1u<<nx_leader)))++nx_leader;
        if(nx_leader==nx_party){nx_dead=0;nx_leader=0;}
        // Keep the campaign's slot, camera and save owned by the leader.
        // Bits 8 and 9 are free between the character and speed fields.
        for(unsigned i=0;i<nx_party;i++){
            Vector spawn=*position;
            if(!(paramUpperBits>>24))spawn.x+=i*16*4096;
            nx_dying[i]=0;
            unsigned type=(nx_roster[i]==1 || nx_roster[i]==2);
            nx_players[i]=CreateWithStartValues(gSlotPlayerObjectIds[type],
                (paramUpperBits&~1023u)|(i<<8)|(type<<4),&spawn,rotation,NULL,NULL);
            if(i==nx_leader)gObjectBySlot[0]=(SlotPlayer*)nx_players[i];
        }
        return;
    }''')
    if p.name=='character_model.cpp':
        # The death pose selects a separate uncapped head in the patch.
        # Keep the animated body and use the capped head and palette.
        a='partModel = modelSet->mPartModels[mPartIndex];'
        s=s.replace(a,'if(nx_skin && mPartIndex==CHARACTER_MODEL_PART_HIGH)mPartIndex=CHARACTER_MODEL_PART_NO_FLAGS;\n    '+a)
        # Both patch files use a bare head for small forms. Use the capped
        # model and its matching palette while keeping the small body.
        a='modelIndex = gPartModelIndexByCharacterSet[mCharacterIndex][i];'
        s=s.replace(a,a+'\n                if(nx_skin && j==0)modelIndex=0;')
        s=s.replace('gPartNoFlagsTexPlttBaseIndices[mCharacterIndex][mBodyIndex]',
                    'gPartNoFlagsTexPlttBaseIndices[mCharacterIndex][nx_skin?0:mBodyIndex]')
        for name in ('gBodyModelFileIdByCharacter[mCharacterIndex]','gPartModelFileIdByCharacter[mCharacterIndex][j]'):
            s=s.replace('FindSlotFileData('+name+')','FindSlotFileData(nx_model_id('+name+'))')
    if p.name=='slot_player_state.cpp':
        # When the last survivor falls, charge the player who fell, then
        # use the original course-failure path with the remaining team lives.
        a='    if (mLifeRemoved == 0) {'
        i=s.index(a,s.index('BOOL SlotPlayerState::RemoveLifeOnce() {'))
        j=s.index('        mLifeRemoved = 1;',i)
        s=s[:i]+'''    if (mLifeRemoved == 0) {
        s32 slot = mOwnerSlot;
        u32 livesRemaining;
        if(nx_party){
            unsigned index=(mCreationParam>>8)&3;
            if(!index)RemoveLifeFromSlot(0);
            else if(nx_lives[index])--nx_lives[index];
            livesRemaining=0;
            nx_dead=0;
            for(unsigned k=0;k<nx_party;k++){
                unsigned left=k?nx_lives[k]:GetSlotLivesRemaining(0);
                if(!left)nx_dead|=1u<<k;
                livesRemaining+=left;
            }
        }else livesRemaining=RemoveLifeFromSlot(slot);
'''+s[j:]
        a='void SlotPlayerState::RecordPowerForSlot() {'
        i=s.index(a)
        j=s.index('\n}',i)
        record=s[i:j].replace('    s32 slot = mOwnerSlot;\n','').replace('SetSlotPower(slot, ','savePower(')
        assert record.count('savePower(')==3
        s=s[:i]+record.replace(a,a+'''
    auto savePower=[this](s8 value){
        unsigned index=(mCreationParam>>8)&3;
        if(nx_party && index)nx_powers[index]=(nx_dead&(1u<<index))?0:value;
        else SetSlotPower(mOwnerSlot,value);
    };''')+s[j:]
        a='void SlotPlayerState::RefreshInputBits() {'
        s=s.replace(a,a+'''
    unsigned guest=(mCreationParam>>8)&3;
    if(nx_party && guest){
        unsigned keys=nx_pads[guest]&0xff3;
        mPressedBits=keys&~mDownBits;
        mDownBits=keys;
        return;
    }''')
    if p.name=='slot_player.cpp':
        s='''extern "C" unsigned nx_skin,nx_party,nx_roster[4];
struct NxSkinScope {
    unsigned previous;
    NxSkinScope(unsigned param):previous(nx_skin){nx_skin=nx_party && nx_roster[(param>>8)&3]>=2;}
    ~NxSkinScope(){nx_skin=previous;}
};
'''+s
        for a in ('BOOL SlotPlayer::TryCreateModelsOrLocateTexture() {','void SlotPlayer::DrawModel(BOOL drawFlag) {'):
            s=s.replace(a,a+'\n    NxSkinScope skin(mCreationParam);')
        a='    slotPlayer->mPower = GetSlotPower(slotPlayer->mOwnerSlot);'
        assert s.count(a)==1
        s=s.replace(a,'''    unsigned member=(mCreationParam>>8)&3;
    slotPlayer->mPower=nx_party && member?nx_powers[member]:GetSlotPower(slotPlayer->mOwnerSlot);''')
        # Both colliders get a callback. Resolve the pair once in roster order
        # because all Adventure players share campaign slot zero.
        a='    s32 firstHalfOverlapColumn = self->mHalfOverlapColumns[0];'
        assert s.count(a)==1
        s=s.replace(a,'''    if(nx_party){
        unsigned i=(firstObject->mCreationParam>>8)&3,j=(secondObject->mCreationParam>>8)&3;
        if(i>=j || firstObject!=nx_players[i] || secondObject!=nx_players[j] ||
           (nx_dead&((1u<<i)|(1u<<j))))return;
    }
'''+a)
        # Skip vertical player contact before power reactions or a head bounce.
        a='    gContactSide = firstObject->ComputeContactSide(secondObject);'
        assert s.count(a)==1
        s=s.replace(a,a+'''
    if ((gContactSide == SLOT_PLAYER_CONTACT_SIDE_Y_LESS ||
         gContactSide == SLOT_PLAYER_CONTACT_SIDE_Y_GREATER) &&
        ((firstObject->mContactFlags | secondObject->mContactFlags) & SLOT_PLAYER_CONTACT_CENTER_UNDER_SURFACE))
        return;''')
        i=s.index('BOOL SlotPlayer::AdvanceEnterPipeDown(')
        s=s[:i]+Path(__file__).with_name('party.inc').read_text()+'\n'+s[i:]
        for action in ('AdvanceEnterPipeDown','AdvanceEnterPipeUp','AdvanceEnterPipeLeft','AdvanceEnterPipeRight','StartEnterDoor'):
            i=s.index('SlotPlayer::'+action+'(')
            j=s.index('RequestPauseOtherSlotObjects();',i)
            assert j<s.index('\n}',i)
            call='party_enter(this,true)' if action=='StartEnterDoor' else 'party_enter(this)'
            s=s[:j]+'if(nx_party)'+call+';else '+s[j:]
        a='void SlotPlayer::StartEntranceOrEndLevel(s32 unusedValue) {'
        s=s.replace(a,a+'''
    if(nx_party && passage.owner){
        if(this!=passage.owner){
            if(passage.door){
                mCollider.RemoveFromColliderList();
                mIsVisible=0;
                passage.inside|=1u<<((mCreationParam>>8)&3);
#ifndef __aarch64__
                nx_log("door joined",passage.inside);
#endif
            }
            return;
        }
        if(passage.ticks){
            passage.ready=true;
            mCollider.RemoveFromColliderList();
            mIsVisible=0;
            return;
        }
        passage.ready=false;
        RequestPauseOtherSlotObjects();
    }''')
        a='void SlotPlayer::StartActionByEntranceType(u8 entranceType) {'
        s=s.replace(a,a+'''
    if(nx_party && passage.owner==this){
        passage={};
        for(unsigned i=0;i<nx_party;i++){
            SlotPlayer *p=party_player(i);
            if(!p || p==this || (nx_dead&(1u<<i)))continue;
            p->mPos=mPos;
            p->mContainingRectId=mContainingRectId;
            p->mVelocity.x=p->mVelocity.y=p->mMoveSpeed=0;
            p->mPaused=0;
            p->mIsVisible=1;
            p->mActionFlags&=~PLAYER_FLAG_HIDDEN;
            p->StartAnimationByEntranceType(entranceType);
            p->SetupByEntranceType(entranceType);
            p->StartActionByEntranceType(entranceType);
        }
    }''')
        a='    SetActionFunc(HandlerForGroup1(HANDLER_ADVANCE_DEATH_AT_FIXED_DEPTH), 0);'
        s=s.replace(a,'    if(nx_party && party_recover(this,true))return;\n'+a)
        i=s.index('    if ((mStatusFlags & PLAYER_FLAG_ROUND_WON) == 0)',s.index('BOOL SlotPlayer::TryStartDamageReaction('))
        s=s[:i]+'''    if(nx_party && (mPower==0 || mPower==SLOT_PLAYER_STATE_POWER_TINY) &&
       party_recover(this,false))return TRUE;
'''+s[i:]
        a='SlotPlayer::~SlotPlayer() {'
        s=s.replace(a,a+'''
    unsigned index=(mCreationParam>>8)&3;
    if(passage.owner==this)passage={};
    if(nx_players[index]==this)nx_players[index]=NULL;''')
        a='BOOL SlotPlayer::AdvanceOnExecute() {'
        s=s.replace(a,a+'''
#ifndef __aarch64__
    extern int nx_party_y[4];
    if(nx_party)nx_party_y[(mCreationParam>>8)&3]=mPos.y;
#endif
    unsigned guest=(mCreationParam>>8)&3;
    if(nx_party && ((passage.owner==this && passage.ready) || (passage.inside&(1u<<guest))))return TRUE;
    if(nx_party && (nx_dead&(1u<<guest))){
        mCollider.RemoveFromColliderList();
        if(nx_dying[guest]){
            if(!mPaused)party_animate_death(this,guest);
            return TRUE;
        }
        mIsVisible=0;
        if(!mPaused)party_rejoin(this,guest,(guest?nx_pads[guest]:nx_keys)&1);
        return TRUE;
    }''')
        a='    mPathProgressTracker.RefreshSlotProgress();'
        s=s.replace(a,'''    if(nx_party)party_contacts(this,(mCreationParam>>8)&3);
'''+a)
        s+='\n#ifndef __aarch64__\nint nx_party_y[4];\n#endif\n'
    return s
