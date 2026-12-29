"""Dana bytes al azar en los juegos falsos: el convertidor puede rechazarlos, pero no tronar."""
import random, subprocess, sys, os, shutil
b, d = sys.argv[1:3]; random.seed(7); malos = 0
F = ['re4.iso', 'ps2.iso', 'gc.iso', 'n3ds.3ds', 'png/x.png', 'wii/DATA/files/tono.dsp', 'juego.vpk', 'vita/PCSE99999/data/argb.gxt', 'vita/PCSE99999/data/pvr.gxt', 'vita/PCSE99999/data/pal.gxt', 'vita/PCSE99999/data/todo.psarc']
for k in range(300):
    f = F[k % len(F)]; o = bytearray(open(f'{d}/{f}', 'rb').read()); shutil.rmtree(f'{d}/m', True); os.makedirs(f'{d}/m')
    ini = 0xA800 if f == 're4.iso' else 0x8000 if f == 'ps2.iso' and k % 2 else 0
    for _ in range(random.choice([3, 30, 300])): o[random.randrange(ini, len(o))] = random.choice([0, 255, 127, random.randrange(256)])
    if k % 7 == 0: o = o[:random.randrange(len(o))]
    n = f'{d}/m/{os.path.basename(f)}'; open(n, 'wb').write(o)
    for q in ([n] if '/' not in f else [f'{d}/m']):
        for c in (['cocinar', q, '--salida', f'{d}/z.biz', '--hilos', '2'], ['analizar', q]):
            r = subprocess.run([b, *c], capture_output=True, text=True, errors='replace', timeout=120)
            if r.returncode not in (0, 1, 2) or 'ERROR: Addr' in r.stderr or 'runtime error' in r.stderr: malos += 1; print(f, k, r.returncode, [l for l in r.stderr.splitlines() if 'rror' in l or 'pc/' in l][:3])
print('corruptos: 300 archivos,', malos, 'fallos'); sys.exit(malos > 0)
