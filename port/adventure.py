"""Native shared-camera campaign hooks for the private build tree."""
from pathlib import Path
import hashlib, re, struct, subprocess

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

# 24x24 profile portraits. Waluigi then Wario, sharing one DS OBJ palette.
def party_icons():
    rows="""........................
..........QQRRR.........
........QQRRSSSH........
.......QQRRSHHHHH.......
......QQRRSSHSSSH.......
......QQRRSSHHHSH.......
.....IQQQRRRRHHSH.......
.....IQQQQRRRRRRRRR.....
....IIQQQQQQQRRRQQQQI...
....IQQQQQIIJJHHKKKKI...
....IKKKIIJGEEEGJI......
...JIIKKIGEEHKKKJ.......
...JCIIKJGCEEHIKG.......
...JECKIIGCEHJIFCCCG....
...JGCKIKJGEHIIACEECCG..
...JGEGIKICCGKIAFCCCAA..
....JJJIIKKIIKKJAAAAI...
......JIIJIKKKKKIKK.....
.......IIJGIIKKKI.......
........IJGCEHHGJ.......
.........IJGCCEGI.......
..........IIJGCGJ.......
............IIJJ........
........................
........................
..........VVWWWV........
........VVWWWHHHV.......
......IVVWWHHPHHHPH.....
.....IVVWWWHHPHPHPH.....
....IVVVWWWWHHPHPHH.....
....IVVVVWWWWWWWWV......
...IIVVVVVVWWWWWWWWWV...
...IIIVVVVVVVVVVVVVVVI..
...IIIKKKIIJJJHHKKKKKI..
...IKKKKIJCEEJGGII......
..JGIKKKIGEEHKKKKG......
..JECIKKJCEEHJIKCGGG....
..JEEGIKKICEHIIACCECCG..
..JGEJIKKJGGKIAFCEECCG..
..JGJJIIKKIIKKAFFCCAAI..
...IJGCIKKKKKKKIAAAII...
..JGEECGIKKIKKKKKKKI....
..JGCEEGGJHHIIKIIHIJ....
...JGCEEGJHHHHHHHJGJ....
....JJGCCGGJJJJJGCI.....
......IIJGGCCCCGGJ......
.........IIIIJJJI.......
........................""".splitlines()
    colors='.AIJKGHECFPQRSVW'
    rgb=(0,0xa03830,0x704028,0x806860,0x280000,0xc89070,0xe8e0c0,0xf8c098,
         0xe89880,0xe85050,0x3038a8,0x381868,0x6828a8,0xa058d8,0xc08810,0xffe028)
    tiles=bytearray(576)
    assert len(rows)==48 and all(len(row)==24 for row in rows)
    for y,row in enumerate(rows):
        for x,key in enumerate(row):
            tile=((0,1,4),(2,3,5),(6,7,8))[y%24//8][x//8]+9*(1-y//24)
            tiles[32*tile+y%8*4+x%8//2]|=colors.index(key)<<(4*(x%2))
    return tiles+struct.pack('<16H',*((v>>19)|((v>>11&31)<<5)|((v>>3&31)<<10) for v in rgb))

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
    icons=party_icons()
    # Same 24x24 OBJ faces as the life HUD, in roster order.
    vanilla=(base/'baserom_nsmb_usa.nds').read_bytes()
    fat=struct.unpack_from('<I',vanilla,72)[0]
    rom=vanilla
    originals=obj(2057)[118*32:136*32]+obj(2013)[224:256]
    faces=[]
    for source,index in ((originals,0),(originals,1),(icons,1),(icons,0)):
        palette=struct.unpack_from('<16H',source,576)
        for y in range(24):
            for x in range(24):
                tile=((0,1,4),(2,3,5),(6,7,8))[y//8][x//8]+9*index
                value=source[tile*32+y%8*4+x%8//2]>>(4*(x%2))&15
                faces.append((palette[value]|32768) if value else 0)
    return ('extern "C" const unsigned short nx_faces[]={'+','.join(map(str,faces))+'};\n'+
            'extern "C" const unsigned char nx_icons[] __attribute__((aligned(4)))={'+','.join(map(str,icons))+'};\n'+
            'static const unsigned char *nx_model(unsigned id){switch(id){'+'\n'.join(cases)+'}return 0;}\n')

# Party members share one DS slot. Preserve the actor across synchronous
# block creation and pickup callbacks, including nested calls and early exits.
item_context = '''
extern "C" unsigned nx_party,nx_reserve[4],nx_dead,nx_pads[4];
extern "C" void *nx_players[4],*nx_item_actor;
struct PartyItemActor {
    void *previous;
    PartyItemActor(void *actor):previous(nx_item_actor){if(nx_party)nx_item_actor=actor;}
    ~PartyItemActor(){nx_item_actor=previous;}
};
static unsigned item_member(){
    for(unsigned i=1;i<nx_party;i++)if(nx_item_actor && nx_players[i]==nx_item_actor)return i;
    return 0;
}
'''

def adventure(p,s):
    if p.name in ('course_scene.cpp','slot_player.cpp','slot_player_state.cpp'):
        header=Path(__file__).with_name('cheats.h').read_text()
        s=header.replace('#include "cheats.def"',Path(__file__).with_name('cheats.def').read_text())+'\n'+s
    # Forward the actual player from each enemy callback. mContactSlot is
    # still the campaign slot, so a lookup there would bounce the leader.
    if 'ResolveStompContact(' in s:
        if p.name in ('reactive_object.h','reactive_object.cpp'):
            s=s.replace('ResolveStompContact(Collider *collider,',
                        'ResolveStompContact(SlotPlayer *stomper, Collider *collider,')
            s=s.replace('ownObject->ResolveStompContact(ownCollider,',
                        'ownObject->ResolveStompContact(otherObject, ownCollider,')
        else:
            def forward_player(m):
                return m[0].replace('ResolveStompContact(', 'ResolveStompContact('+m[1]+', ')
            s=re.sub(r'^\w+ \w+::\w+\(Collider \*\w+, SlotPlayer \*(\w+)\) \{.*?(?=^\w+ \w+::|\Z)',
                     forward_player,s,flags=re.M|re.S)
    if str(p)=='src/ov008/load_files_and_mat_texture_params.cpp':
        return '#include "main/slot_players.h"\nextern "C" unsigned nx_party,nx_skin,nx_roster[4];\n'+s.replace(
            '    LoadTwoMatTextureParams();','''    for(unsigned i=0;i<nx_party;i++){
        nx_skin=1;
        if(nx_roster[i]==2)LoadLuigiMatTextureParams();
        if(nx_roster[i]==3)LoadMarioMatTextureParams();
        nx_skin=0;
    }
    LoadTwoMatTextureParams();''')
    if str(p) in ('src/ov008/world_map_scene.cpp','src/ov008/node_marker.cpp'):
        # The DS has two voice banks and two cursor variants. Leave the
        # course save character untouched when entering the selected node.
        for ref in ('[gCharacterIndex]','SetSoundCharacterIndex(gCharacterIndex)','tableIndex = gCharacterIndex'):
            s=s.replace(ref,ref.replace('gCharacterIndex','(nx_party?(nx_roster[0]==1 || nx_roster[0]==2):gCharacterIndex)'))
        a='    UploadSubObjGraphicsAndPalette();'
        return '#include "vram_load_2d_graphics.h"\n#include "cpu_clear_copy_fill_bytes.h"\nextern "C" const unsigned char nx_icons[];\nextern "C" unsigned nx_party,nx_roster[4],nx_newer;\n'+s.replace(a,a+'''
    // Vanilla course_select_d uses palette 9 only for its two faces.
    if(nx_party && !nx_newer && nx_roster[0]>=2){
        unsigned luigi=nx_roster[0]==2;
        GXS_LoadOBJ(nx_icons+288*luigi,32*(luigi?105:76),288);
        MIi_CpuCopyFast(nx_icons+576,(u8*)SUB_OBJ_PLTT_PTR+288,32);
    }''')
    if str(p)=='src/ov008/world_map.cpp':
        # Keep the original cursor, route, animation state and save slot.
        # Extra models live outside the fixed-size world map object.
        s=s.replace('WorldMap::~WorldMap() {}','''
extern "C" unsigned nx_party,nx_roster[4],nx_powers[4],nx_skin;
static WorldMapCharacterModel *companions[4];
struct MapSeat { alignas(WorldMapCharacterModel) unsigned char storage[sizeof(WorldMapCharacterModel)]; };
static MapSeat seats[3];
// Record actual trail transforms so bends, bridges and changes of height
// follow the map animation. Shorten the trail while settling onto a node.
static MtxFx43 trail[96];
static int trailCount;
template<class T> static auto trailAxis(T &m,int i)->decltype((m.mRows[3].x)){
    auto &v=m.mRows[3];
    return i==0?v.x:i==1?v.y:v.z;
}
static int trailDistance(const MtxFx43 &a,const MtxFx43 &b){
    int total=0,largest=0;
    for(int k=0;k<3;k++){
        int d=trailAxis(a,k)-trailAxis(b,k);
        if(d<0)d=-d;
        total+=d;
        if(d>largest)largest=d;
    }
    return largest+(total-largest)/2;
}
static void recordTrail(const MtxFx43 &lead){
    if(trailCount && trailDistance(lead,trail[0])>48*4096)trailCount=0;
    if(!trailCount || trailDistance(lead,trail[0])>=4096){
        if(trailCount<96)trailCount++;
        for(int i=trailCount-1;i>0;i--)trail[i]=trail[i-1];
        trail[0]=lead;
    }
}
static MtxFx43 followTrail(const MtxFx43 &lead,int distance){
    MtxFx43 from=lead;
    for(int k=0;k<trailCount;k++){
        int step=trailDistance(from,trail[k]);
        if(step>distance){
            for(int j=0;j<3;j++)
                trailAxis(from,j)+=(long long)(trailAxis(trail[k],j)-trailAxis(from,j))*distance/step;
            break;
        }
        distance-=step;
        from=trail[k];
    }
    return from;
}
static MtxFx43 followers[4];
static bool positioned;
inline void *operator new(__SIZE_TYPE__,MapSeat &seat){return seat.storage;}
WorldMap::~WorldMap() {
    for(unsigned i=1;i<4;i++){
        if(companions[i])companions[i]->~WorldMapCharacterModel();
        companions[i]=NULL;
    }
}''')
        s=s.replace('mCharacterIndex = gCharacterIndex;', 'mCharacterIndex = nx_party ? 0 : gCharacterIndex;')
        a='''    for (index = 0; index < 2; index++) {
        if (mCharacterModels[index].TryInitModel(index, GetSlotPower(0), 1) == 0) {'''
        assert s.count(a)==1
        s=s.replace(a,'''    if(nx_party){
        trailCount=0;
        positioned=false;
        for(unsigned i=0;i<nx_party;i++){
            WorldMapCharacterModel *model=i?(companions[i]=new(seats[i-1]) WorldMapCharacterModel()):&mCharacterModels[0];
            if(!model)return FALSE;
            unsigned id=nx_roster[i];
            nx_skin=id>=2;
            model->mTexturePatternAnimationIndex=-1;
            BOOL ok=model->TryInitModel(id==1 || id==2,i?nx_powers[i]:GetSlotPower(0),1);
            nx_skin=0;
            if(!ok)return FALSE;
        }
    }else
'''+a)
        a='    mCharacterModels[mCharacterIndex].AdvanceAnimationUnlessFrozen(mAnimationFreezeFlags);'
        s=s.replace(a,a+'''
    for(unsigned i=1;i<nx_party;i++){
        WorldMapCharacterModel *guest=companions[i];
        WorldMapCharacterModel &lead=mCharacterModels[0];
        if(guest->mAnimationIndex!=lead.mAnimationIndex)
            guest->StartAnimation(lead.mAnimationIndex,0);
        guest->AdvanceAnimationUnlessFrozen(mAnimationFreezeFlags);
    }''')
        a='        mCharacterModels[mCharacterIndex].DrawWithMatrixAndScale(&drawMatrix, &mCharacterScale);'
        assert s.count(a)==1
        return s.replace(a,'''        if(nx_party){
            bool walking=mState==WORLD_MAP_STATE_TRAVEL || mState==WORLD_MAP_STATE_SCRIPTED_TRAVEL;
            if(!walking)trailCount=0;
            recordTrail(drawMatrix);
            for(int i=nx_party-1;i>=0;i--){
                MtxFx43 pos=drawMatrix;
                Vector scale=mCharacterScale;
                if(i){
                    static const int dx[]={0,-20,20,0},dz[]={0,-16,-16,-34};
                    if(walking)pos=followTrail(drawMatrix,i*19*4096);
                    else{
                        pos.mRows[3].x+=(nx_party==2?0:dx[i])*4096;
                        pos.mRows[3].z+=(nx_party==2?-21:dz[i])*4096;
                    }
                    int gap=trailDistance(pos,followers[i]);
                    if(positioned && gap>4*4096 && gap<120*4096){
                        for(int k=0;k<3;k++){
                            int last=trailAxis(followers[i],k);
                            trailAxis(pos,k)=last+(long long)(trailAxis(pos,k)-last)*4*4096/gap;
                        }
                    }
                    followers[i]=pos;
                    int base=gCharacterScaleByPower[GetSlotPower(0)];
                    int size=gCharacterScaleByPower[nx_powers[i]];
                    scale.x=scale.x*size/base;
                    scale.y=scale.y*size/base;
                    scale.z=scale.z*size/base;
                }
                nx_skin=nx_roster[i]>=2;
                (i?companions[i]:&mCharacterModels[0])->DrawWithMatrixAndScale(&pos,&scale);
                nx_skin=0;
            }
            positioned=true;
        }else
'''+a)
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
        assert s.count('gTimeRemaining -= 0x5c;')==1
        s=s.replace('gTimeRemaining -= 0x5c;', '''if(ACTIVE_CHEAT(HURRY) && gTimeRemaining>30*4096)gTimeRemaining=30*4096;
                            if(ACTIVE_CHEAT(REFILL) && gTimeRemaining<50*4096)gTimeRemaining=300*4096;
                            if(!ACTIVE_CHEAT(FREEZE))
                                gTimeRemaining -= ACTIVE_CHEAT(SLOW)?46:ACTIVE_CHEAT(FAST)?184:92;''')
        a='        gCourseFrames += 1;'
        s='extern "C" void nx_entry_tick();\nextern "C" void nx_finish_tick();\n'+s.replace(a,a+'\n        nx_entry_tick();',1)
        a='    if (gCourseEndFlags & 0x10) {'
        s=s.replace(a,'    nx_finish_tick();\n'+a)
        a='s32 CourseScene::Release() {'
        return 'extern "C" void nx_party_end(unsigned);\n'+s.replace(a,a+'\n    nx_party_end(gCourseEndFlags);')
    if p.name=='sound_requests.cpp':
        # The bounds check already scales with zoom, but the sound player
        # always pans and attenuates around pixel 128 on a 256-pixel screen.
        a='        StartSeqArcWithPositionAndLevel(index, seqArc, positionAndVolume, level);'
        assert s.count(a)==2
        return 'extern "C" unsigned nx_party,nx_margin; extern "C" int nx_pan[2];\n'+s.replace(a,'''        if(nx_party && position->z!=0x76543210 && gZoom[gCurrentSlot]>0){
            int scale=gZoom[gCurrentSlot];
            int dx=positionAndVolume[0]*4096-nx_pan[gCurrentSlot]-128*scale;
            positionAndVolume[0]=128+dx*128/((128+(int)nx_margin)*scale);
        }
'''+a,1)
    if p.name=='reactive_object.h':
        # Preserve the object layout. A throw outlives the player's link to
        # the shell, so retain the roster index through the slide as well.
        a='u8 pad_3e5;'
        assert s.count(a)==1
        return s.replace(a,'u8 mPartyCarrier=0xff;\n    SlotPlayer *CarryOwner();')
    if p.name in ('reactive_object.cpp','content_block.cpp','content_object.cpp',
                  'slot_player.cpp','sub_screen_panel.cpp','koopa_troopa.cpp'):
        s=item_context+s
    if p.name=='content_block.cpp':
        a='    mCreatorSlot = (creationParams >> 16) & 3;'
        s=s.replace(a,a+'\n    if(nx_party && nx_item_actor)mPartyCarrier=item_member();')
        s=s.replace('GetObjectBySlot(mCreatorSlot);','nx_party ? CarryOwner() : GetObjectBySlot(mCreatorSlot);')
        a='BOOL ContentBlock::TryCreateContentObject() {'
        return s.replace(a,a+'\n    PartyItemActor source(nx_party ? CarryOwner() : NULL);')
    if p.name=='content_object.cpp':
        a='    mSlotIndex = (initWord >> 16) & 3;'
        s=s.replace(a,a+'\n    if(nx_party && nx_item_actor)mPartyCarrier=item_member();')
        s=s.replace('GetObjectBySlot(mSlotIndex)->','(mPartyCarrier<nx_party ? CarryOwner() : GetObjectBySlot(mSlotIndex))->')
        a='    SlotPlayer *collisionObject = mCollisionObject;'
        s=s.replace(a,a+'\n    PartyItemActor collector(collisionObject);')
        s=s.replace('u32 storedPower = GetSlotStoredPower(slotIndex);',
                    'u32 storedPower = item_member()?nx_reserve[item_member()]:GetSlotStoredPower(slotIndex);')
        return s.replace('        SetSlotPowerAndStartBoxState(slotIndex, power);','''        if(item_member()){
            nx_reserve[item_member()]=power;
            StartSoundId(SE_SYS_STOCK_ITEM,NULL);
        }else SetSlotPowerAndStartBoxState(slotIndex, power);''')
    if p.name=='sub_screen_panel.cpp':
        # Reuse the game's course restrictions even if P1 has no reserve.
        a='u32 SubScreenPanel::IsBoxActive(s32 slot) {'
        s=s.replace(a,'''u32 SubScreenPanel::IsBoxActive(s32 slot) {
    return GetSlotStoredPower(slot)!=0 && party_box_enabled(slot);
}
static u32 party_box_enabled(s32 slot) {''').replace(
            'gIsChorotankIntroActive != 0 || GetSlotStoredPower(slot) == 0','gIsChorotankIntroActive != 0')
        a='    CycleSubBg1ScreenAndPalette();'
        s=s.replace(a,a+'''
    if(nx_party){
        if(slot)return;
        static unsigned held;
        unsigned now=0;
        for(unsigned i=0;i<nx_party;i++){
            if(!(nx_pads[i]&4096))continue;
            now|=1u<<i;
            if((held|nx_dead)&(1u<<i))continue;
            SlotPlayer *user=(SlotPlayer*)nx_players[i];
            unsigned power=i?nx_reserve[i]:GetSlotStoredPower(0);
            if(!power || power>5 || !user || !party_box_enabled(0) ||
               user->mPaused || !user->AreActionsOpenForKind())continue;
            Vector pos(user->mPos.x & GetWrapMask(),-0x20000-gViewTop[0],0);
            PartyItemActor source(user);
            if(CreateWithStartValues(gStoredPowerCreateKinds[power-1],gStoredPowerCreateParams[power-1],
                                     &pos,NULL,NULL,NULL)){
                if(i)nx_reserve[i]=0;
                else {SetSlotStoredPower(0,0);ResetBoxState(0);}
                StartSoundId(SE_SYS_STOCK_ITEM_USE,NULL);
            }
        }
        held=now;
        return;
    }''')
        return 'static unsigned party_box_enabled(int);\n'+s
    if p.name=='slot_player.cpp':
        s=s.replace('SetSlotPowerAndStartBoxState(mOwnerSlot, 5);',
                    'if(item_member())nx_reserve[item_member()]=5;else SetSlotPowerAndStartBoxState(mOwnerSlot, 5);')
    if p.name=='reactive_object.cpp':
        s=s.replace('slotObject = GetObjectBySlot(slot);',
                    'slotObject = nx_item_actor ? (SlotPlayer*)nx_item_actor : GetObjectBySlot(slot);')
        i=s.index('void AddScoreAboveSlotPlayer(')
        s=s[:i]+s[i:].replace('slotPlayer = GetObjectBySlot(slot);',
            'slotPlayer = nx_item_actor ? (SlotPlayer*)nx_item_actor : GetObjectBySlot(slot);',1)
        a='    mPendingReactions |= PENDING_REACTION_GROUND_POUND_DIVE;'
        s=s.replace(a,'''    if(nx_party && mKindNumber==PROCESS_KIND_KOOPA_TROOPA)
        mPartyCarrier=(other->mCreationParam>>8)&3;
'''+a)
    if p.name=='koopa_troopa.cpp':
        a='void KoopaTroopa::ReactToGroundPoundDive() {'
        i=s.index(a)
        s=s[:i]+s[i:].replace('SlotPlayer *object = GetObjectBySlot(mOwnerSlot);',
            'SlotPlayer *object = CarryOwner();',1).replace('SetSlotPowerAndStartBoxState(mOwnerSlot, 3);',
            '''if(nx_party && mPartyCarrier && mPartyCarrier<nx_party)nx_reserve[mPartyCarrier]=3;
            else SetSlotPowerAndStartBoxState(mOwnerSlot, 3);''',1)
        return s.replace('mFacing = GetObjectBySlot(mOwnerSlot)->mFacing;',
                         'mFacing = CarryOwner()->mFacing;')
    if p.name=='reactive_object.cpp':
        start=s.index('void ReactiveObject::StartBeingCarried() {')
        end=s.index('s32 ReactiveObject::AdvanceOnExecute()',start)
        carried=s[start:end].replace('GetObjectBySlot(mOwnerSlot)','CarryOwner()')
        carried=carried.replace('    mBehaviorState = BEHAVIOR_STATE_BEING_CARRIED;',
                                '    mPartyCarrier=(player->mCreationParam>>8)&3;\n    mBehaviorState = BEHAVIOR_STATE_BEING_CARRIED;')
        carried=carried.replace('    mOwnerSlot = striker->mOwnerSlot;',
                                '    mPartyCarrier=(striker->mCreationParam>>8)&3;\n    mOwnerSlot = striker->mOwnerSlot;')
        s=s[:start]+'''extern "C" void *nx_players[4];
SlotPlayer *ReactiveObject::CarryOwner(){
    if(mPartyCarrier<nx_party && nx_players[mPartyCarrier])
        return (SlotPlayer*)nx_players[mPartyCarrier];
    return GetObjectBySlot(mOwnerSlot);
}

'''+carried+s[end:]
        s=s.replace('carrier = GetObjectBySlot(mOwnerSlot);','carrier = CarryOwner();')
        s=s.replace('TryUnlinkObject(GetObjectBySlot(ownObject->mOwnerSlot), ownObject);',
                    'TryUnlinkObject(ownObject->CarryOwner(), ownObject);')
        # A newly thrown/kicked shell protects its owner for 12-16 frames.
        # Use the spare DS contact timer for hits on the rest of the party.
        start=s.index('void ResolveSlideOrThrownContact(')
        end=s.index('void ResolveCarriedContact(',start)
        slide=s[start:end]
        a='ownObject->mSlotContactBlockRemaining[otherObject->mOwnerSlot]'
        assert slide.count(a)==3
        slide=slide.replace(a,'contactBlock')
        a='    if (contactBlock != 0) {'
        s=s[:start]+slide.replace(a,'''    int contactSlot=otherObject->mOwnerSlot;
    if(nx_party && ownObject->mKindNumber==PROCESS_KIND_KOOPA_TROOPA &&
       ownObject->mPartyCarrier<nx_party && otherObject!=ownObject->CarryOwner())contactSlot=1;
    u16 &contactBlock=ownObject->mSlotContactBlockRemaining[contactSlot];
'''+a)+s[end:]
        a='    player = GetContactSlotPlayer(collider);'
        assert s.count(a)==1
        s='extern "C" unsigned nx_party;\n'+s.replace(a,
            '    player = nx_party ? stomper : GetContactSlotPlayer(collider);')
        # Use the collector for pickups and fall back to proximity for position-only awards.
        return 'extern "C" int nx_guest_life(int,int);\n'+s.replace(
            '        AddLifeToSlot(slot);',
            '        if(!nx_guest_life(position->x,position->y))AddLifeToSlot(slot);')
    if p.name=='tile_map_view_ov000.cpp':
        start=s.index('void TileMapView::UpdateSlotScroll(')
        i=s.index('    RefreshScaledScroll(slotIndex);',start)
        return 'extern "C" int nx_camera_center(int*,int*); extern "C" unsigned nx_margin;\n'+s[:i]+'''
    int cx,cy;
    if(!slotIndex && !gScrollCatchUpRequested[0] && nx_camera_center(&cx,&cy)){
        // Constrain the group framing once, using the original room limits.
        int left=gLeftBoundOverrides[0]?gLeftBoundOverrides[0]:gSlotLeftBounds[0];
        int bottom=gBottomBoundOverrides[0]?gBottomBoundOverrides[0]:mBottomBound[0];
        int x0=left+gViewWidth[0]/2,x1=gSlotRightBounds[0]-gViewWidth[0]/2;
        int y0=gSlotTopBounds[0]+gViewHeight[0]/2,y1=bottom-gViewHeight[0]/2;
        // Include widescreen in the camera itself. A post-zoom pan would
        // be multiplied again by the DS affine terrain transform.
        int half=(128+(int)nx_margin)*(gViewWidth[0]>>8);
        int roomLeft=gSlotRectLeftRightFixed[0][0]+half;
        int roomRight=gSlotRectLeftRightFixed[0][1]-half;
        if(roomLeft>roomRight)x0=x1=roomLeft+(roomRight-roomLeft)/2;
        else{
            if(x0<roomLeft)x0=(roomLeft+4095)&~4095;
            if(x1>roomRight)x1=roomRight&~4095;
        }
        // A narrow room stays centered. A short room stays floor-aligned.
        // Never alternate between incompatible upper and lower bounds.
        cx=x0>x1?x0+(x1-x0)/2:cx<x0?x0:cx>x1?x1:cx;
        cy=y0>y1?y1:cy<y0?y0:cy>y1?y1:cy;
        mHorizontalLimited[0]=cx<=x0 || cx>=x1;
        viewTransform->mCenterX=cx>>12;
        viewTransform->mCenterY=cy>>12;
        gHorizontalScrolls[0].mMainScroll=cx-128*4096;
        gVerticalScrolls[0].mMainScroll=cy-96*4096;
    }
'''+s[i:]
    if p.name=='tile_map_view_display_layers.cpp':
        a='void Upload1PGameInSubObjGraphics(void) {'
        s='extern "C" void nx_hud_data(const void*,const void*);\n'+s.replace(a,a+'\n    nx_hud_data(gSubObjGraphicsData,gSubObjPaletteData);')
        a='            RefreshViewCenter(&viewCenter, i);'
        return 'extern "C" void nx_party_focus(int*,int);\n'+s.replace(a,'''
            if(!i)nx_party_focus(&gZoom[0],!gViewScrollMode && !gDeathStartedForScroll[0] &&
               !gHorizontalToTargetActive && gPathScrollNextPointIndex[0]<2 &&
               !(gCourseTables[0].mRecord->mBits & COURSE_TABLE_FLAG_WRAP));
'''+a)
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
    if p.name in ('slot_player.cpp','slot_player_state.cpp'):
        # All power changes, including damage and respawn, used to clear
        # slot zero's Mega timer even when a teammate owned the power.
        s=s.replace('gColorTimers[mOwnerSlot] = 0;', 'SetColorTimer(mOwnerSlot, 0);')
        s=s.replace('SetColorTimer(mOwnerSlot, ', 'SetPlayerMegaTimer(this, ')
        s=s.replace('SetColorTimer(slotPlayer->mOwnerSlot, ', 'SetPlayerMegaTimer(slotPlayer, ')
    if p.name=='slot_player_state.cpp':
        s='class SlotPlayerState; void SetPlayerMegaTimer(SlotPlayerState *, int);\n'+s
        # Clearing one player's request must not cut off another's Mega theme.
        a='        RequestSoundEndIfLastRequest(mSoundRequest);'
        assert s.count(a)==1
        s=s.replace(a,'        if(nx_party && mSoundRequest==3 && GetColorTimer(mOwnerSlot))return;\n'+a)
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
        s='extern "C" unsigned nx_cheat_input(unsigned,unsigned,unsigned);\n'+s
        s=s.replace(a,a+'''
    if((nx_cheats[1]>>(C_RUN-32)) & ((1u<<(C_TURBO-C_RUN+1))-1)){
        const auto &mask=gSlotActionMasks[mOwnerSlot];
        unsigned keys=nx_cheat_input(gSlotDownBits[mOwnerSlot],mask.mJumpMask,mask.mRunMask);
        mPressedBits=keys&~mDownBits;
        mDownBits=keys;
        return;
    }
    unsigned guest=(mCreationParam>>8)&3;
    if(nx_party && guest){
        unsigned keys=nx_pads[guest]&0xff3;
        mPressedBits=keys&~mDownBits;
        mDownBits=keys;
        return;
    }''')
    if p.name=='slot_player.cpp':
        a='void SlotPlayer::StartPowerChangeSound() {'
        assert s.count(a)==1
        s=s.replace(a,'''// Keep the gauge active until the last Mega player shrinks. The player
// timers, like the saved powers, can survive a pipe into the next room.
static s16 partyMegaTicks[4];
void SetPlayerMegaTimer(SlotPlayerState *player,int ticks){
    if(!nx_party){
        SetColorTimer(player->mOwnerSlot,ticks);
        return;
    }
    unsigned member=(player->mCreationParam>>8)&3;
    int previous=partyMegaTicks[member];
    partyMegaTicks[member]=ticks;
    int longest=0;
    for(unsigned i=0;i<nx_party;i++)
        if(partyMegaTicks[i]>longest)longest=partyMegaTicks[i];
    SetColorTimer(player->mOwnerSlot,longest);
    // Forced power loss can bypass the normal timer-expiry callback.
    if(previous && !longest)RequestSoundEndIfLastRequest(3);
}

'''+a)
        a='BOOL SlotPlayer::AdvanceSlotTimersAndBlink() {'
        s=s.replace(a,a+'''
    s16 &megaTicks=nx_party?partyMegaTicks[(mCreationParam>>8)&3]:gColorTimers[mOwnerSlot];''')
        a='''        if (gColorTimers[mOwnerSlot] != 0) {
            gColorTimers[mOwnerSlot]--;'''
        assert s.count(a)==1
        s=s.replace(a,'''        if (megaTicks != 0) {
            SetPlayerMegaTimer(this,megaTicks-1);''')
        s=s.replace('s32 colorTimer = gColorTimers[mOwnerSlot];','s32 colorTimer = megaTicks;')
        s='''extern "C" unsigned nx_skin,nx_party,nx_roster[4],nx_fixed_zoom,nx_no_contact;
struct NxSkinScope {
    unsigned previous;
    NxSkinScope(unsigned param):previous(nx_skin){nx_skin=nx_party && nx_roster[(param>>8)&3]>=2;}
    ~NxSkinScope(){nx_skin=previous;}
};
'''+s
        for a in ('BOOL SlotPlayer::TryCreateModelsOrLocateTexture() {','void SlotPlayer::DrawModel(BOOL drawFlag) {'):
            s=s.replace(a,a+'\n    NxSkinScope skin(mCreationParam);')
        if 'void SlotPlayer::DrawModel(BOOL drawFlag) {' in s:
            s=s.replace('void SlotPlayer::DrawModel(BOOL drawFlag) {','''#ifdef __i386__
extern "C" unsigned g_port_draw_id,nx_portraits;
#endif
void SlotPlayer::DrawModel(BOOL drawFlag) {
#ifdef __i386__
    if(nx_portraits)g_port_draw_id=1+((mCreationParam>>8)&3);
#endif''')
            s=s.replace('mStatusFlags & PLAYER_FLAG_INVINCIBLE_DRAW);','''mStatusFlags & PLAYER_FLAG_INVINCIBLE_DRAW);
#ifdef __i386__
    g_port_draw_id=0;
#endif''')
            s=s.replace('ConcatRotationMatrixY(&gScratchMatrix, drawRotation.mAngleY);','''#ifdef __i386__
    if(nx_portraits)drawRotation.mAngleY=0x0c00;
#endif
    ConcatRotationMatrixY(&gScratchMatrix, drawRotation.mAngleY);''')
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
        if(nx_no_contact || i>=j || firstObject!=nx_players[i] || secondObject!=nx_players[j] ||
           (nx_dead&((1u<<i)|(1u<<j))))return;
        // Let Mega players pass through teammates without pushing or crushing them.
        if(firstObject->mPower==SLOT_PLAYER_STATE_POWER_GIANT ||
           secondObject->mPower==SLOT_PLAYER_STATE_POWER_GIANT)return;
    }
'''+a)
        # Keep normal bumps and head jumps, skipping competitive power attacks.
        # A thrown shell has its own enemy collider and damage callback.
        a='if (firstObject->ResolveContactByPower(secondObject, &firstHalfOverlapColumn) != 0)'
        assert s.count(a)==1
        s=s.replace(a,a.replace('if (','if (!nx_party && '))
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
        assert s.count(a)==1
        s=s.replace(a,a+'\n'+Path(__file__).with_name('cheats.inc').read_text())
        s=s.replace(a,a+'''
    PartyItemActor actor(this);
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
