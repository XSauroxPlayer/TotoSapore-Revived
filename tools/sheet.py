"""Contact sheet of shots: sheet.py OUT.png shot.bmp... (3 per row, 320x240 each)."""
import sys
from PIL import Image

out, files = sys.argv[1], sys.argv[2:]
cols = 3
sheet = Image.new('RGB', (320 * cols, 240 * ((len(files) + cols - 1) // cols)))
for i, f in enumerate(files):
    sheet.paste(Image.open(f).convert('RGB').resize((320, 240)), ((i % cols) * 320, (i // cols) * 240))
sheet.save(out)
