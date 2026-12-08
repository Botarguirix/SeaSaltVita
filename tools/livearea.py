"""Artes de la LiveArea: de motor/vita/arte (icono 128x128, carga y fondo 960x544) a motor/vita/sce_sys. Uso: livearea.py   (desde la carpeta del proyecto)"""
import os
from PIL import Image
d = 'motor/vita/sce_sys/'; os.makedirs(d + 'livearea/contents', exist_ok=True)
ico, car, fon = (Image.open('motor/vita/arte/%s.png' % f).convert('RGB') for f in ('icono', 'carga', 'fondo'))
def guarda(i, t, n):   # la Vita pide PNG de 8 bits con paleta
    i = i if i.size == t else i.resize(t, Image.LANCZOS)
    v = sorted((p for p in i.getdata() if max(p) > 70), key=lambda p: min(p) - max(p))[:i.width * i.height // 100]   # el 1 % mas vivo (ojos verdes, logo) tiene 72 colores propios
    m = Image.new('RGB', (len(v), 1)); m.putdata(v); col = lambda x, k: (x.quantize(k, Image.Quantize.MEDIANCUT, kmeans=3).getpalette() + [0] * 768)[:k * 3]
    verdes = [p for p in v if p[1] > p[0] + 25]; g = Image.new('RGB', (max(1, len(verdes)), 1)); g.putdata(verdes or [(0, 0, 0)])
    pal = Image.new('P', (1, 1)); pal.putpalette(col(i, 184) + col(m, 48) + col(g, 24))
    i.quantize(palette=pal, dither=Image.Dither.FLOYDSTEINBERG).save(d + n, optimize=True, bits=8); print(n, t, os.path.getsize(d + n) >> 10, 'KB')
guarda(ico, (128, 128), 'icon0.png'); guarda(car, (960, 544), 'pic0.png'); guarda(fon, (840, 500), 'livearea/contents/bg.png')
guarda(car.crop((110, 4, 850, 422)), (280, 158), 'livearea/contents/startup.png')
