"""Convert user GIFs to fixed-framing 1-bit nice!view frames. Requires Pillow."""
from pathlib import Path
from PIL import Image, ImageChops, ImageOps
from bisect import bisect_right
import sys

root = Path(__file__).resolve().parent.parent
output = root / 'app/boards/shields/nice_view'

def frames(path, height):
    with Image.open(path) as gif:
        end, times, crops = 0, [], []
        for i in range(gif.n_frames):
            gif.seek(i)
            end += max(20, int(gif.info.get('duration', 100)))
            times.append(end)
            rgb = gif.convert('RGBA')
            bg = Image.new('RGB', gif.size)
            bg.paste(rgb, mask=rgb.getchannel('A'))
            sample = bg.resize((min(bg.width, 320), min(bg.height, 320)))
            w, h = sample.size
            corners = [sample.getpixel(p) for p in [(0,0),(0,h-1),(w-1,0),(w-1,h-1)]]
            color = tuple(sorted(c)[1] for c in zip(*corners))
            diff = ImageChops.difference(bg, Image.new('RGB', gif.size, color))
            r,g,b = diff.split()
            mask = ImageChops.lighter(ImageChops.lighter(r,g),b).point(lambda x: 255 if x>34 else 0)
            box = mask.getbbox()
            if box:
                crops.append(box)
        if not crops:
            raise ValueError(f'No foreground detected in {path}')
        x0,y0,x1,y1 = [f(col) for col,f in zip(zip(*crops),(min,min,max,max))]
        scale = min(66/(x1-x0), (height-2)/(y1-y0))
        size = (max(1,round((x1-x0)*scale)), max(1,round((y1-y0)*scale)))
        count = min(32,max(2,round(end/100))) if gif.n_frames>1 else 1
        print(path, gif.size, 'subject', (x0,y0,x1,y1), 'render', size, 'samples', count)
        for i in range(count):
            gif.seek(bisect_right(times, i*end/count))
            img = gif.convert('RGBA')
            base = Image.new('RGB',gif.size)
            base.paste(img,mask=img.getchannel('A'))
            gray = ImageOps.grayscale(base)
            if i == 0:
                invert = gray.getpixel((0,0)) > 140
            if invert:
                gray = ImageOps.invert(gray)
            gray = gray.crop((x0,y0,x1,y1)).resize(size,Image.Resampling.LANCZOS)
            if gif.n_frames == 1:
                gray = ImageOps.autocontrast(gray,cutoff=1)
            canvas = Image.new('L',(68,height))
            canvas.paste(gray,((68-size[0])//2,(height-size[1])//2))
            # Fixed ordered dither avoids moving speckles between frames.
            pattern = [0,8,2,10,12,4,14,6,3,11,1,9,15,7,13,5]
            bits = Image.new('1',canvas.size)
            for y in range(height):
                for x in range(68):
                    bits.putpixel((x,y),255 if canvas.getpixel((x,y))>55+pattern[4*(y%4)+x%4]*9 else 0)
            yield bits

def encode(path, height, top):
    images = list(frames(path,height))
    enlarged = [im.resize((272,height*4),Image.Resampling.NEAREST) for im in images]
    enlarged[0].save(path.with_suffix('.preview.png'))
    enlarged[0].save(output.parents[3] / ('left-preview.gif' if top else 'right-preview.gif'),
                     save_all=True, append_images=enlarged[1:], loop=0,
                     duration=100 if top else round(3800/len(images)))
    data = ',\n'.join('{' + ','.join(map(str,img.tobytes())) + '}' for img in images)
    duration = 3800 if not top else len(images)*100
    return f"""
static const unsigned char pictures[{len(images)}][{9*height}] = {{
{data}
}};
static inline bool source_pixel(unsigned ms, int x, int y, unsigned speed) {{
    (void)speed;
    int row = y - {top};
    if ({len(images)} == 1 && {top} && (ms/180)%4 == 1) row--;
    if (row < 0 || row >= {height}) return false;
    unsigned index = (ms % {duration}) * {len(images)} / {duration};
    return pictures[index][9*row + x/8] & (128 >> (x%8));
}}
"""

def convert(side, path):
    height, top = (110, 18) if side == 'left' else (160, 0)
    header = output / f'lily58_{side}.h'
    header.write_text('#pragma once\n' + encode(path, height, top))

if __name__ == '__main__':
    folder = root / 'lily58'
    if len(sys.argv) == 3:
        sources = dict(zip(('left', 'right'), map(Path, sys.argv[1:])))
    elif len(sys.argv) == 1:
        sources = {}
        for side, names in {
            'left': ['left.gif', 'dfscbpz-657bc8d6-1e9d-42e1-9647-8393056afe34.gif',
                     'goku_2(2).gif', 'goku_2.gif'],
            'right': ['right.gif', 'dfrmrmv-79636a1e-cc4f-43d5-90fb-8ba1b813805a.gif']
        }.items():
            for name in names:
                if (folder / name).is_file():
                    sources[side] = folder / name
                    break
        if not sources:
            raise SystemExit('Name the artwork left.gif or right.gif in lily58/')
    else:
        raise SystemExit('Usage: python3 lily58/convert.py [left.gif right.gif]')
    for side, path in sources.items():
        convert(side, path)
