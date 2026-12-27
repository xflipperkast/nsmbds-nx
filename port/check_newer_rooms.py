"""Load every World 1–8 room from the supplied Newer 1.19 image on the Linux host."""
import argparse
from collections import Counter
import hashlib
from html import escape
import json
import os
from pathlib import Path
import re
import struct
import subprocess
import tempfile
import zlib


def courses(rom, decomp):
    if hashlib.sha1(rom).hexdigest() != 'e06f46c3363cf67f9175d221aacd364fdede6e05':
        raise ValueError('Expected Newer DS USA 1.19')
    fat, = struct.unpack_from('<I', rom, 72)
    table = (decomp / 'src/main/course_table.cpp').read_text()
    table = table.split('gCourseTableFileIds[185] = {')[1].split('};')[0]
    names = {int(number, 16) - 1: name for name, number in re.findall(
        r'FILE_COURSE_([A-H]\d\d_\d)_BGDAT_BIN\s+(0x[\da-f]+)',
        (decomp / 'include/main/file_ids.h').read_text())}
    for room, number in enumerate(re.findall(r'0x[\da-f]+', table)):
        asset = int(number, 16) & 65535
        if asset not in names:
            continue
        a, b = struct.unpack_from('<II', rom, fat + 8 * (asset + 131))
        data = rom[a:b]
        blocks = [data[i:i+n] for i, n in struct.iter_unpack('<II', data[:112])]
        # Some pipes only lead out. A real destination needs a camera rectangle.
        rects = set(blocks[7][8::16])
        entrances = [e for e, rect in zip(blocks[5][8::20], blocks[5][18::20]) if rect in rects]
        default = blocks[0][0]
        entry = default if default in entrances else next(iter(entrances), None)
        actors = list(struct.iter_unpack('<HHHHI', blocks[6][:-4]))
        targets = []
        for kind, x, y, _, param in actors:
            if kind != 18 or (param & 15) != 3:
                continue
            views = {r for left, top, width, height, r in struct.iter_unpack('<HHHHB7x', blocks[7])
                     if left <= x*16 < left+width and top <= y*16 < top+height}
            dest = next((e for e, r in zip(blocks[5][8::20], blocks[5][18::20]) if r in views), None)
            targets.append(dict(entry=dest, x=x*16-1+8*((param >> 8) & 1),
                                y=y*16-22-8*((param >> 9) & 1), mask=1 << ((param >> 12) & 15)))
        yield dict(id=room, room=room, name=names[asset], entry=entry,
                   empty=not blocks[5] and not blocks[7],
                   yoshi=len(targets), targets=targets,
                   skipped=dict(Counter(k for k, *_ in actors if 0 < k < 20 and k not in (6, 18))))


def screenshot(raw, path):
    # The host writes two 256x192 RGBA screens, top one first.
    def chunk(tag, data):
        return struct.pack('>I', len(data)) + tag + data + struct.pack('>I', zlib.crc32(tag + data))
    rows = b''.join(b'\0' + raw[i:i+1024] for i in range(0, len(raw), 1024))
    header = struct.pack('>IIBBBBB', 256, 384, 8, 6, 0, 0, 0)
    path.write_bytes(b'\x89PNG\r\n\x1a\n' + chunk(b'IHDR', header) +
                     chunk(b'IDAT', zlib.compress(rows, 3)) + chunk(b'IEND', b''))


