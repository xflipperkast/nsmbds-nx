"""Check World 1-1 runtime fingerprints against an independently patched ROM."""
import argparse
import hashlib
from pathlib import Path
import re
import struct
from adventure import unpack_obj


def digest(data):
    h = 2166136261
    for byte in data:
        h = ((h ^ byte) * 16777619) & 0xffffffff
    return f'{h:08x}'


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('rom', type=Path)
    parser.add_argument('log', type=Path)
    parser.add_argument('--switch', action='store_true',
                        help='Check a fresh title to 1-1 Switch log, omitting host-only sprite probes')
    args = parser.parse_args()
    rom = args.rom.read_bytes()
    if hashlib.md5(rom).hexdigest() != '6148dc4dc3c11d1850f03f3c0a69f6d1':
        parser.error('Expected Newer DS USA 1.19')
    fat, = struct.unpack_from('<I', rom, 72)

    def asset(index):
        a, b = struct.unpack_from('<II', rom, fat + index * 8)
        return rom[a:b]

    expected = {
        'mounted files': None,
        'player animations': asset(1893),
        'opening tiles': asset(2855),
        'world files': asset(18)[0x1c4b4:0x1c4b4+512],
        '1-1': asset(822),
        'SDAT': asset(134),
        'theme': None,
        'tiles': unpack_obj(asset(2738))[:0x3000],
        'block sprites': unpack_obj(asset(2726))[:0x2300],
        'particles': unpack_obj(asset(2732))[:0x800],
        'palette': unpack_obj(asset(2750))[:0x400],
        'power-ups': unpack_obj(asset(1830)),
        'scores': unpack_obj(asset(1850)),
        'item palettes': unpack_obj(asset(1824)),
    }
    log = args.log.read_text(errors='replace')
    if args.switch:
        # A fresh boot loads the title course before the first playable room.
        # Later rooms can use a different theme, so take the first gameplay
        # group together instead of picking individual matching hashes.
        groups = list(re.finditer(r'Newer theme\s+', log))
        if len(groups) < 2:
            parser.error('Expected a fresh Newer boot followed by World 1-1')
        if len(groups) > 2:
            log = log[:groups[2].start()]
        for label in ('power-ups', 'scores', 'item palettes'):
            del expected[label]
    failed = False
    for label, data in expected.items():
        ref = digest(data) if data is not None else ('00000c4d' if label == 'mounted files' else '00000000')
        # The title now loads its own level before World 1-1.
        matches = re.findall(r'Newer ' + re.escape(label) + r'\s+(?:0x)?([0-9a-fA-F]{8})\b', log)
        actual = matches[-1].lower() if matches else 'missing'
        print(label, actual, 'OK' if actual == ref else 'expected ' + ref)
        failed |= actual != ref
    raise SystemExit(int(failed))


if __name__ == '__main__':
    main()
