"""Pack the user's DS banner artwork as a Switch homebrew icon."""
import struct
import sys
from PIL import Image

with open(sys.argv[1], 'rb') as rom:
    rom.seek(0x68)
    banner, = struct.unpack('<I', rom.read(4))
    rom.seek(banner + 0x20)
    tiles = rom.read(512)
    colors = struct.unpack('<16H', rom.read(32))

# Four rows of four 8x8 tiles, low nibble first, with a BGR555 palette.
palette = [tuple(((c >> shift) & 31) * 255 // 31 for shift in (0, 5, 10))
           for c in colors]
icon = Image.new('RGB', (32, 32))
for y in range(32):
    for x in range(32):
        tile = (y // 8) * 4 + x // 8
        pair = tiles[tile * 32 + (y % 8) * 4 + (x % 8) // 2]
        icon.putpixel((x, y), palette[(pair >> (4 * (x % 2))) & 15])
icon.resize((256, 256), Image.Resampling.NEAREST).save(sys.argv[2], quality=98, subsampling=0)