def run(args, cases, scratch):
    batch = ''.join(f"{c['id']} {c['room']} {c['entry']} {c.get('x', -1)} {c.get('y', -1)}\n"
                    for c in cases if c['entry'] is not None)
    env = {k: v for k, v in os.environ.items() if not k.startswith('NSMB_')}
    env.update(NSMB_NEWER_TEST='1', NSMB_SCAN_ROOMS='1')
    with (args.output / 'boot.log').open('w') as log:
        proc = subprocess.run([args.game.resolve(), args.combined.resolve(), '3420'], env=env,
                              cwd=scratch, input=batch, text=True, stdout=subprocess.PIPE,
                              stderr=log, timeout=600)
    results = dict(tuple(map(int, line.split())) for line in proc.stdout.splitlines())
    for c in cases:
        key = c['id']
        if c.get('empty'):
            c['status'] = 'empty'
            continue
        prefix = f'room-{key:03}'
        log = scratch / (prefix + '.log')
        body = log.read_text(errors='replace') if log.exists() else ''
        (args.output / (prefix + '.log')).write_text(body)
        status = results.get(key)
        c['status'] = 'ok'
        if status != 0 or f"entered {c['room']} character 0 HUD 0" not in body:
            c['status'] = f'failed ({status})'
            continue
        if 'pickup' in c and body.count('Newer dragon mask 00000001') != int(c['pickup']):
            c['status'] = 'failed pickup'
        if 'mask' in c and body.count(f"Newer dragon mask {c['mask']:08x}") != 1:
            c['status'] = 'failed pickup'
        c['frames'] = {}
        ticks = [3360, 3420] if 200 <= key < 300 else [3420]
        if key == 205:
            ticks.insert(1, 3370)
        for tick in ticks:
            frame = scratch / f'{prefix}-{tick}.rgba'
            raw = frame.read_bytes() if frame.exists() else b''
            if len(raw) != 256*384*4 or raw[:256*192*4] == raw[:4]*(256*192):
                c['status'] = f'failed frame {tick}'
                continue
            if key == 205 and tick == 3420:
                # The middle red block has fallen. Both neighbors must
                # remain intact, just as on the patched DS.
                def red_block(x):
                    count = 0
                    for y in range(96, 112):
                        for col in range(x, x+16):
                            i = (256*y + col)*4
                            r, g, b = raw[i:i+3]
                            count += r > 135 and g < 55 and b < 55
                    return count > 70
                if [red_block(x) for x in (72, 88, 104)] != [True, False, True]:
                    c['status'] = 'failed drop'
            if key in (214, 216):
                def patch(cx, cy):
                    for y in range(cy-8, cy+8):
                        for x in range(cx-8, cx+8):
                            i = (256*y+x)*4
                            yield raw[i:i+3]
                if key == 214:
                    for x, y in [(110, 60), (100, 100), (214, 132)]:
                        red = sum(r >= 210 and g <= 130 and b < 100 for r, g, b in patch(x, y))
                        if (red > 60) != (tick == 3420):
                            c['status'] = 'failed red coin visibility'
                elif sum(b > 155 and r < 65 and g < 155 for r, g, b in patch(160, 72)) < 40:
                    c['status'] = 'failed P switch palette'
            name = frame.with_suffix('.png').name
            screenshot(raw, args.output / name)
            c['frames'][name] = hashlib.sha256(raw).hexdigest()
    if proc.returncode:
        raise SystemExit(f'Room runner exited with {proc.returncode}. See boot.log')


