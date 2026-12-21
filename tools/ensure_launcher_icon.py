#!/usr/bin/env python3
"""Garante que o app tenha icone de launcher.
Se o pacote de assets (com o carro) nao foi extraido, gera um icone neon simples
para o build nao falhar por recurso ausente."""
import os, subprocess, sys
ROOT = os.path.abspath(os.path.join(os.path.dirname(__file__), '..'))
FG = os.path.join(ROOT, 'app/src/main/res/drawable-nodpi/ic_launcher_foreground.png')
if os.path.exists(FG):
    print('Icone do pacote encontrado:', FG); sys.exit(0)
try:
    from PIL import Image, ImageDraw
except ImportError:
    subprocess.check_call([sys.executable, '-m', 'pip', 'install', '--quiet', 'pillow'])
    from PIL import Image, ImageDraw
S = 432
img = Image.new('RGBA', (S, S), (0, 0, 0, 0))
d = ImageDraw.Draw(img)
d.polygon([(70,250),(120,200),(200,170),(300,170),(360,215),(372,250),(372,268),(70,268)], fill=(40,150,200,255))
d.polygon([(150,205),(205,182),(290,182),(335,215),(150,215)], fill=(15,25,45,255))
for cx in (130, 312):
    d.ellipse([cx-34, 236, cx+34, 304], fill=(10,12,20,255), outline=(120,230,255,255), width=6)
d.line([(60,318),(372,318)], fill=(40,200,255,255), width=5)
os.makedirs(os.path.dirname(FG), exist_ok=True)
img.save(FG)
print('Icone padrao gerado (pacote de assets ausente):', FG)
