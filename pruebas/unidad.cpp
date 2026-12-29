#include "../pc/pc.h"
#include <cmath>
#include <cstdio>
Bytes lee(const Txt& r) { Bytes b; FILE* f = fopen(r.c_str(), "rb"); if (!f) exit(9); int c; while ((c = fgetc(f)) != EOF) b.push_back(c); fclose(f); return b; }
Txt minus(Txt s) { for (auto& c : s) if (c >= 65 && c <= 90) c += 32; return s; }
#define SI(c, t) do { if (!(c)) { printf("FALLO: %s\n", t); return 1; } printf("OK: %s\n", t); } while (0)
int main(int, char** v) {
  // 8 bits: mis tablas del GS contra la formula publica de desentrelazado
  { u32 w = 128, h = 128; Bytes s(w * h); for (size_t i = 0; i < s.size(); i++) s[i] = (i * 2654435761u) >> 13; Bytes a = desentrelazaPS2(s, w, h, 8); bool ok = true; for (u32 y = 0; y < h; y++) for (u32 x = 0; x < w; x++) { u32 bl = (y & ~15) * w + (x & ~15) * 2, sel = (((y + 2) >> 2) & 1) * 4, py = (((y & ~3) >> 1) + (y & 1)) & 7; ok &= a[y * w + x] == s[bl + py * w * 2 + ((x + sel) & 7) * 4 + ((y >> 1) & 1) + ((x >> 2) & 2)]; } SI(ok, "desentrelazado PS2 de 8 bits"); }
  { u32 w = 128, h = 128; std::vector<int> n(w * h); bool ok = true; for (int bit = 0; bit < 14; bit++) { Bytes s(w * h / 2); for (u32 i = 0; i < w * h; i++) if (i >> bit & 1) s[i / 2] |= 1 << (i & 1) * 4; Bytes a = desentrelazaPS2(s, w, h, 4); for (u32 i = 0; i < w * h; i++) n[i] |= (a[i] & 1) << bit; } std::vector<bool> q(w * h); for (int x : n) { ok &= !q[x]; q[x] = true; } SI(ok, "desentrelazado PS2 de 4 bits es una permutacion exacta"); }
  { // lugares de la tabla del extractor de TPL de JADERLINK, obtenida mirando el juego: {byte, nibble alto, x, y}
    static const int J[][4] = {{0,0,0,0},{0,1,4,2},{1,0,8,0},{1,1,12,2},{2,0,16,0},{3,1,28,2},{4,0,1,0},{4,1,5,2},{8,0,2,0},{9,1,14,2},{15,0,27,0},{15,1,31,2},{16,1,0,2},{16,0,4,0},{17,1,8,2},{17,0,12,0},{20,1,1,2},{21,0,13,0},{32,0,0,16},{64,0,0,32}}; bool ok = true; for (auto& j : J) { Bytes s(128 * 64); s[j[0]] = j[1] ? 0xF0 : 0x0F; Bytes a = desentrelazaPS2(s, 128, 128, 4); ok &= a[j[3] * 128 + j[2]] == 15; } SI(ok, "desentrelazado de 4 bits igual al observado en RE4"); }
  { u8 a[24], b[24]; for (int i = 0; i < 24; i++) a[i] = b[i] = i; b[23] ^= 1; SI(hash(a, 24) != hash(b, 24) && hash(a, 24) == hash(a, 24), "hash"); }
  { Pcm p; p.hz = 32000; p.can.resize(1); for (int i = 0; i < 5000; i++) p.can[0].push_back(12000 * sin(i * .05)); Bytes d = codificaIMA(p); double e = 0; for (int i = 0; i < 5000; i++) { static int pr, ix; const u8* q = &d[i / 1024 * BYTES_IMA]; int k = i % 1024; if (!k) { pr = (s16)(q[0] | q[1] << 8); ix = q[2]; } imaPaso(q[4 + k / 2] >> (k & 1) * 4 & 15, pr, ix); e += pow(pr - p.can[0][i], 2); } SI(sqrt(e / 5000) < 300, "audio IMA ida y vuelta"); }
  Bytes pal = lee(Txt(v[1]) + "/ci8.pal"), raw = lee(Txt(v[1]) + "/ci8.raw"); Imagen g = texGX(9, 64, 32, raw, pal, 1, 4); SI(g.origen == hash(pal.data(), pal.size(), hash(raw.data(), raw.size())), "hash de origen igual al del runtime"); return 0;
}
