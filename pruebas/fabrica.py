"""Fabrica juegos falsos de PS2, GameCube, Wii y 3DS (sin contenido comercial) para probar el convertidor de punta a punta."""
import os, struct, sys, math, zlib
S = struct.pack
def img(w, h):  # cuadrantes: rojo, verde, azul, amarillo + diagonal
    r = []
    for y in range(h):
        for x in range(w):
            r.append([(220,30,30),(30,200,40),(40,60,220),(230,210,40)][(x >= w//2) + 2*(y >= h//2)])
    return r
COL = [(220,30,30),(30,200,40),(40,60,220),(230,210,40)]
def idx(w, h): return [(x >= w//2) + 2*(y >= h//2) for y in range(h) for x in range(w)]
def csm1(i): return (i & ~0x18) | (i & 8) << 1 | (i & 16) >> 1
def paleta(n, swz):
    p = [(0,0,0,128)]*n
    for i, c in enumerate(COL): p[i*9 % n] = c + (128,)
    q = [p[csm1(i)] for i in range(n)] if swz else p
    return b''.join(bytes(c) for c in q)
def tim2(w, h):
    im = bytes(i*9 for i in idx(w, h)); cl = paleta(256, True)
    pic = S('<IIIHHBBBBHH', 48+len(im)+len(cl), len(cl), len(im), 48, 256, 0, 1, 3, 5, w, h) + b'\0'*24
    return b'TIM2' + bytes([4,0]) + S('<H', 1) + b'\0'*8 + pic + im + cl
def tr(i, d, v=0x1C020065): return S('<III', i, len(d), v) + d
def cad(s): s = s.encode() + b'\0'; return tr(2, s + b'\0'*(-len(s) % 4))
def swizzle8(px, w, h):  # formula publica clasica (independiente de las tablas del convertidor)
    out = bytearray(w*h)
    for y in range(h):
        for x in range(w):
            bl = (y & ~15)*w + (x & ~15)*2; sel = (((y+2) >> 2) & 1)*4; py = (((y & ~3) >> 1) + (y & 1)) & 7
            out[bl + py*w*2 + ((x+sel) & 7)*4 + ((y >> 1) & 1) + ((x >> 2) & 2)] = px[y*w+x]
    return bytes(out)
def txd_ps2(nom, w, h):
    im = swizzle8(bytes(i*9 for i in idx(w, h)), w, h); d = b'\0'*0x50 + im; pal = b'\0'*0x50 + paleta(256, True)
    cab = S('<IIII', w, h, 8, 0x20000 | 0x2500) + b'\0'*32 + S('<IIII', len(d), len(pal), len(d)+len(pal), 0xFC0)
    nat = tr(0x15, tr(1, b'PS2\0' + S('<I', 0x1106)) + cad(nom) + cad('') + tr(1, tr(1, cab) + tr(1, d + pal)) + tr(3, b''))
    return tr(0x16, tr(1, S('<HH', 1, 6)) + nat + tr(3, b''))
def dff(tex, n=16):  # toro
    V, N, U, T = [], [], [], []
    for i in range(n+1):
        for j in range(n+1):
            a, b = 2*math.pi*i/n, 2*math.pi*j/n; r = 1 + .4*math.cos(b)
            V += [r*math.cos(a), .4*math.sin(b), r*math.sin(a)]; N += [math.cos(b)*math.cos(a), math.sin(b), math.cos(b)*math.sin(a)]; U += [i/n*4, j/n*2]
    for i in range(n):
        for j in range(n):
            a = i*(n+1)+j; T += [(a, a+1, a+n+2), (a, a+n+2, a+n+1)]
    nv = (n+1)**2; g = S('<HBBIII', 0x4|0x2|0x10, 1, 0, len(T), nv, 1) + S(f'<{len(U)}f', *U)
    for a, b, c in T: g += S('<HHHH', b, a, 0, c)
    g += S('<4fII', 0, 0, 0, 1.4, 1, 1) + S(f'<{len(V)}f', *V) + S(f'<{len(N)}f', *N)
    mat = tr(7, tr(1, S('<I4BII3f', 0, 255,255,255,255, 0, 1, 1, 1, 1)) + tr(6, tr(1, S('<I', 0x1106)) + cad(tex) + cad('') + tr(3, b'')) + tr(3, b''))
    geo = tr(0xF, tr(1, g) + tr(8, tr(1, S('<Ii', 1, -1)) + mat) + tr(3, b''))
    fr = tr(0xE, tr(1, S('<I', 1) + S('<12f', 1,0,0,0,1,0,0,0,1, 0,0,0) + S('<iI', -1, 0)))
    return tr(0x10, tr(1, S('<III', 1, 0, 0)) + fr + tr(0x1A, tr(1, S('<I', 1)) + geo) + tr(0x14, tr(1, S('<IIII', 0, 0, 5, 0)) + tr(3, b'')) + tr(3, b''))
def vag(n=200, hz=22050):  # cuadrada con el filtro 0
    d = b''.join(bytes([4, 0]) + bytes([0x33 if (k//4) % 2 else 0xDD])*14 for k in range(n)) + bytes([0, 7]) + b'\0'*14
    return b'VAGp' + S('>III', 32, 0, len(d)) + S('>I', hz) + b'\0'*12 + b'prueba'.ljust(16, b'\0') + d
def elf():
    cod = S('<I', 0x4A000000)*8 + S('<II', 0x03E00008, 0)*32 + b'RenderWare\0PsIIgs\0'.ljust(32, b'\0')
    return b'\x7fELF' + bytes([1,1,1]) + b'\0'*9 + S('<HHIIIIIHHHHHH', 2, 8, 1, 0x100000, 52, 0, 0, 52, 32, 1, 0, 0, 0) + S('<8I', 1, 84, 0x100000, 0x100000, len(cod), len(cod), 5, 16) + cod
def iso(fs):  # {ruta: datos}, un nivel de carpetas
    dirs = sorted({r.rsplit('/', 1)[0] for r in fs if '/' in r}); lba = 19 + len(dirs); pos = {}
    for r, d in fs.items(): pos[r] = lba; lba += (len(d) + 2047)//2048
    def ent(n, l, t, f): n = n if isinstance(n, bytes) else n.encode(); L = 33 + len(n) + (len(n) + 1) % 2; return (bytes([L, 0]) + S('<I', l) + S('>I', l) + S('<I', t) + S('>I', t) + b'\0'*7 + bytes([f, 0, 0]) + S('<H', 1) + S('>H', 1) + bytes([len(n)]) + n).ljust(L, b'\0')
    def dr(l, pre): 
        b = ent(b'\0', l, 2048, 2) + ent(b'\1', 18, 2048, 2)
        for i, d in enumerate(dirs):
            if not pre: b += ent(d, 19+i, 2048, 2)
        for r, d in fs.items():
            if (r.rsplit('/', 1)[0] if '/' in r else '') == pre: b += ent(r.split('/')[-1].upper() + ';1', pos[r], len(d), 0)
        return b.ljust(2048, b'\0')
    pvd = bytearray(2048); pvd[0:7] = b'\1CD001\1'; pvd[156:190] = ent(b'\0', 18, 2048, 2)
    o = bytes(16*2048) + bytes(pvd) + b'\xffCD001\1'.ljust(2048, b'\0') + dr(18, '') + b''.join(dr(19+i, d) for i, d in enumerate(dirs))
    for d in fs.values(): o += d + b'\0'*(-len(d) % 2048)
    return o
# ---- GX
def r565(c): return (c[0] >> 3) << 11 | (c[1] >> 2) << 5 | c[2] >> 3
def cmpr(w, h):
    p = img(w, h); o = b''
    for by in range(0, h, 8):
        for bx in range(0, w, 8):
            for k in range(4): c = r565(p[(by + k//2*4)*w + bx + k % 2*4]); o += S('>HHI', c, 0 if c else 1, 0)
    return o
def ci8(w, h):
    i = idx(w, h); o = b''
    for by in range(0, h, 4):
        for bx in range(0, w, 8):
            for y in range(4): o += bytes(i[(by+y)*w + bx + x] for x in range(8))
    return o, b''.join(S('>H', r565(c)) for c in COL)
def tpl(f, w, h, d, pal=None):
    b = 12 + 8; cab = S('>III', 0x0020AF30, 1, 12); po = b + 36; pd = po + 12; ini = 96
    return (cab + S('>II', b, po if pal else 0) + S('>HHII', h, w, f, ini) + b'\0'*24 + (S('>HBBII', len(pal)//2, 0, 0, 1, pd) + pal if pal else b'')).ljust(ini, b'\0') + d
def yaz0(d):  # literales y una copia RLE cuando hay ceros
    o = b'Yaz0' + S('>I', len(d)) + b'\0'*8; i = 0
    while i < len(d):
        c, b = 0, b''
        for k in range(8):
            if i >= len(d): break
            n = 0
            while i and n < 17 and i+n < len(d) and d[i+n] == d[i-1]: n += 1
            if n >= 3: b += S('>H', (n-2) << 12); i += n
            else: c |= 0x80 >> k; b += d[i:i+1]; i += 1
        o += bytes([c]) + b
    return o
def u8arc(fs):
    nom = b'\0'; nod = b''; n = len(fs) + 1; no = []
    for r in fs: no.append(len(nom)); nom += r.encode() + b'\0'
    p = (32 + n*12 + len(nom) + 31) & ~31; dat = b''
    for k, d in zip(no, fs.values()): nod += S('>III', k, p + len(dat), len(d)); dat += d + b'\0'*(-len(d) % 32)
    return (S('>IIII', 0x55AA382D, 32, n*12 + len(nom), p) + b'\0'*16 + S('>III', 1 << 24, 0, n) + nod + nom).ljust(p, b'\0') + dat
def brres(nom, w, h):
    t = b'TEX0' + S('>IIIII', 0, 3, 0, 0x40, 0) + b'\0'*4 + S('>HHII', w, h, 14, 1) + b'\0'*24; t = t[:0x40].ljust(0x40, b'\0') + cmpr(w, h)
    g1, g2, no = 8, 8+40, 8+80; tx = 0x80
    root = b'root' + S('>I', 0) + S('>II', 40, 1) + b'\0'*16 + S('>HHHHII', 0, 0, 0, 0, no-g1, g2-g1) + S('>II', 40, 1) + b'\0'*16 + S('>HHHHII', 0, 0, 0, 0, no-g2+16, tx-16-g2)
    return (b'bres' + S('>HHIHH', 0xFEFF, 0, 0, 16, 2) + root + b'Textures(NW4R)\0\0' + nom.encode() + b'\0').ljust(tx, b'\0') + t
def dsp(n=2800):
    d = b''.join(bytes([0x09]) + bytes([0x44 if k % 2 else 0xCC])*7 for k in range(n//14)); c = b'\0'*32
    return S('>IIIHHIII', n, n//14*16, 32000, 0, 0, 0, 0, 2) + c + S('>HHHH', 0, d[0], 0, 0) + b'\0'*(0x60-0x1C-32-8) + d
def dol(): 
    cod = S('>I', 0x4E800020)*40 + S('>I', 0x10000000)*4 + b'nw4r::g3d\0RVL_SDK\0'.ljust(32, b'\0'); return S('>I', 256) + b'\0'*(0x90-4) + S('>I', len(cod)) + b'\0'*(256-0x94) + cod
def boot(i, t, wii): return (i.encode() + b'\0'*18 + (S('>II', 0x5D1C9EA3, 0) if wii else S('>II', 0, 0xC2339F3D)) + t.encode()).ljust(0x440, b'\0')
def gcm(fs):
    b = bytearray(boot('GTSE01', 'Prueba GC', False)); D = dol(); fst = S('>III', 1 << 24, 0, len(fs)+1); nom = b''; dat = b''; base = 0x4000
    for r, d in fs.items(): fst += S('>III', len(nom), base + len(dat), len(d)); nom += r.encode() + b'\0'; dat += d + b'\0'*(-len(d) % 32)
    fst += nom; b[0x420:0x42C] = S('>III', 0x2000, 0x3000, len(fst)); o = bytes(b).ljust(0x2000, b'\0') + D; return o.ljust(0x3000, b'\0') + fst.ljust(0x1000, b'\0') + dat
# ---- 3DS
def morton(i): return (i & 1) | (i >> 1 & 2) | (i >> 2 & 4), (i >> 1 & 1) | (i >> 2 & 2) | (i >> 3 & 4)
def pica565(w, h):
    p = img(w, h); o = b''
    for ty in range(0, h, 8):
        for tx in range(0, w, 8):
            for i in range(64): x, y = morton(i); o += S('<H', r565(p[(ty+y)*w + tx+x]))
    return o
def ctpk(nom, w, h, f, d): return (b'CTPK' + S('<HHIIII', 1, 1, 0x80, len(d), 0, 0) + b'\0'*8 + S('<IIIIHHBBHII', 0x40, len(d), 0, f, w, h, 1, 0, 0, 0, 0) + nom.encode()).ljust(0x80, b'\0') + d
def bclim(w, h, d): return d + b'CLIM' + S('<HHIII', 0xFEFF, 20, 0x02020000, len(d)+40, 1) + b'imag' + S('<IHHII', 16, w, h, 5, len(d))
def sarc(fs):
    nom = b''; e = b''; dat = b''
    for r, d in sorted(fs.items()): e += S('<IIII', 1, 1 << 24 | len(nom)//4, len(dat), len(dat)+len(d)); nom += r.encode() + b'\0'; nom += b'\0'*(-len(nom) % 4); dat += d + b'\0'*(-len(d) % 128)
    c = b'SFAT' + S('<HHI', 12, len(fs), 0x65) + e + b'SFNT' + S('<HH', 8, 0) + nom; p = (20 + len(c) + 127) & ~127
    return (b'SARC' + S('<HHIII', 20, 0xFEFF, p+len(dat), p, 0x100) + c).ljust(p, b'\0') + dat
def cci(fs, cifrado=False):
    dm = S('<IIIIII', 0, 0xFFFFFFFF, 0xFFFFFFFF, 0, 0xFFFFFFFF, 0); fm = b''; dat = b''; k = list(fs.items())
    for i, (r, d) in enumerate(k): n = r.encode('utf-16le'); L = 32 + (len(n)+3 & ~3); fm += (S('<IIQQII', 0, 0xFFFFFFFF if i == len(k)-1 else len(fm)+L, len(dat), len(d), 0xFFFFFFFF, len(n)) + n).ljust(L, b'\0'); dat += d + b'\0'*(-len(d) % 16)
    a = 0x28+4; b = a+len(dm)+4; c = (b+len(fm)+15) & ~15; l3 = (S('<10I', 0x28, 0x28, 4, a, len(dm), b-4, 4, b, len(fm), c) + b'\xff'*4 + dm + b'\xff'*4 + fm).ljust(c, b'\0') + dat
    ivfc = (b'IVFC' + S('<II', 0x10000, 32) + b'\0'*(0x4C-12) + S('<I', 12)).ljust(0x1000, b'\0'); ro = ivfc + l3
    code = S('<I', 0xE12FFF1E)*32 + b'NW4C sead::Heap\0'; ex = (b'.code'.ljust(8, b'\0') + S('<II', 0, len(code))).ljust(0x200, b'\0') + code; ex = ex.ljust(0x400, b'\0'); h = bytearray(0x200); h[0x100:0x104] = b'NCCH'; h[0x150:0x15A] = b'CTR-P-TEST'; h[0x18F] = 0 if cifrado else 4; h[0x1A0:0x1A8] = S('<II', 1, 2); h[0x1B0:0x1B8] = S('<II', 3, (len(ro)+511)//512)
    n = bytearray(0x4000); n[0x100:0x104] = b'NCSD'; n[0x120:0x124] = S('<I', 0x20); return bytes(n) + bytes(h) + ex + ro + b'\0'*(-len(ro) % 512)
def png(w, h):
    p = [c + (a,) for c, a in zip(img(w, h), ((255,180,100,0)[i] for i in idx(w, h)))]; r = b''.join(b'\0' + b''.join(bytes(c) for c in p[y*w:(y+1)*w]) for y in range(h)); ch = lambda t, d: S('>I', len(d)) + t + d + S('>I', zlib.crc32(t+d)); return b'\x89PNG\r\n\x1a\n' + ch(b'IHDR', S('>IIBBBBB', w, h, 8, 6, 0, 0, 0)) + ch(b'IDAT', zlib.compress(r)) + ch(b'IEND', b'')
# ---- PS Vita
def mor(x, y, w, h):
    m = min(w, h); k = m.bit_length()-1; r = 0
    for b in range(k): r |= (y >> b & 1) << 2*b | (x >> b & 1) << 2*b+1
    return r | ((x if w > h else y) >> k) << 2*k
def torcida(f, w, h, t):
    o = bytearray(w*h*t)
    for y in range(h):
        for x in range(w): i = mor(x, y, w, h)*t; o[i:i+t] = f(x, y)
    return bytes(o)
def gxt(ts, pal=b''):  # ts: (tipo, formato, w, h, datos, paleta)
    o = 32 + 32*len(ts); inf = b''; dat = b''
    for ti, f, w, h, d, p in ts: inf += S('<IIiIIIHHHH', o+len(dat), len(d), p, 0, ti, f, w, h, 1, 0); dat += d
    return b'GXT\0' + S('<7I', 0x10000003, len(ts), o, len(dat)+len(pal), 0, len(pal)//1024, 0) + inf + dat + pal
def bc1(c): return S('<HHI', r565(c), 0, 0)
def pv(c): v = 0x8000 | (c[0] >> 3) << 10 | (c[1] >> 3) << 5 | c[2] >> 3; return b'\0'*4 + S('<I', v << 16 | (v & 0xFFFE))
def dds(w, h): q = idx(w//4, h//4); return b'DDS ' + S('<IIII', 124, 0x1007, h, w) + b'\0'*56 + S('<II', 32, 4) + b'DXT1' + b'\0'*40 + b''.join(bc1(COL[i]) for i in q)
def sfo(kv):
    k = b''; d = b''; e = b''
    for a, b in kv.items(): b = b.encode() + b'\0'; e += S('<HHIII', len(k), 0x204, len(b), len(b)+3 & ~3, len(d)); k += a.encode() + b'\0'; d += b + b'\0'*(-len(b) % 4)
    k += b'\0'*(-len(k) % 4); return S('<IIIII', 0x46535000, 0x101, 20+len(e), 20+len(e)+len(k), len(kv)) + e + k + d
def psarc(fs):
    da = ['\n'.join(fs).encode()] + list(fs.values()); n = len(da); z = []; e = b''; cu = b''; nb = 0; bs = []
    for d in da:
        b = [zlib.compress(d[i:i+65536]) for i in range(0, len(d), 65536)]; b = [c if len(c) < len(r) else r for c, r in zip(b, (d[i:i+65536] for i in range(0, len(d), 65536)))]; e += b'\0'*16 + S('>I', nb) + len(d).to_bytes(5, 'big') + b'@@@@@'; z.append(len(cu)); cu += b''.join(b); bs += [len(x) & 65535 for x in b]; nb += len(b)
    toc = 32 + n*30 + nb*2; out = b''
    for i in range(n): q = e[i*30:i*30+30]; out += q[:25] + (toc + z[i]).to_bytes(5, 'big')
    return b'PSAR' + S('>I', 0x10004) + b'zlib' + S('>IIIII', toc, 30, n, 65536, 0) + out + b''.join(S('>H', b) for b in bs) + cu
def vself(): 
    cod = S('<H', 0x4770)*500 + b'SceGxm\0UnityEngine\0'; c = zlib.compress(cod); h = bytearray(0x200); h[:4] = b'SCE\0'; h[0x40:0x60] = S('<QQQQ', 0x80, 0xC0, 0, 0x100); h[0x100:0x120] = S('<QQQQ', 0x200, len(c), 2, 2); return bytes(h) + c
def vita():
    w, h = 128, 64; g = lambda x, y, w, h: (x >= w//2) + 2*(y >= h//2)
    a = gxt([(0, 0x0C001000, w, h, torcida(lambda x, y: bytes(COL[g(x,y,w,h)][::-1]) + b'\xff', w, h, 4), -1)])
    p = b''.join(bytes(c) + b'\xff' for c in COL).ljust(1024, b'\0'); b = gxt([(0x60000000, 0x95000000, 64, 64, bytes(idx(64, 64)), 0)], p)
    c = gxt([(0, 0x85000000, 64, 128, torcida(lambda x, y: bc1(COL[g(x,y,16,32)]), 16, 32, 8), -1)]); d = gxt([(0, 0x81000000, 64, 64, torcida(lambda x, y: pv(COL[g(x,y,16,16)]), 16, 16, 8), -1)])
    return {'sce_sys/param.sfo': sfo({'APP_VER': '01.00', 'TITLE': 'Prueba Vita', 'TITLE_ID': 'PCSE99999'}), 'eboot.bin': vself(), 'data/argb.gxt': a, 'data/pal.gxt': b, 'data/bc.gxt': c, 'data/pvr.gxt': d, 'data/todo.psarc': psarc({'/tex/muro.dds': dds(64, 64), '/tex/t.cfg': b'a=1\n'})}
# ---- Resident Evil 4 de PS2 (datos inventados, estructura real)
def tpl2(ts):  # (w, h, formato, banderas, indices)
    c = 16; p = c + 48*len(ts); cab = b''; dat = b''
    for w, h, f, m, im in ts:
        pal = paleta(256, True) if f == 9 else b''.join(bytes(x) + b'\x80' for x in COL + [(0,0,0)]*4).ljust(0x80, b'\0'); a = p + len(dat)
        cab += S('<8HIIQIIQ', w, h, f, m, 0, 0, 0, 0, 0, 0, 0, a, a+len(im), 0); dat += im + pal
    return S('<IIII', 0x0020AF30, len(ts), 16, 0) + cab + dat
def cuatro(w, h): i = idx(w, h); return bytes(i[k] | i[k+1] << 4 for k in range(0, w*h, 2))
def bin4(tex, lado, color=None):  # cuadro vertical en una tira de 4; con color (sala) o con pesos (personaje)
    V = [(0,0,0,0),(lado,0,256,0),(0,lado,0,256),(lado,lado,256,256)]; d = b''; esc = .5
    for i, (x, y, u, v) in enumerate(V):
        c = 1 if i < 2 else 0; p = S('<3h', int(x/esc), int(-y/esc), 0)
        d += (p + S('<H', 0) + S('<2h', u, v) + S('<2H', 1, c) + S('<3h', *color[:3]) + S('<H', color[3]) if color else p + S('<H', 0) + S('<3h', 0, 0, 100) + S('<H', c) + S('<2h', u, v) + S('<2H', 1, 0))
    qw = len(d)//16; seg = (b'' if color else bytes([2]) + b'\0'*11 + bytes([0, 0, 2, 0]) + b'\0'*32) + b'\0'*12 + b'\1\0\0\0' + bytes([4]) + b'\0'*11 + S('<f', esc) + bytes([qw]) + b'\0'*15 + d
    mat = bytes([0, tex]) + b'\0'*10 + S('<I', 0x60); nodo = S('<HBB', 0, 0, 1) + b'\0'*12
    return (S('<HHIBBHI', 0x30, 1, 0x50, 0, 0, 1, 0x50) + b'\xcd'*8 + S('<I', 0x20030818)).ljust(0x50, b'\0') + mat + nodo + seg
def smd4():
    bs = [bin4(0, 100, (128,128,128,128)), bin4(1, 100, (128,128,128,128))]; ts = [tpl2([(64,64,9,2,swizzle8(bytes(i*9 for i in idx(64,64)),64,64)), (32,32,8,0,cuatro(32,32))])]
    ob = [((-120,50,0), (0,0,0), 0), ((20,50,0), (0,0,0), 1), ((50,-60,0), (0,0,math.pi/2), 0), ((0,0,0), (0,0,0), 7)]; li = b''
    for k, (p, a, b) in enumerate(ob): li += S('<12f', *p, 1, *a, 1, 1, 1, 1, 1) + bytes([b, 0, 255, 0xFF if b == 7 else 0xFE]) + b'\0'*4 + S('<I', 0) + b'\0'*4
    def tabla(v):
        c = 4*len(v)+15 & ~15; o = b''; r = b''
        for x in v: x += b'\0'*(-len(x) % 16); o += S('<I', c+len(r)); r += x
        return o.ljust(c, b'\0') + r
    B = tabla(bs); T = tabla(ts); i = 16+len(li); return S('<HHIII', 0x40, len(ob), i, i+len(B), 0) + li + B + T
def dat4(fs):
    n = len(fs); p = 16+n*8+31 & ~31; o = b''; x = b''; d = b''
    for e, b in fs: o += S('<I', p+len(d)); x += e.encode().ljust(4, b'\0'); d += b + b'\0'*(-len(b) % 32)
    return (S('<I', n) + b'\0'*12 + o + x).ljust(p, b'\0') + d
def das4(ps):
    c = 0x400; h = b''; d = b''
    for t, b in ps: h += S('<8I', t, len(b), 0, c+len(d), 0, 0, 0, 0); d += b + b'\0'*(-len(b) % 32)
    return (h + b'\xff'*32).ljust(c, b'\0') + d
def afs4(fs):
    nom = ''.join(n + '\r\n' for n in ['AFSLIST'] + list(fs)).encode() + S('<I', 0); da = [nom] + list(fs.values()); p = 2048; e = b''; d = b''
    for b in da: e += S('<II', p+len(d), len(b)); d += b + b'\0'*(-len(b) % 2048)
    return (b'AFS\0' + S('<I', len(da)) + e).ljust(2048, b'\0') + d
def re4():
    pj = dat4([('BIN', bin4(1, 50)), ('TPL', tpl2([(32,32,8,0,cuatro(32,32))]*2)), ('FCV', b'anim'*20)])
    return iso({'SYSTEM.CNF': b'BOOT2 = cdrom0:\\SLES_537.02;1\r\nVER = 1.00\r\n', 'SLES_537.02': elf(), 'BIO4DAT.AFS': afs4({'ST1\\R100.DAT': das4([(0, dat4([('SMD', smd4()), ('LIT', b'luz '*8)])), (1, b'hdhd'*8)]), 'PL\\PL00.DAS': das4([(4, das4([(0, pj)]))])})})
if __name__ == '__main__':
    D = sys.argv[1]
    def esc(r, d): r = os.path.join(D, r); os.makedirs(os.path.dirname(r), exist_ok=True); open(r, 'wb').write(d)
    esc('re4.iso', re4()); esc('ps2.iso', iso({'SYSTEM.CNF': b'BOOT2 = cdrom0:\\SLUS_999.99;1\r\nVER = 1.00\r\n', 'SLUS_999.99': elf(), 'DATA/toro.txd': txd_ps2('piel', 128, 128), 'DATA/toro.dff': dff('piel', 32), 'DATA/hud.tm2': tim2(64, 64), 'DATA/tono.vag': vag(), 'DATA/todo.pak': b'XPAK'*8 + tim2(32, 64) + b'\0'*20 + vag(20)}))
    c8, pal = ci8(64, 32); arc = yaz0(u8arc({'a_cmpr.tpl': tpl(14, 64, 64, cmpr(64, 64)), 'b_ci8.tpl': tpl(9, 64, 32, c8, pal), 'c.brres': brres('muro', 128, 64)}))
    esc('wii/DATA/sys/boot.bin', boot('RTSE01', 'Prueba Wii', True)); esc('wii/DATA/sys/main.dol', dol()); esc('wii/DATA/files/nivel.szs', arc); esc('wii/DATA/files/tono.dsp', dsp())
    esc('gc.iso', gcm({'x.tpl': tpl(14, 64, 64, cmpr(64, 64)), 'tono.dsp': dsp(), 'nivel.szs': arc})); esc('ci8.pal', pal); esc('ci8.raw', c8)
    t = {'ico.ctpk': ctpk('icono', 64, 64, 3, pica565(64, 64)), 'menu.szs': yaz0(sarc({'fondo.bclim': bclim(60, 50, pica565(64, 64))}))}; esc('n3ds.3ds', cci(t)); esc('cifrado.3ds', cci(t, True)); esc('png/x.png', png(64, 64))
    # carpeta estilo PC: IMG + DIR, IMG con indice dentro, banco SDT + RAW, tablas y cambios del usuario
    A = {'toro.dff': dff('piel'), 'toro.txd': txd_ps2('piel', 64, 64)}; di = b''; im = b''
    for n, d in A.items(): d += b'\0'*(-len(d) % 2048); di += S('<II', len(im)//2048, len(d)//2048) + n.encode().ljust(24, b'\0'); im += d
    esc('pc/models/GTA.IMG', im); esc('pc/models/gta.dir', di)
    d = tim2(64, 64); d += b'\0'*(-len(d) % 2048); esc('pc/models/v2.img', (b'VER2' + S('<I', 1) + S('<IHH', 1, len(d)//2048, 0) + b'flecha.tm2'.ljust(24, b'\0')).ljust(2048, b'\0') + d)
    pcm = b''.join(S('<h', 9000 if k//20 % 2 else -9000) for k in range(4000)); esc('pc/audio/sfx.sdt', S('<IIIII', 0, 8000, 22050, 0, 0) + S('<IIIII', 8000, 9999999, 22050, 0, 0)); esc('pc/audio/sfx.raw', pcm)
    esc('pc/data/autos.cfg', b'LANDSTAL 1700.0\n'); esc('pc/.git/x.cfg', b'no'); esc('cambios/data/AUTOS.CFG', b'LANDSTAL 900.0\n'); esc('cambios/models/v2.img/flecha.png', png(256, 256)); esc('origen.raw', bytes(i*9 for i in idx(64, 64))); esc('origen.pal', paleta(256, True))
    import zipfile
    V = vita(); [esc('vita/PCSE99999/' + r, d) for r, d in V.items()]
    with zipfile.ZipFile(f'{D}/juego.vpk', 'w', zipfile.ZIP_DEFLATED) as zz: [zz.writestr(r, d) for r, d in V.items()]
    [esc('vcif/' + r, d) for r, d in V.items()]; esc('vcif/sce_pfs/files.db', b'x')