def report(args, cases):
    baseline = args.output / 'baseline.json'
    known = json.loads(baseline.read_text()) if baseline.exists() else {}
    hashes = {}
    cards = []
    for c in cases:
        images = ''
        for name, digest in c.get('frames', {}).items():
            hashes[name] = digest
            if known and known.get(name) != digest and c['status'] == 'ok':
                c['status'] = 'changed'
            images += f'<a href="{name}"><img loading="lazy" src="{name}" alt="{name}"></a>'
        status = c['status']
        detail = ''
        if c.get('skipped'):
            detail += '<p>Skipped sprite IDs ' + ', '.join(map(str, c['skipped'])) + '</p>'
        if c.get('yoshi'):
            detail += f"<p>Yoshi coins in course data &nbsp; {c['yoshi']}</p>"
            if any(t['entry'] is None for t in c['targets']):
                detail += '<p>Coin outside all camera views · untested</p>'
        link = f'<a href="room-{c["id"]:03}.log">Log</a>'
        priority = 0 if status not in ('ok', 'empty') else 1 if 200 <= c['id'] < 300 else 2
        if status == 'empty':
            continue
        kind = 'room' if c['id'] < 200 else 'coin' if 'mask' in c else 'object'
        if c.get('skipped'):
            kind += ' skipped'
        if not priority:
            kind += ' review'
        label = 'passed' if status == 'ok' else status
        cards.append((priority, c['id'], f'<article id="case-{c["id"]}" class="{kind}">'
                      f'<header><b>{escape(c["name"])}</b> &nbsp; {link}</header>'
                      f'<span>{label}</span><div>{images}</div>{detail}</article>'))
    empty = sum(c['status'] == 'empty' for c in cases)
    failed = sum(c['status'].startswith('failed') for c in cases)
    changed = sum(c['status'] == 'changed' for c in cases)
    missing = sum(bool(c.get('skipped')) for c in cases)
    count = sum('targets' in c for c in cases) - empty
    coins = sum('mask' in c for c in cases)
    objects = sum(200 <= c['id'] < 300 for c in cases)
    summary = (f'{count} room entries · {coins} coin pickups · {objects} object checks · '
               f'{failed} failed · {changed} changed · {empty} unused slots · '
               f'{missing} rooms with skipped sprite IDs')
    print(summary)
    if not failed and (args.record or not known):
        baseline.write_text(json.dumps(hashes, indent=2))
        print('Recorded native frame baseline', baseline)
    (args.output / 'results.json').write_text(json.dumps(cases, indent=2))
    (args.output / 'index.html').write_text(f"""<!doctype html><html lang="en"><meta charset="utf-8">
<meta name="viewport" content="width=device-width, initial-scale=1">
<title>Newer DS room check</title><style>
body{{font:16px/1.5 system-ui;background:#101721;color:#edf3fd;margin:3vw}}a{{color:#8edcff}}
main,nav,article div{{display:flex;flex-wrap:wrap;gap:12px}}main{{align-items:start}}
article{{background:#1b2737;padding:14px;border-radius:10px}}article p{{color:#ffdc94;margin:4px 0}}
span{{color:#8ce5c0}}.review span{{color:#ff986f}}.review{{outline:2px solid #ff986f}}
img{{display:block;width:256px;max-width:100%;margin-top:10px;image-rendering:pixelated}}
nav{{margin:20px 0}}button{{font:inherit;background:#253549;color:inherit;padding:6px 12px;
border:0;border-radius:6px;cursor:pointer}}button[aria-pressed=true]{{background:#8edcff;color:#101721}}
h1{{margin-bottom:0}}h2{{font-size:18px}}p{{max-width:85ch;color:#b8cadd}}
</style><h1>Newer DS · Native host check</h1><h2>{summary}</h2>
<p>Each room starts at one valid entrance. Object and coin tests place the player near the target.
Changes compare against recorded native frames. A successful load does not verify a full playthrough,
Switch rendering or DS accuracy. The port skips the listed sprite IDs. One coin lies outside all camera views.</p>
<nav aria-label="Show checks">
<button data-kind="all" aria-pressed="true">All checks</button>
<button data-kind="review">Failed or changed · {failed+changed}</button>
<button data-kind="skipped">Missing actors · {missing}</button>
<button data-kind="object">1-2 and 1-3 objects</button>
<button data-kind="room">Room entries</button><button data-kind="coin">Coin pickups</button>
</nav><p id="none" hidden>No failed or changed checks.</p>
<main>{''.join(card for _, _, card in sorted(cards))}</main>
<script>
const buttons = document.querySelectorAll('button')
for (const button of buttons) button.onclick = () => {{
    const filter = button.dataset.kind
    for (const other of buttons) other.setAttribute('aria-pressed', other === button)
    for (const card of document.querySelectorAll('article'))
        card.hidden = filter !== 'all' && !card.classList.contains(filter)
    document.getElementById('none').hidden = !!document.querySelector('article:not([hidden])')
}}
</script></html>""", encoding='utf-8')
    return int(bool(failed or (changed and not args.record)))


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    for name in ('game', 'combined', 'rom', 'output'):
        parser.add_argument(name, type=Path)
    parser.add_argument('--record', action='store_true', help='Replace the comparison baseline after review')
    args = parser.parse_args()
    args.output.mkdir(parents=True, exist_ok=True)
    rooms = list(courses(args.rom.read_bytes(), Path(__file__).resolve().parents[1] / 'decomp'))
    if [c['room'] for c in rooms] != list(range(176)) or sum(c['empty'] for c in rooms) != 4:
        parser.error('Unexpected course inventory')
    cases = rooms + [
        dict(id=201, room=3, name='1-2 · Yoshi coin', entry=0, x=668, y=313, pickup=False),
        dict(id=202, room=3, name='1-2 · Yoshi pickup', entry=0, x=782, y=262, pickup=True),
        dict(id=203, room=6, name='1-3 · Idle blocks', entry=0, x=704, y=840),
        dict(id=204, room=6, name='1-3 · Stepping on blocks', entry=0, x=818, y=808),
        dict(id=205, room=6, name='1-3 · Red blocks over spikes', entry=0, x=1136, y=894),
    ]
    cases.extend([
        dict(id=214, room=6, name='1-3 · Red ring event', entry=0, x=1450, y=863),
        dict(id=216, room=6, name='1-3 · P switch', entry=0, x=2624, y=822),
    ])
    pickups = []
    for c in rooms:
        for target in c['targets']:
            if target['entry'] is not None:
                pickups.append(dict(id=300+len(pickups), room=c['id'],
                                    name=f"{c['name']} · Coin {target['mask'].bit_length()}", **target))
    if len(pickups) != 85:
        parser.error('Unexpected number of testable Yoshi coins')
    cases.extend(pickups)
    with tempfile.TemporaryDirectory() as work:
        run(args, cases, Path(work))
    raise SystemExit(report(args, cases))


if __name__ == '__main__':
    main()
