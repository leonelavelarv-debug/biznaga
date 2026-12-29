"""Compara los colores dibujados por la GPU (decodificador ETC2 ajeno al nuestro) con los del original."""
import sys
COL = C = [(220,30,30),(30,200,40),(40,60,220),(230,210,40)]
def ppm(r): d = open(r, 'rb').read(); n = d.index(b'\n') + 1; w, h = map(int, d[:n].split()[1:3]); return w, h, d[n:]
def revisa(r, formas, alfa=(255,)*4):
    w, h, p = ppm(f'{sys.argv[1]}/{r}')
    for i, (tw, th) in enumerate(formas):
        x, y = 20 + i % 4*155, 50 + i//4*138; k = 110/max(tw, th); mw, mh = tw*k, th*k
        for q, c in enumerate(C):
            X, Y = int(x + mw*(.25 + .5*(q % 2))), int(y + mh*(.25 + .5*(q//2))); v = p[(Y*w+X)*3:(Y*w+X)*3+3]; c = [(a*alfa[q] + b*(255-alfa[q]))/255 for a, b in zip(c, (0x30,0x38,0x40))]; e = max(abs(a-b) for a, b in zip(v, c)); assert e <= 14, f'{r} textura {i} cuadrante {q}: {tuple(v)} en vez de {c}'
    print(f'OK: {r}, {len(formas)} texturas con los colores correctos')
def cuenta(r, m): w, h, p = ppm(f'{sys.argv[1]}/{r}'); n = sum(1 for i in range(0, len(p), 3) if max(p[i:i+3]) - min(p[i:i+3]) > 60); assert n > m, (r, n); print(f'OK: {r}, {n} pixeles de malla')
revisa('ps2_0.ppm', [(32,64),(64,64),(128,128)]); revisa('wii_0.ppm', [(64,32),(64,64),(128,64)]); revisa('n3ds_0.ppm', [(64,64)])
cuenta('ps2_1.ppm', 8000); cuenta('ps2_2.ppm', 3000)
revisa('png_0.ppm', [(64,64)], (255,180,100,0))
revisa('vita_0.ppm', [(64,64),(64,128),(64,64),(64,64),(128,64)]); revisa('juego_0.ppm', [(128,64),(64,64),(64,64),(64,64),(64,128)])
w, h, p = ppm(sys.argv[1] + '/lienzo.ppm'); fila = [p[(y*w + w//2)*3] > 128 for y in range(h)]; assert (fila.index(True), sum(fila)) in ((58, 363), (59, 362), (58, 362), (59, 363)), (fila.index(True), sum(fila)); print('OK: lienzo de 960x544 centrado con franjas')
revisa('re4_0.ppm', [(32,32),(32,32),(32,32),(64,64)]); cuenta('re4_1.ppm', 5000); cuenta('re4_4.ppm', 60000)
w, h, p = ppm(sys.argv[1] + '/re4_4.ppm'); q = lambda x, y: tuple(p[(y*w+x)*3:(y*w+x)*3+3])
for x, y, c in ((40,150,COL[1]),(40,380,COL[3]),(450,150,COL[0]),(450,400,COL[2]),(600,200,COL[1])): assert max(abs(a-b) for a, b in zip(q(x,y), c)) <= 14, (x, y, q(x,y))
print('OK: sala de RE4 con cada objeto en su lugar')
