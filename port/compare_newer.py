"""Replay a fresh 1-1 to 1-2 on Newer USA 1.19 and compare with port/test.c."""
import argparse
import hashlib
import os
from pathlib import Path
import shutil
import tempfile


# Durations in ticks. Default is Right + Y, j adds A. N:K holds mask K
# for N ticks, including the backtrack and map navigation after the flag.
ROUTE = """
64 j26 38 j29 45 j28 40
28 j29 43 j30 36 j30 42 j30 45 j30
22 j30 34 j30 44 j30 45 j30 43 j30 44 j30 43 j30 45
j30 36 j30 39 j30 40 j30 40 j30
38 j14 49 17:33 27:32 j26 27 j20 41 7 j23 7
j30 45 j30 45 j30 44 j30 42 j30 44 j30 126
j30 57 j32 120 1110:0 115:16 4:1 170:0 4:1 732:0 250:16
"""


VINE = """
6:2064 16:32 29:33 19:0 10:1 31:2064 36:2065 26:2064 28:2065
25:2064 30:2065 16:2064 30:2080 39:2081 11:2080 20:80 510:64
24:16 40:17 28:32 60:0 40:1 280:16
"""


def inputs(vine=False):
    if vine:
        yield from list(inputs())[:2090]
    for step in (VINE if vine else ROUTE).split():
        if ':' in step:
            ticks, mask = map(int, step.split(':'))
        else:
            ticks = int(step.lstrip('j'))
            mask = 2065 if step.startswith('j') else 2064
        yield from [mask] * ticks


# Signed fixed point coordinates, exactly as sampled by replay_newer.
FIELDS = ('keys', 'held', 'room', 'timer', 'x', 'y', 'left', 'top', 'coins', 'score', 'lives')
ADDRESSES = (0x02087660, 0x02085a94, 0x020ca8b4, 0x020caebc, 0x020caec0,
             0x020cae1c, 0x020cad94, 0x0208b37c, 0x0208b384, 0x0208b364)


def reference(rom, output, frames, vine):
    if hashlib.sha1(rom.read_bytes()).hexdigest() != 'e06f46c3363cf67f9175d221aacd364fdede6e05':
        raise SystemExit('Expected the xdelta-patched Newer DS USA 1.19 ROM')
    os.environ['SDL_AUDIODRIVER'] = 'dummy'
    from desmume.emulator import DeSmuME
    output = output.resolve()
    output.mkdir(parents=True, exist_ok=True)
    original = Path.cwd()
    with tempfile.TemporaryDirectory() as work:
        # Isolate all emulator save files, including those created on boot.
        shutil.copyfile(rom, Path(work) / 'ref.nds')
        os.chdir(work)
        try:
            ds = DeSmuME()
            ds.open('ref.nds')
            ds.volume_set(0)

            def read(index):
                addr = ADDRESSES[index]
                return ds.memory.read(addr, addr, 4 if index else 2, True)

            for frame in range(1, 4801):
                key = 16 if 3340 <= frame < 3440 else int(600 < frame < 3740 and frame % 60 < 4)
                ds.input.keypad_update(key)
                ds.cycle(False)
                if frame > 3740 and read(1) == 0 and read(2) == 400 * 4096 - 108 * 92:
                    break
            else:
                raise SystemExit('Failed to reach the 1-1 start marker')
            print('Aligned on DS frame', frame, flush=True)
            with (output / 'ds.log').open('w') as log:
                for tick, mask in enumerate(inputs(vine)):
                    print('replay', tick, mask, *(read(i) for i in range(len(ADDRESSES))), file=log)
                    if tick in frames:
                        ds.screenshot().save(str(output / f'ds-{tick}.png'))
                    ds.input.keypad_update(mask)
                    ds.cycle(False)
            ds.close()
        finally:
            os.chdir(original)


def trace(path, vine=False):
    rows = []
    with path.open() as log:
        for line in log:
            if line.startswith('replay '):
                tick, *values = map(int, line.split()[1:])
                if tick != len(rows) or len(values) != len(FIELDS):
                    raise SystemExit(f'Invalid row in {path} at tick {len(rows)}')
                rows.append(values)
    if [row[0] for row in rows] != list(inputs(vine)):
        raise SystemExit(f'Incomplete or different input sequence in {path} ({len(rows)} samples)')
    return rows


def compare(ds, native, regression=False, vine=False):
    a, b = trace(ds, vine), trace(native, vine)
    label = 'standard' if regression else 'DS'
    print(f'{len(a)} ticks from the same 1-1 timer value')
    mismatch = False
    for i, name in enumerate(FIELDS):
        diff = [t for t in range(len(a)) if a[t][i] != b[t][i]]
        if diff:
            mismatch = True
            t = diff[0]
            print(f'{name:>6}  {len(diff):4} differences, first at {t} ({label} {a[t][i]}, native {b[t][i]})')
    for desc, rows in ((label, a), ('widescreen' if regression else 'native', b)):
        final = dict(zip(FIELDS, rows[-1]))
        print(desc, 'final', final)
        if regression:
            expected = dict(room=3, x=2535393, y=-1862464, coins=25, score=23100, lives=5)
            if any(final[k] != v for k, v in expected.items()):
                print('Failed to reach the patched 1-2 result', expected)
                mismatch = True
    return int(mismatch)


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    commands = parser.add_subparsers(dest='action', required=True)
    route = commands.add_parser('inputs')
    ref = commands.add_parser('reference')
    ref.add_argument('rom', type=Path)
    ref.add_argument('output', type=Path)
    ref.add_argument('--frames', nargs='*', type=int, default=[0, 2480, 4500])
    diff = commands.add_parser('compare')
    diff.add_argument('ds', type=Path)
    diff.add_argument('native', type=Path)
    for command in (route, ref, diff):
        command.add_argument('--vine', action='store_true', help='Climb the 1-1 vine and return from the cloud room')
    check = commands.add_parser('regression', help='Compare native standard and widescreen runs and check the finish')
    check.add_argument('standard', type=Path)
    check.add_argument('wide', type=Path)
    args = parser.parse_args()
    if args.action == 'inputs':
        for mask in inputs(args.vine):
            print(mask)
    elif args.action == 'reference':
        reference(args.rom, args.output, args.frames, args.vine)
    elif args.action == 'regression':
        raise SystemExit(compare(args.standard, args.wide, True))
    else:
        raise SystemExit(compare(args.ds, args.native, vine=args.vine))
