"""The README's pictures, in the shape the sister projects (Tidepool, SlideTag Studio) use: a wordmark, a banner of the panel three ways,
and three slanted buttons that link to the site. Drawn from renders of the panel's own code (npm run preview) and from a picture made here,
so that nothing is anybody's cover.

    python3 scripts/media.py            writes build/media/dunes.jpg (the picture), then docs/media/*.png and site/src/pictures/*.png
                                        from the renders in build/media, which it makes with npm run preview when they are missing

Needs Pillow (python3 -m pip install pillow) and, for the renders, node and g++. The welcome page's pictures are the same renders, as 256-color PNGs.
"""
from pathlib import Path
import math
from PIL import Image, ImageDraw, ImageFilter, ImageFont

ROOT = Path(__file__).resolve().parent.parent
RENDERS, OUT, SITE = ROOT / 'build/media', ROOT / 'docs/media', ROOT / 'site/src/pictures'
GROUND, TEAL, AMBER, INK = (4, 12, 14), (69, 181, 196), (242, 181, 68), (191, 227, 232)
BOLD = next(p for p in ['/usr/share/fonts/liberation-sans-fonts/LiberationSans-Bold.ttf', '/usr/share/fonts/dejavu-sans-fonts/DejaVuSans-Bold.ttf',
                        '/usr/share/fonts/truetype/liberation/LiberationSans-Bold.ttf', '/usr/share/fonts/truetype/dejavu/DejaVuSans-Bold.ttf'] if Path(p).exists())


def cover(size=640):
    """An original picture, the "cover" in every render: a sun over violet dunes."""
    im = Image.new('RGB', (size, size)); d = ImageDraw.Draw(im)
    for y in range(size):
        f = y / size; d.line([(0, y), (size, y)], fill=(int(18 + 230 * f ** 1.6), int(10 + 90 * f ** 2), int(40 + 60 * (1 - f) * f)))
    d.ellipse([size * .3, size * .22, size * .7, size * .62], fill=(255, 214, 120))
    for i, (c, h) in enumerate([((120, 40, 110), .58), ((70, 20, 90), .68), ((40, 10, 60), .8)]):
        pts = [(x, size * h + math.sin(x / size * math.pi * (2 + i) + i) * size * .06) for x in range(0, size + 1, 8)] + [(size, size), (0, size)]
        d.polygon(pts, fill=c)
    return im.filter(ImageFilter.GaussianBlur(1.2))


def mark(size):
    """The site's mark (site/pwa.mjs): a cover of 6 x 6 LEDs, teal to amber, with a play sign cut out of it."""
    n, im = 6, Image.new('RGBA', (size, size), (0, 0, 0, 0)); d = ImageDraw.Draw(im); cell = size / n
    for j in range(n):
        for i in range(n):
            if 2 <= i <= 4 and abs(j - 2.5) <= (4 - i) * .75 + .3: continue
            f = (i + j) / (2 * n); c = tuple(round(a + (b - a) * f) for a, b in zip(TEAL, AMBER))
            d.rounded_rectangle([i * cell + cell * .09, j * cell + cell * .09, (i + 1) * cell - cell * .09, (j + 1) * cell - cell * .09], radius=cell * .18, fill=c)
    return im


