"""Convert user GIFs to portrait 1-bit nice!view frames. Requires Pillow."""
from pathlib import Path
from PIL import Image, ImageChops, ImageOps, ImageFilter
from bisect import bisect_right
import sys

root = Path(__file__).resolve().parent.parent
output = root / 'app/boards/shields/nice_view'

# Shot-specific camera for the uploaded 800x600 clip. Positions use the
# original pixel coordinates. Each crop has a 17:40 aspect ratio.
def portrait(gif):
    shots = [
        (0,400,300,600),(2,375,300,600),(4,380,300,600),(6,370,300,600),
        (8,365,300,600),(10,360,300,600),(12,360,300,600),(14,360,300,600),
        (16,360,300,600),(18,360,300,600),(19,350,300,600),
        (21,325,300,600),(22,335,300,600),(24,410,300,600),(26,355,300,600),
        (29,350,300,600),(32,380,300,600),(35,420,300,600),(38,410,360,480),
        (40,350,300,600),(42,395,240,480),(44,405,240,480),(46,410,240,480),
        (50,334,300,600),(51,334,300,600),(53,362,300,600),
        (55,385,300,600),(57,342,300,600),(60,330,300,600),(63,220,300,600),
        (66,194,300,600),(68,194,300,600),(70,470,300,600),(73,508,300,600),
        (76,415,300,600),(78,375,300,600),(79,218,295,440),
        (80,192,310,520),(82,192,310,520),(84,172,305,560),(86,148,300,600),
        (88,128,300,600),(91,128,300,600),(94,146,300,600),(98,202,300,600),
        (101,202,295,520),(103,206,295,520),(105,202,295,520),
        (108,300,300,480),(110,306,300,520),(112,325,300,600),
        (114,365,300,600),(116,365,240,480),(118,365,240,480),
        (119,415,300,600),(121,410,300,600),(124,378,300,600),(126,387,300,600)
    ]
    for index,cx,cy,h in shots:
        gif.seek(index)
        w = h*17//40
        x = max(0,min(800-w,cx-w//2))
        y = max(0,min(600-h,cy-h//2))
        rgb = gif.convert('RGB').crop((x,y,x+w,y+h))
        # Remove the flat slate background without erasing dark outlines.
        diff = ImageChops.difference(rgb,Image.new('RGB',rgb.size,(50,60,88)))
        r,g,b = diff.split()
        matte = ImageChops.lighter(ImageChops.lighter(r,g),b).point(lambda p:255 if p<14 else 0)
        gray = ImageOps.grayscale(rgb).point(lambda p: int(255*(p/255)**0.84))
        gray.paste(0,mask=matte)
        yield monochrome(gray.resize((68,160),Image.Resampling.LANCZOS))

def monochrome(canvas):
    pattern = (0,8,2,10,12,4,14,6,3,11,1,9,15,7,13,5)
    bits = Image.new('1',canvas.size)
    pixels = canvas.load()
    for y in range(canvas.height):
        for x in range(canvas.width):
            bits.putpixel((x,y),255 if pixels[x,y]>52+pattern[4*(y%4)+x%4]*11 else 0)
    return bits

def powered_frames(gif):
    # The supplied animation has a clean powered-up pose at 14 and
    # alternating hair and aura frames at 15–23. Reserve index zero for idle.
    for index in (14, 15, 16, 17, 18, 19, 20, 21, 22):
        gif.seek(index)
        rgb = gif.convert('RGBA')
        base = Image.new('RGB', gif.size)
        base.paste(rgb, mask=rgb.getchannel('A'))
        # Keep the same scale and anchor as the aura frames on both transitions.
        crop = base.crop((202, 120, 402, 444))
        gray = ImageOps.grayscale(crop).resize((68, 110), Image.Resampling.LANCZOS)
        bits = monochrome(gray.point(lambda v: int(255*(v/255)**0.78)))
        if index == 14:
            # A one-pixel light rim with a dark inner keyline separates
            # the sprite's dark hair, gloves and boots from the background.
            mask = gray.point(lambda v: 255 if v > 22 else 0)
            # Pad the closing operation so the rim follows the boots at the bottom.
            mask = ImageOps.expand(mask, border=2).filter(ImageFilter.MaxFilter(5))
            mask = ImageOps.crop(mask.filter(ImageFilter.MinFilter(5)), border=2)
            outer = mask.filter(ImageFilter.MaxFilter(3))
            rim = ImageChops.subtract(outer, mask)
            bits.paste(255, mask=rim)
        yield bits

def frames(path, height):
    with Image.open(path) as gif:
        if height == 110 and gif.size == (600,600) and gif.n_frames == 24:
            yield from powered_frames(gif)
            return
        if height == 160 and gif.size == (800,600) and gif.n_frames == 129:
            yield from portrait(gif)
            return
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
        if height == 160:
            x0,y0,x1,y1 = 0,0,*gif.size
            scale = max(68/x1,160/y1)
        else:
            scale = min(82/(x1-x0),106/(y1-y0))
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
            yield monochrome(canvas)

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
static inline bool source_pixel(unsigned ms, int x, int y, unsigned active) {{
    int row = y - {top};

    if (row < 0 || row >= {height}) return false;
    unsigned index = (ms % {duration}) * {len(images)} / {duration};
    if ({top} != 0) index = active && {len(images)} > 1 ? 1 + (ms/120) % {max(1,len(images)-1)} : 0;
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
