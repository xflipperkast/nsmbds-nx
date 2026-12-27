"""Prepare a private GCC build tree from the matching CodeWarrior sources."""
import ast
import re
import sys
from adapt import adapt
from pathlib import Path

target = sys.argv[1]
src = Path(sys.argv[2])
out = Path(target)
out.mkdir(exist_ok=True)
includes = ['include'] + sorted(str(p.relative_to(src)) for p in (src/'libs').rglob('include'))
flags = ('-mabi=ilp32 -ffixed-x18 -mno-outline-atomics' if target == 'nx' else '-m32 -mstackrealign -mpreferred-stack-boundary=2')
flags += ' -Os -ffreestanding -fno-pic -fno-pie -fno-stack-protector -fno-exceptions -fno-rtti -fno-strict-aliasing -fwrapv -fno-toplevel-reorder -fno-zero-initialized-in-bss -fpermissive -fshort-wchar -w -ffunction-sections -fdata-sections -Dmain=nsmb_main -D__memcpy=__builtin_memcpy -I'+' -I'.join(includes)
cc = 'aarch64-none-elf-' if target == 'nx' else ''
rules = ['rule compile', '  command = '+cc+'$cc '+flags+' -MMD -MF $out.d -c $in -o $out',
         '  depfile = $out.d','  deps = gcc','  description = $in']
# Give declarations in individual switch cases their own scope.
scopes = {
    'slot_player.cpp': [(2912,2921),(4306,4319),(8728,8752),(9664,9668),(11647,11660)],
    'tilting_mushroom.cpp': [(309,325)], 'lift.cpp': [(427,459)],
    'plain_entry_pick_screen.cpp': [(461,466)], 'hub_screen.cpp': [(152,170)]
}

def wide(m):
    text = ''.join(ast.literal_eval(re.sub(r'\\x(?=[0-9a-fA-F]{4})',r'\\u',s[1:])) for s in re.findall(r'L"(?:[^"\\]|\\.)*"',m[0]))
    return '{'+','.join(str(ord(c)) for c in text)+'}'

def prepare(p, s):
    if p.name in scopes:
        lines = s.splitlines(keepends=True)
        for start,end in scopes[p.name]:
            assert 'case ' in lines[end-1]
            lines[start-1] = '{ '+lines[start-1]
            lines[end-1] = '} '+lines[end-1]
        s = ''.join(lines)
    s = s.replace('__option(dont_inline)', '0').replace('mThirdValues[];', 'mThirdValues[1];')
    if p.name == 'world_object.cpp':
        s = re.sub(r'^extern "C" (?=.*\(\*g(?:NearestFinder|LessFunc)Table)', 'extern ',s,flags=re.M)
    if p.suffix == '.h':
        s = re.sub(r'^extern ((?:const s16 FX_SinCosTable_\[\]|TileMapView \*gTileMapView|const MtxFx43 gNoRotationMatrix);)',r'#ifdef __cplusplus\nextern "C" {\n#endif\nextern \1\n#ifdef __cplusplus\n}\n#endif',s,flags=re.M)
    if p.suffix == '.cpp':
        # Overlay-local initializers have different bodies. In a single link
        # GCC can otherwise fold unrelated weak Init::Init symbols together.
        if 'struct Init {' in s and 'static Init sInit;' in s:
            s = re.sub(r'\bInit\b', 'Init_' + p.parent.name + '_' + p.stem, s)
        s = re.sub(r'^extern "C" (?=[^(\n;]*\bg\w+[^(\n;]*=)', 'extern ',s,flags=re.M)
    if p.name == 'connection_callback_queue.cpp':
        s = re.sub(r'(?:L"(?:[^"\\]|\\.)*"\s*)+',wide,s)
    if p.name == 'main_entry.cpp':
        s = s.replace('Vector::Vector() {}','')
    s = s.replace('isSubDisplay ? HW_DB_OBJ_VRAM : OBJ_VRAM_PTR','isSubDisplay ? (void*)HW_DB_OBJ_VRAM : OBJ_VRAM_PTR')
    s = s.replace('asm { mov callerAddress, lr }','callerAddress = (u32)__builtin_return_address(0);')
    s = re.sub(r'asm \{\s*umull seed,[^}]+}', '''u64 product = (u64)seed * multiplier + increment;
    multiplier = (u32)product + (u32)(product >> 32);''',s)
    s = s.replace('volatile SubBg2Control','SubBg2Control').replace('volatile Bg1ControlWord','Bg1ControlWord')
    if p.name == 'frame_heap_head_block_resize.c':
        s = s.replace('g = f - b;', 'g = f - (u8 *)b;')
    return adapt(p,s)

def write(path, data):
    if not path.exists() or path.read_text()!=data:
        path.parent.mkdir(parents=True,exist_ok=True)
        path.write_text(data)

for folder in ['src','libs','include']:
    for path in sorted((src/folder).rglob('*')):
        if path.suffix not in ['.cpp','.c','.h']: continue
        p = path.relative_to(src)
        if p.name in ['second_startup_screen.cpp','array_new.cpp','array_construct.cpp','array_elements_reverse_call.cpp','range_backwards_call.cpp','array_cleanup.cpp']: continue
        write(out/p,prepare(p,path.read_text()))
        if p.suffix != '.h':
            # FileSlot and several scene objects clear reusable storage in destructors.
            rules += [f'build obj/{p}.o: compile {p}', '  cc = '+('g++ -std=gnu++14 -flifetime-dse=0' if p.suffix=='.cpp' else 'gcc -std=gnu11')]
write(out/'build.ninja','\n'.join(rules)+'\n')
write(out/'game.rsp','\n'.join(line.split(':')[0][6:] for line in rules if line.startswith('build '))+'\n')
table = (src/'src/ov129/multi_missile_scene_data.s').read_text()
write(out/'pointers.S',table.replace('.word ','.long ')+'\n')
