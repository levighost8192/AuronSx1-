#!/usr/bin/env python3
"""Gera os icones do app (launcher) a partir de android/icon/AuronSx1_icon_source.png.
Uso (na pasta do projeto): python3 tools/make_icons.py   (precisa de Pillow)
Saida: android/app/src/main/res/mipmap-*/ (ic_launcher, ic_launcher_round, ic_launcher_foreground) e android/icon/AuronSx1_icon_512.png"""
import os, sys
from PIL import Image, ImageDraw
root = os.path.join(os.path.dirname(os.path.abspath(__file__)), '..')
src = Image.open(os.path.join(root, 'android/icon/AuronSx1_icon_source.png')).convert('RGB')
res = os.path.join(root, 'android/app/src/main/res')
DENS = {'mdpi': 1, 'hdpi': 1.5, 'xhdpi': 2, 'xxhdpi': 3, 'xxxhdpi': 4}
BG = (0, 0, 0)

def framed(size, scale):
    """imagem-fonte reduzida/ampliada por `scale` (1 = ocupa o quadro todo) e centralizada num quadro size x size de fundo preto"""
    n = max(1, round(size * scale)); im = src.resize((n, n), Image.LANCZOS); out = Image.new('RGB', (size, size), BG)
    out.paste(im, ((size - n) // 2, (size - n) // 2)); return out

def masked(size, shape):
    ss = 4; big = framed(size * ss, 1.15)           # supersampling para a borda da mascara ficar lisa
    m = Image.new('L', big.size, 0); d = ImageDraw.Draw(m)
    if shape == 'circle': d.ellipse((0, 0, big.size[0] - 1, big.size[1] - 1), fill=255)
    else: d.rounded_rectangle((0, 0, big.size[0] - 1, big.size[1] - 1), radius=int(big.size[0] * 0.18), fill=255)
    big = big.convert('RGBA'); big.putalpha(m); return big.resize((size, size), Image.LANCZOS)

for name, k in DENS.items():
    d = os.path.join(res, 'mipmap-' + name); os.makedirs(d, exist_ok=True)
    masked(round(48 * k), 'square').save(os.path.join(d, 'ic_launcher.png'))            # aparelhos Android 7.x (sem icone adaptativo)
    masked(round(48 * k), 'circle').save(os.path.join(d, 'ic_launcher_round.png'))
    # camada da frente do icone adaptativo: 108dp, com o cubo dentro da zona segura (circulo de 66dp)
    framed(round(108 * k), 0.80).save(os.path.join(d, 'ic_launcher_foreground.png'))
framed(512, 1.0).save(os.path.join(root, 'android/icon/AuronSx1_icon_512.png'))
print('icones gerados em', res)
