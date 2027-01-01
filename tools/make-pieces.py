#!/usr/bin/env python3
"""Draws assets/pieces/<px>.png, the twelve pieces side by side, from the drawings in assets/pieces/cburnett, and the same
of the app's own sets (tools/draw-pieces.py) in their folders.
On Windows, with Pillow and Edge or Chrome (which draws them):   python tools/make-pieces.py
Only needed again when the drawings change: the pictures are kept in the project."""
import io, os, pathlib, subprocess, sys, tempfile
from PIL import Image
here = pathlib.Path(__file__).resolve().parent.parent / 'assets/pieces'
browser = next((p for p in (r'C:\Program Files (x86)\Microsoft\Edge\Application\msedge.exe', r'C:\Program Files\Google\Chrome\Application\chrome.exe') if os.path.exists(p)), None)
if not browser: sys.exit('needs Edge or Chrome')
ORDER = [c + p for c in 'wb' for p in 'PNBRQK']  # (as src/ui/pieces.cpp has it)
for size, name in [(size, name) for name in sys.argv[1:] or ('cburnett', 'club', 'simple', 'banana') for size in (20, 60, 150, 32, 96, 240)]:    # (20, 60 and 150 units on the RG DS, and the same on the RG DS Plus)
    svgs = ''.join((here / f'{name}/{n}.svg').read_text(encoding='utf8') for n in ORDER)
    with tempfile.TemporaryDirectory(ignore_cleanup_errors=True) as d:
        page, shot = pathlib.Path(d) / 'p.html', pathlib.Path(d) / 'p.png'
        page.write_text(f'<!DOCTYPE html><style>*{{margin:0}}body{{display:flex;width:{size * 12}px}}svg{{flex:none;display:block;width:{size}px;height:{size}px}}</style>{svgs}', encoding='utf8')
        # (a window at least as wide as the browser allows, cut afterwards)
        subprocess.run([browser, '--headless=new', '--disable-gpu', '--no-first-run', f'--user-data-dir={d}/profile', '--hide-scrollbars', '--force-device-scale-factor=1',
            '--default-background-color=00000000', f'--window-size={size * 12},400', f'--screenshot={shot}', page.as_uri()], check=True, stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL, timeout=60)
        img = Image.open(io.BytesIO(shot.read_bytes())).convert('RGBA').crop((0, 0, size * 12, size))
    if img.getpixel((0, 0))[3] or not all(img.crop((i * size, 0, (i + 1) * size, size)).getbbox() for i in range(12)): sys.exit('the picture came out wrong')
    to = here / ('' if name == 'cburnett' else name) / f'{size}.png'
    img.save(to, optimize=True)
    print(name, to.name, img.size, to.stat().st_size, 'bytes')
