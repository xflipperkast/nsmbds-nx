"""Translate platform entry points in the generated tree. Keep game logic in decomp."""
import re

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
    'GetParticipantDownBits':'return participantIndex==0 ? nx_keys : 0;',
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
    s=re.sub(r'^((?:s32|BOOL) (?:\w+::ReactToHazard|ReactiveObject::(?:ClearContactHandler|AdvanceOnExecute))\(\) \{)(.*?)(^}|\})',lambda m:m[0] if '\n' in m[2] else m[1]+m[2]+' return 1;}',s,flags=re.M|re.S)
    s=re.sub(r'^((?:s32|BOOL) (?:\w+::ReactToHazard|ReactiveObject::(?:ClearContactHandler|AdvanceOnExecute))\(\) \{\n.*?)(^})',r'\1    return 1;\n}',s,flags=re.M|re.S)
    if p.name=='camera_process.cpp':
        s=s.replace('u16 gArchiveHeap;', 'void *gArchiveHeap;')
    if p.name=='particle_system.c':
        s=s.replace('/ (255 - g)', '/ (g==255 ? 1 : 255-g)')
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