def wordmark(dark=True, w=1100, h=200):
    im = Image.new('RGBA', (w, h), (0, 0, 0, 0)); d = ImageDraw.Draw(im)
    m = mark(132); im.alpha_composite(m, (0, (h - 132) // 2))
    font = ImageFont.truetype(BOLD, 118); color = (232, 234, 237, 255) if dark else (12, 28, 32, 255)
    d.text((170, h // 2), 'Now Playing', font=font, fill=color, anchor='lm')
    return im


def slanted(w, h, skew=28, border=3):
    """A parallelogram mask and its teal outline, leaning right as the family's buttons do."""
    mask = Image.new('L', (w, h), 0); ImageDraw.Draw(mask).polygon([(skew, 0), (w - 1, 0), (w - 1 - skew, h - 1), (0, h - 1)], fill=255)
    line = Image.new('RGBA', (w, h), (0, 0, 0, 0)); ImageDraw.Draw(line).polygon([(skew, 0), (w - 1, 0), (w - 1 - skew, h - 1), (0, h - 1)], outline=TEAL + (255,), width=border)
    return mask, line


def button(label, render, w=440, h=116, crop=(0.05, 0.35)):
    """A slanted button: a strip of a render's LEDs behind the label."""
    im = Image.open(RENDERS / render).convert('RGB')
    s = im.size[0]; y0 = int(s * crop[1]); strip = im.crop((int(s * crop[0]), y0, int(s * crop[0]) + int(s * .9), y0 + int(s * .9 * h / w))).resize((w, h), Image.LANCZOS)
    strip = Image.blend(strip, Image.new('RGB', (w, h), GROUND), .35)
    mask, line = slanted(w, h)
    out = Image.new('RGBA', (w, h), (0, 0, 0, 0)); out.paste(strip, (0, 0), mask); out.alpha_composite(line)
    d = ImageDraw.Draw(out); font = ImageFont.truetype(BOLD, 44)
    for dx, dy in [(-2, 0), (2, 0), (0, -2), (0, 2), (0, 0)]:
        d.text((w / 2 + dx, h / 2 + dy), label, font=font, fill=(0, 0, 0, 170) if (dx or dy) else (236, 240, 242, 255), anchor='mm')
    return out


def banner(w=1400, h=460):
    """The panel three ways: a cover with the title, paused with the clock over it, the clock alone, as slanted panes on the ground."""
    out = Image.new('RGB', (w, h), GROUND); names = ['cover-title.png', 'paused.png', 'clock-large.png']; skew = 36; pane = (w + 2 * skew) // 3
    for k, n in enumerate(names):
        im = Image.open(RENDERS / n).convert('RGB').resize((h, h), Image.LANCZOS)
        x0 = k * (pane - skew)
        tile = Image.new('RGB', (pane, h), GROUND); tile.paste(im, ((pane - h) // 2, 0))
        mask = Image.new('L', (pane, h), 0); ImageDraw.Draw(mask).polygon([(skew if k else 0, 0), (pane - 1, 0), (pane - 1 - (skew if k < 2 else 0), h - 1), (0, h - 1)], fill=255)
        out.paste(tile, (x0, 0), mask)
        if k: ImageDraw.Draw(out).line([(x0 + skew, 0), (x0, h - 1)], fill=TEAL, width=3)
    return out


RENDER = {  # file in build/media: the options of npm run preview that draw it
    'cover.png': ['--image', 'build/media/dunes.jpg', '--state', 'playing', '--progress', '0.4'],
    'cover-title.png': ['--image', 'build/media/dunes.jpg', '--state', 'playing', '--title', 'Dunes - Someone', '--at', '1600', '--progress', '0.4'],
    'paused.png': ['--image', 'build/media/dunes.jpg', '--state', 'paused', '--paused', 'clock-over', '--face', 'corner', '--time', '21:07'],
    'clock-large.png': ['--state', 'idle', '--idle', 'clock', '--face', 'large', '--time', '21:07'],
    'clock-analog.png': ['--state', 'idle', '--idle', 'clock', '--face', 'analog', '--time', '21:07'],
}

if __name__ == '__main__':
    import subprocess
    OUT.mkdir(parents=True, exist_ok=True); SITE.mkdir(parents=True, exist_ok=True); RENDERS.mkdir(parents=True, exist_ok=True)
    if not (RENDERS / 'dunes.jpg').exists(): cover().save(RENDERS / 'dunes.jpg', quality=92)
    for name, options in RENDER.items():
        if not (RENDERS / name).exists(): subprocess.run(['node', str(ROOT / 'scripts/preview.mjs'), *options, '--out', str(RENDERS / name), '--dot', '12'], check=True, cwd=ROOT)
    wordmark(True).save(OUT / 'wordmark-dark.png', optimize=True); wordmark(False).save(OUT / 'wordmark-light.png', optimize=True)
    banner().save(OUT / 'banner.png', optimize=True)
    for label, render, file in [('What it is', 'paused.png', 'btn-what.png'), ('Install it', 'clock-analog.png', 'btn-install.png'), ('Spotify', 'cover.png', 'btn-spotify.png')]:
        button(label, render).save(OUT / file, optimize=True)
    for n in ['cover-title', 'paused', 'clock-large', 'clock-analog', 'cover']:
        im = Image.open(RENDERS / f'{n}.png').convert('RGB').quantize(colors=256, method=Image.Quantize.MEDIANCUT, dither=Image.Dither.NONE)
        im.save(SITE / f'{n}.png', optimize=True)
    print('docs/media and site/src/pictures written')
