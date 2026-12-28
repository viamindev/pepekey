"""Export the Linux and Windows icons after running build.sh on macOS."""
from pathlib import Path
import struct

root = Path(__file__).resolve().parents[1]
icons = root / 'target/PepeKey.iconset'
sizes = [16, 32, 64, 128, 256]
images = [(icons / (f'icon_{n}x{n}.png' if n != 64 else 'icon_32x32@2x.png')).read_bytes()
          for n in sizes]
(root / 'linux/pepekey.png').write_bytes(images[3])
table = bytearray(struct.pack('<HHH', 0, 1, len(images)))
offset = 6 + 16 * len(images)
for size, image in zip(sizes, images):
    table.extend(struct.pack('<BBBBHHII', size % 256, size % 256, 0, 0, 1, 32, len(image), offset))
    offset += len(image)
(root / 'windows/PepeKey.ico').write_bytes(table + b''.join(images))
