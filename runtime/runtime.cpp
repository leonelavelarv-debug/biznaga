#include "bz.h"
#include "../comun/formato.h"
#include <algorithm>
#include <atomic>
#include <cmath>
#include <condition_variable>
#include <cstdio>
#include <cstdlib>
#include <deque>
#include <mutex>
#include <string>
#include <thread>
#include <unordered_map>
#include <vector>
#include <dlfcn.h>
#include <fcntl.h>
#include <sys/mman.h>
#include <sys/stat.h>
#include <time.h>
#include <unistd.h>
using namespace biz;
// ---- SDL2 y GL se cargan en ejecucion: se compila sin sus paquetes de desarrollo y usa los del firmware.
namespace {
struct EspAudio { int hz; u16 fmt; u8 can, sil; u16 mues, rel; u32 tam; void (*cb)(void*, u8*, int); void* u; };
#define SDLF(X) X(int,Init,(u32)) X(void,Quit,(void)) X(const char*,GetError,(void)) X(void*,CreateWindow,(const char*,int,int,int,int,u32)) X(void*,GL_CreateContext,(void*)) X(int,GL_SetAttribute,(int,int)) X(int,GL_SetSwapInterval,(int)) X(void,GL_SwapWindow,(void*)) X(void*,GL_GetProcAddress,(const char*)) X(void,GL_GetDrawableSize,(void*,int*,int*)) X(int,PollEvent,(void*)) X(int,NumJoysticks,(void)) X(int,IsGameController,(int)) X(void*,GameControllerOpen,(int)) X(void,GameControllerClose,(void*)) X(int,GameControllerGetAttached,(void*)) X(u8,GameControllerGetButton,(void*,int)) X(s16,GameControllerGetAxis,(void*,int)) X(const u8*,GetKeyboardState,(int*)) X(u32,OpenAudioDevice,(const char*,int,const EspAudio*,EspAudio*,int)) X(void,PauseAudioDevice,(u32,int)) X(void,LockAudioDevice,(u32)) X(void,UnlockAudioDevice,(u32)) X(void,CloseAudioDevice,(u32)) X(int,ShowCursor,(int))
#define D(r,n,a) r (*n) a;
struct { SDLF(D) } S;
#undef D
typedef unsigned E; typedef intptr_t P;
#define GLF(X) X(void,Clear,(u32)) X(void,ClearColor,(float,float,float,float)) X(void,Enable,(E)) X(void,Disable,(E)) X(void,DepthMask,(u8)) X(void,BlendFunc,(E,E)) X(void,Viewport,(int,int,int,int)) X(void,Scissor,(int,int,int,int)) X(void,GenTextures,(int,u32*)) X(void,DeleteTextures,(int,const u32*)) X(void,BindTexture,(E,u32)) X(void,TexParameteri,(E,E,int)) X(void,TexImage2D,(E,int,int,int,int,int,E,E,const void*)) X(void,CompressedTexImage2D,(E,int,E,int,int,int,int,const void*)) X(void,PixelStorei,(E,int)) X(void,GenBuffers,(int,u32*)) X(void,BindBuffer,(E,u32)) X(void,BufferData,(E,P,const void*,E)) X(void,BufferSubData,(E,P,P,const void*)) X(void,GenVertexArrays,(int,u32*)) X(void,BindVertexArray,(u32)) X(void,EnableVertexAttribArray,(u32)) X(void,VertexAttribPointer,(u32,int,E,u8,int,const void*)) X(void,VertexAttribDivisor,(u32,u32)) X(void,DrawElementsInstanced,(E,int,E,const void*,int)) X(void,DrawArrays,(E,int,int)) X(u32,CreateShader,(E)) X(void,ShaderSource,(u32,int,const char**,const int*)) X(void,CompileShader,(u32)) X(void,GetShaderiv,(u32,E,int*)) X(void,GetShaderInfoLog,(u32,int,int*,char*)) X(u32,CreateProgram,(void)) X(void,AttachShader,(u32,u32)) X(void,LinkProgram,(u32)) X(void,GetProgramiv,(u32,E,int*)) X(void,UseProgram,(u32)) X(int,GetUniformLocation,(u32,const char*)) X(void,Uniform1i,(int,int)) X(void,Uniform1f,(int,float)) X(void,Uniform2f,(int,float,float)) X(void,Uniform3f,(int,float,float,float)) X(void,Uniform4f,(int,float,float,float,float)) X(void,UniformMatrix4fv,(int,int,u8,const float*)) X(void,GenFramebuffers,(int,u32*)) X(void,BindFramebuffer,(E,u32)) X(void,FramebufferTexture2D,(E,E,E,u32,int)) X(void,GenRenderbuffers,(int,u32*)) X(void,BindRenderbuffer,(E,u32)) X(void,RenderbufferStorage,(E,E,int,int)) X(void,FramebufferRenderbuffer,(E,E,E,u32)) X(E,CheckFramebufferStatus,(E)) X(void,InvalidateFramebuffer,(E,int,const E*)) X(void,ReadPixels,(int,int,int,int,E,E,void*)) X(const u8*,GetString,(E)) X(E,GetError,(void)) X(void,CullFace,(E)) X(void,GetIntegerv,(E,int*))
#define D(r,n,a) r (*n) a;
struct { GLF(D) } G;
#undef D
double ahora() { timespec t; clock_gettime(CLOCK_MONOTONIC, &t); return t.tv_sec + t.tv_nsec * 1e-9; }
[[noreturn]] void muere(const char* q, const char* d = "") { fprintf(stderr, "[biznaga] ERROR: %s %s\n", q, d); exit(1); }

// ---- paquete .biz mapeado
const u8* pk; size_t pkN; Cabecera cab; const Entrada* ent; const char* noms; std::unordered_map<u64, u32> porOrigen;
u32 busca(u64 h) { const Entrada* e = std::lower_bound(ent, ent + cab.n, h, [](const Entrada& a, u64 b) { return a.nombre < b; }); return e != ent + cab.n && e->nombre == h ? e - ent + 1 : 0; }
void abrePack(const char* r) {
  int f = open(r, O_RDONLY); struct stat s; if (f < 0 || fstat(f, &s)) muere("no se puede abrir", r); pkN = s.st_size; if (pkN < sizeof cab) muere("paquete danado:", r); pk = (const u8*)mmap(nullptr, pkN, PROT_READ, MAP_SHARED, f, 0); close(f); if (pk == MAP_FAILED) muere("mmap fallo"); memcpy(&cab, pk, sizeof cab);
  if (cab.magia != MAGIA || cab.version != VERSION) muere("datos.biz es de otra version, conviertelo de nuevo"); if (cab.tamTotal != pkN || cab.offIndice > pkN || cab.n > (pkN - cab.offIndice) / sizeof(Entrada) || cab.offNombres > pkN || cab.tamNombres > pkN - cab.offNombres || !cab.tamNombres || pk[cab.offNombres + cab.tamNombres - 1]) muere("datos.biz incompleto (¿se corto la copia?)");
  ent = (const Entrada*)(pk + cab.offIndice); noms = (const char*)pk + cab.offNombres; for (u32 i = 0; i < cab.n; i++) { const Entrada& e = ent[i]; if (e.off > pkN || e.tam > pkN - e.off || e.offNombre >= cab.tamNombres) muere("datos.biz danado"); if (e.origen && e.tipo == T_TEXTURA) porOrigen.insert({e.origen, i + 1}); }
}

// ---- carga en segundo plano: un hilo trae las paginas de la microSD; el principal solo sube a la GPU con presupuesto
struct Rec { std::atomic<u8> est{0}; u32 gl = 0, vao = 0; u32 uso = 0, bytes = 0; const CabMalla* m = nullptr; std::vector<u32> tex; };
std::vector<Rec> rec; std::mutex cm; std::condition_variable cv; std::deque<u32> pedidos; std::deque<u32> listos; std::atomic<bool> fin{false}; std::thread hCarga, hVigia; u32 cuadroN = 1; size_t texBytes; double presup = .003;
void trae(const u8* p, size_t n) { const size_t pg = 4096; uintptr_t a = (uintptr_t)p & ~(pg - 1); madvise((void*)a, n + ((uintptr_t)p - a), MADV_WILLNEED); volatile u8 x = 0; for (size_t i = 0; i < n; i += pg) x = x + p[i]; if (n) x = x + p[n - 1]; }
void cargador() { for (;;) { u32 i; { std::unique_lock<std::mutex> l(cm); cv.wait(l, [] { return fin || !pedidos.empty(); }); if (fin) return; i = pedidos.front(); pedidos.pop_front(); } trae(pk + ent[i].off, ent[i].tam); rec[i].est = 2; std::lock_guard<std::mutex> l(cm); listos.push_back(i); } }
bool pide(u32 id) { if (!id || id > cab.n) return false; Rec& r = rec[id - 1]; r.uso = cuadroN; if (r.est == 3) return true; if (r.est == 0) { r.est = 1; { std::lock_guard<std::mutex> l(cm); pedidos.push_back(id - 1); } cv.notify_one(); } return false; }
u32 instVBO; const int NATR = 4;
bool subeTex(u32 i) {
  const Entrada& e = ent[i]; Rec& r = rec[i]; u32 w = e.a & 65535, h = e.a >> 16, f = e.b & 255, mi = e.b >> 8; if (!w || !h || w > 4096 || h > 4096 || !mi || mi > 13 || f > 2) return false; size_t o = 0; const u8* d = pk + e.off;
  G.GenTextures(1, &r.gl); G.BindTexture(0x0DE1, r.gl); for (u32 m = 0; m < mi; m++) { size_t t = f == F_RGBA8 ? (size_t)w * h * 4 : (size_t)((w + 3) / 4) * ((h + 3) / 4) * (f == F_ETC2_RGBA ? 16 : 8); if (o + t > e.tam) { G.DeleteTextures(1, &r.gl); r.gl = 0; return false; } if (f == F_RGBA8) G.TexImage2D(0x0DE1, m, 0x8058, w, h, 0, 0x1908, 0x1401, d + o); else G.CompressedTexImage2D(0x0DE1, m, f == F_ETC2_RGBA ? 0x9278 : 0x9274, w, h, 0, t, d + o); o += t; w = std::max(1u, w / 2); h = std::max(1u, h / 2); }
  G.TexParameteri(0x0DE1, 0x813D, mi - 1); G.TexParameteri(0x0DE1, 0x2801, mi > 1 ? 0x2701 : 0x2601); G.TexParameteri(0x0DE1, 0x2800, 0x2601); r.bytes = o; texBytes += o; return true;
}
bool subeMalla(u32 i) {
  const Entrada& e = ent[i]; Rec& r = rec[i]; const CabMalla* c = (const CabMalla*)(pk + e.off); if (e.tam < sizeof *c || c->offSub + (u64)c->nSub * sizeof(SubMalla) > e.tam || c->offVert + (u64)c->nVert * sizeof(Vertice) > e.tam || c->offIdx + (u64)c->nIdx * 2 > e.tam || !c->nVert || !c->nIdx) return false;
  const SubMalla* s = (const SubMalla*)((const u8*)c + c->offSub); for (u32 k = 0; k < c->nSub; k++) if ((u64)s[k].ini + s[k].n > c->nIdx || (u64)s[k].iniLod + s[k].nLod > c->nIdx) return false; const u16* ix = (const u16*)((const u8*)c + c->offIdx); for (u32 k = 0; k < c->nIdx; k++) if (ix[k] >= c->nVert) return false;
  u32 b[2]; G.GenVertexArrays(1, &r.vao); G.BindVertexArray(r.vao); G.GenBuffers(2, b); G.BindBuffer(0x8892, b[0]); G.BufferData(0x8892, (P)c->nVert * sizeof(Vertice), (const u8*)c + c->offVert, 0x88E4); G.BindBuffer(0x8893, b[1]); G.BufferData(0x8893, (P)c->nIdx * 2, ix, 0x88E4);
  G.VertexAttribPointer(0, 3, 0x1402, 1, 20, (void*)0); G.VertexAttribPointer(1, 3, 0x1400, 1, 20, (void*)8); G.VertexAttribPointer(2, 2, 0x1402, 1, 20, (void*)12); G.VertexAttribPointer(3, 4, 0x1401, 1, 20, (void*)16); for (int k = 0; k < NATR + 4; k++) G.EnableVertexAttribArray(k); for (int k = 4; k < 8; k++) G.VertexAttribDivisor(k, 1); G.BindVertexArray(0); r.m = c; r.tex.resize(c->nSub); for (u32 k = 0; k < c->nSub; k++) r.tex[k] = s[k].textura ? busca(s[k].textura) : 0; return true;
}
size_t topeTex = 160u << 20;
void subidas() { double t = ahora(); for (;;) { u32 i; { std::lock_guard<std::mutex> l(cm); if (listos.empty()) break; i = listos.front(); listos.pop_front(); } bool ok = ent[i].tipo == T_TEXTURA ? subeTex(i) : ent[i].tipo == T_MALLA ? subeMalla(i) : true; if (!ok) fprintf(stderr, "[biznaga] recurso danado: %s\n", noms + ent[i].offNombre); rec[i].est = ok ? 3 : 4; if (ahora() - t > presup) break; }
  if (texBytes > topeTex) { std::vector<u32> v; for (u32 i = 0; i < cab.n; i++) if (rec[i].est == 3 && rec[i].gl && rec[i].uso + 60 < cuadroN) v.push_back(i); std::sort(v.begin(), v.end(), [](u32 a, u32 b) { return rec[a].uso < rec[b].uso; }); for (u32 i : v) { if (texBytes <= topeTex * 9 / 10) break; G.DeleteTextures(1, &rec[i].gl); texBytes -= rec[i].bytes; rec[i].gl = 0; rec[i].est = 0; } } }

// ---- renderizador
struct Prog { u32 p; int vp, luz, nieb, colNieb, ojo; }; Prog pr[2]; u32 p2d, vao2d, vbo2d, gris, fuente, fbo, fboTex, fboZ, pfin, vaoVacio; int uEsc; void* ven; int VW, VH, objFps = 30; float escMin = .6f, distLod = 6; bool verFps = false; bz::Medidas med, ult; bz::Mando man; void* gc;
struct Inst { float m[12]; float col[4]; }; struct Orden { u64 clave; u32 malla, sub, tex, inst; bool lod; }; std::vector<Inst> inst; std::vector<Orden> cola; struct V2 { float x, y, u, v; u32 c; }; std::vector<V2> v2; struct Lote { u32 tex, ini, n; }; std::vector<Lote> lotes; bz::Mat VP; float planos[6][4], ojo[3], rect[4] = {0,0,1,1}, dl[4] = {0,.8f,.6f,.6f}, amb = .4f, nie[2] = {0,0}, colN[3], cf[3];
u32 hazProg(const char* v, const char* f, const char* def = "") {
  u32 p = G.CreateProgram(); for (int i = 0; i < 2; i++) { u32 s = G.CreateShader(i ? 0x8B30 : 0x8B31); const char* t[4] = {"#version 300 es\n", def, i ? "precision mediump float;\n" : "precision highp float;\n", i ? f : v}; G.ShaderSource(s, 4, t, nullptr); G.CompileShader(s); int ok; G.GetShaderiv(s, 0x8B81, &ok); if (!ok) { char l[1024] = ""; G.GetShaderInfoLog(s, 1024, nullptr, l); muere("shader:", l); } G.AttachShader(p, s); } G.LinkProgram(p); int ok; G.GetProgramiv(p, 0x8B82, &ok); if (!ok) muere("no enlaza un shader"); return p;
}
const char* VS3 = R"(layout(location=0) in vec3 aP; layout(location=1) in vec3 aN; layout(location=2) in vec2 aT; layout(location=3) in vec4 aC;
layout(location=4) in vec4 m0; layout(location=5) in vec4 m1; layout(location=6) in vec4 m2; layout(location=7) in vec4 iC;
uniform mat4 VP; uniform vec4 luz; uniform vec4 nieb; uniform vec3 ojo; uniform highp float escUV; out vec2 t; out mediump vec4 c; out mediump float n;
void main(){ vec4 p=vec4(aP,1.0); vec3 w=vec3(dot(m0,p),dot(m1,p),dot(m2,p)); gl_Position=VP*vec4(w,1.0);
 vec3 N=normalize(vec3(dot(m0.xyz,aN),dot(m1.xyz,aN),dot(m2.xyz,aN))+vec3(1e-6)); float l=nieb.z+luz.w*max(dot(N,luz.xyz),0.0);
 c=vec4(aC.rgb*iC.rgb*min(l,1.5),aC.a*iC.a); t=aT*escUV; n=nieb.y>0.0?clamp((distance(w,ojo)-nieb.x)*nieb.y,0.0,1.0):0.0; })";
const char* FS3 = R"(uniform sampler2D s; uniform vec3 colN; in highp vec2 t; in vec4 c; in float n; out vec4 o;
void main(){ vec4 k=texture(s,t)*c;
#ifdef RECORTE
 if(k.a<0.5) discard; k.a=1.0;
#endif
 o=vec4(mix(k.rgb,colN,n),k.a); })";
int uUV[2];
struct TexImpl { u32 gl; u32 b; }; TexImpl texDe(u32 id) { if (!id || id > cab.n || ent[id - 1].tipo != T_TEXTURA) return {0, 0}; return pide(id) ? TexImpl{rec[id - 1].gl, ent[id - 1].c} : TexImpl{gris, 0}; }
u32 blanco;
void vacia() { // ordena y dibuja lo pendiente de esta camara
  if (cola.empty()) { inst.clear(); return; } std::sort(cola.begin(), cola.end(), [](const Orden& a, const Orden& b) { return a.clave < b.clave; }); static std::vector<Inst> io; io.resize(cola.size()); for (size_t i = 0; i < cola.size(); i++) io[i] = inst[cola[i].inst]; G.BindBuffer(0x8892, instVBO); G.BufferData(0x8892, io.size() * sizeof(Inst), io.data(), 0x88E0);
  int w = std::max(1, (int)(VW * med.escala)), h = std::max(1, (int)(VH * med.escala)); G.Viewport(rect[0] * w, (1 - rect[1] - rect[3]) * h, rect[2] * w, rect[3] * h); int pa = -1, fa = -1; u32 ta = ~0u, ma = ~0u; float uva = -1;
  for (size_t i = 0; i < cola.size();) { const Orden& o = cola[i]; size_t j = i + 1; while (j < cola.size() && cola[j].malla == o.malla && cola[j].sub == o.sub && cola[j].tex == o.tex && cola[j].lod == o.lod && cola[j].clave >> 60 == o.clave >> 60) j++; int fase = o.clave >> 60, q = fase == 1; const Rec& r = rec[o.malla]; const SubMalla& s = ((const SubMalla*)((const u8*)r.m + r.m->offSub))[o.sub];
    if (q != pa) { G.UseProgram(pr[q].p); G.UniformMatrix4fv(pr[q].vp, 1, 0, VP.m); G.Uniform4f(pr[q].luz, dl[0], dl[1], dl[2], dl[3]); G.Uniform4f(pr[q].nieb, nie[0], nie[1] > nie[0] ? 1 / (nie[1] - nie[0]) : 0, amb, 0); G.Uniform3f(pr[q].colNieb, colN[0], colN[1], colN[2]); G.Uniform3f(pr[q].ojo, ojo[0], ojo[1], ojo[2]); pa = q; uva = -1; }
    if (fase != fa) { if (fase == 2) { G.Enable(0x0BE2); G.DepthMask(0); } else if (fa == -1) { G.Disable(0x0BE2); G.DepthMask(1); } fa = fase; } if (o.tex != ta) { G.BindTexture(0x0DE1, o.tex); ta = o.tex; } if (o.malla != ma) { G.BindVertexArray(r.vao); ma = o.malla; } if (r.m->escUV != uva) { G.Uniform1f(uUV[q], uva = r.m->escUV); }
    for (int k = 0; k < 4; k++) G.VertexAttribPointer(4 + k, 4, 0x1406, 0, sizeof(Inst), (void*)(i * sizeof(Inst) + k * 16)); u32 ini = o.lod ? s.iniLod : s.ini, n = o.lod ? s.nLod : s.n; G.DrawElementsInstanced(4, n, 0x1403, (void*)(uintptr_t)(ini * 2), j - i); med.llamadas++; med.triangulos += n / 3 * (j - i); i = j; }
  G.Disable(0x0BE2); G.DepthMask(1); G.BindVertexArray(0); cola.clear(); inst.clear();
}

// ---- audio
struct Voz { const u8* d = nullptr; u32 nm = 0, nc = 0; double pos = 0, paso = 0; float vi = 0, vd = 0; bool rep = false; s16 buf[2][BLOQUE_IMA]; long bl = -1; u32 gen = 0; }; Voz voz[24]; u32 dev; int hzSal = 32000;
void mezcla(void*, u8* o, int n) {
  static std::vector<float> m; int f = n / 4; m.assign(f * 2, 0); for (Voz& v : voz) { if (!v.d) continue; for (int i = 0; i < f; i++) { u32 p = v.pos; if (p >= v.nm) { if (!v.rep) { v.d = nullptr; break; } v.pos = fmod(v.pos, v.nm); p = v.pos; } long b = p / BLOQUE_IMA; if (b != v.bl) { for (u32 c = 0; c < v.nc; c++) { const u8* q = v.d + (b * v.nc + c) * BYTES_IMA; int pr = (s16)(q[0] | q[1] << 8), ix = std::min<int>(q[2], 88); for (u32 k = 0; k < BLOQUE_IMA; k++) { imaPaso(q[4 + k / 2] >> (k & 1) * 4 & 15, pr, ix); v.buf[c][k] = pr; } } v.bl = b; }
      u32 k = p % BLOQUE_IMA, k1 = std::min(k + 1, BLOQUE_IMA - 1); float t = v.pos - p, a = v.buf[0][k] + (v.buf[0][k1] - v.buf[0][k]) * t, d = v.nc > 1 ? v.buf[1][k] + (v.buf[1][k1] - v.buf[1][k]) * t : a; m[i * 2] += a * v.vi; m[i * 2 + 1] += d * v.vd; v.pos += v.paso; } }
  s16* s = (s16*)o; for (int i = 0; i < f * 2; i++) s[i] = std::clamp(m[i], -32768.f, 32767.f);
}
// ---- nucleos auxiliares
std::vector<std::thread> obr; std::mutex om; std::condition_variable ocv, ofin; void (*oF)(int, void*); void* oU; int oN; std::atomic<int> oI{0}; int oAct = 0; u64 oGen = 0;
void obrero() { u64 g = 0; for (;;) { { std::unique_lock<std::mutex> l(om); ocv.wait(l, [&] { return fin || oGen != g; }); if (fin) return; g = oGen; } for (int i; (i = oI++) < oN;) oF(i, oU); std::lock_guard<std::mutex> l(om); if (--oAct == 0) ofin.notify_one(); } }
// ---- vigia: si un cuadro tarda mas de 5 s deja constancia de donde iba
std::atomic<const char*> et{"arranque"}; std::atomic<u32> lat{0};
void vigia() { u32 a = 0; int q = 0; bool ya = false; while (!fin) { usleep(250000); u32 l = lat; if (l != a) { a = l; q = 0; ya = false; } else if (++q == 20 && !ya) { ya = true; if (FILE* f = fopen("hang.txt", "w")) { fprintf(f, "Congelado mas de 5 s\ncuadro %u\netapa: %s\nllamadas %u, texturas %u MB\n", l, et.load(), med.llamadas, med.texMB); fclose(f); } } } }
bool sal = false; float lz[4] = {0, 0, 1, 1}; // origen (px de 640x480) y escala del lienzo; tamano 3D relativo
void leeMando() {
  alignas(8) u8 ev[128]; while (S.PollEvent(ev)) { u32 t; memcpy(&t, ev, 4); if (t == 0x100) sal = true; } if (gc && !S.GameControllerGetAttached(gc)) { S.GameControllerClose(gc); gc = nullptr; } if (!gc && cuadroN % 60 == 1) for (int i = 0; i < S.NumJoysticks(); i++) if (S.IsGameController(i) && (gc = S.GameControllerOpen(i))) break;
  u32 b = 0; auto ej = [&](int a) { float v = gc ? S.GameControllerGetAxis(gc, a) / 32767.f : 0, z = .15f; return fabsf(v) < z ? 0 : (v - copysignf(z, v)) / (1 - z); }; if (gc) { static const u32 M[15] = {bz::A, bz::B, bz::X, bz::Y, bz::SELECT, 0, bz::START, bz::L3, bz::R3, bz::L1, bz::R1, bz::ARRIBA, bz::ABAJO, bz::IZQ, bz::DER}; for (int i = 0; i < 15; i++) if (S.GameControllerGetButton(gc, i)) b |= M[i]; if (S.GameControllerGetAxis(gc, 4) > 12000) b |= bz::L2; if (S.GameControllerGetAxis(gc, 5) > 12000) b |= bz::R2; }
  int n; const u8* k = S.GetKeyboardState(&n); static const struct { int s; u32 b; } K[] = {{27,bz::A},{29,bz::B},{22,bz::X},{4,bz::Y},{20,bz::L1},{26,bz::R1},{40,bz::START},{42,bz::SELECT},{82,bz::ARRIBA},{81,bz::ABAJO},{80,bz::IZQ},{79,bz::DER}}; for (auto& q : K) if (k[q.s]) b |= q.b; if (k[41]) sal = true;
  man.nuevo = b & ~man.ahora; man.ahora = b; man.lx = ej(0); man.ly = ej(1); man.rx = ej(2); man.ry = ej(3); if ((b & (bz::SELECT | bz::START)) == (bz::SELECT | bz::START)) sal = true; if ((b & (bz::L1 | bz::R1)) == (bz::L1 | bz::R1) && man.nuevo & bz::SELECT) verFps = !verFps;
}
const char* GLI[] = {"0:75557","1:26227","2:71747","3:71717","4:55711","5:74717","6:74757","7:71111","8:75757","9:75717","A:25755","B:65656","C:34443","D:65556","E:74647","F:74644","G:34553","H:55755","I:72227","J:11152","K:55655","L:44447","M:57755","N:65555","O:25552","P:65644","Q:25563","R:65655","S:34216","T:72222","U:55557","V:55552","W:55775","X:55255","Y:55222","Z:71247",".:00002","::02020","-:00700","/:11244","%:51245","+:02720","_:00007"};
u32 texChica(const u32* p, int w, int h, int fil) { u32 t; G.GenTextures(1, &t); G.BindTexture(0x0DE1, t); G.TexImage2D(0x0DE1, 0, 0x8058, w, h, 0, 0x1908, 0x1401, p); G.TexParameteri(0x0DE1, 0x2801, fil); G.TexParameteri(0x0DE1, 0x2800, fil); G.TexParameteri(0x0DE1, 0x2802, fil == 0x2600 ? 0x812F : 0x2901); G.TexParameteri(0x0DE1, 0x2803, fil == 0x2600 ? 0x812F : 0x2901); return t; }
void iniciaVideo(bool ventana) {
  void* h = dlopen("libSDL2-2.0.so.0", RTLD_NOW | RTLD_GLOBAL); if (!h) muere("falta SDL2:", dlerror());
#define D(r,n,a) if (!(S.n = (r(*)a)dlsym(h, "SDL_" #n))) muere("SDL2 sin funcion", #n);
  SDLF(D)
#undef D
  if (S.Init(0x20 | 0x2000)) muere("SDL:", S.GetError()); static const int at[][2] = {{21,4},{17,3},{18,0},{0,8},{1,8},{2,8},{3,0},{6,0},{5,1}}; for (auto& a : at) S.GL_SetAttribute(a[0], a[1]);
  ven = S.CreateWindow("Biznaga", 0x2FFF0000, 0x2FFF0000, 640, 480, 2 | (ventana ? 0 : 0x1001)); if (!ven || !S.GL_CreateContext(ven)) muere("no hay OpenGL ES 3:", S.GetError()); S.ShowCursor(0); S.GL_SetSwapInterval(1);
#define D(r,n,a) if (!(G.n = (r(*)a)S.GL_GetProcAddress("gl" #n))) muere("GL sin funcion", #n);
  GLF(D)
#undef D
  S.GL_GetDrawableSize(ven, &VW, &VH); printf("[biznaga] %s | %s | %dx%d\n", G.GetString(0x1F01), G.GetString(0x1F02), VW, VH);
  for (int i = 0; i < 2; i++) { Prog& p = pr[i]; p.p = hazProg(VS3, FS3, i ? "#define RECORTE\n" : ""); p.vp = G.GetUniformLocation(p.p, "VP"); p.luz = G.GetUniformLocation(p.p, "luz"); p.nieb = G.GetUniformLocation(p.p, "nieb"); p.colNieb = G.GetUniformLocation(p.p, "colN"); p.ojo = G.GetUniformLocation(p.p, "ojo"); uUV[i] = G.GetUniformLocation(p.p, "escUV"); }
  p2d = hazProg("layout(location=0) in vec4 a; layout(location=1) in vec4 b; out vec2 t; out mediump vec4 c; void main(){ gl_Position=vec4(a.x/320.0-1.0,1.0-a.y/240.0,0,1); t=a.zw; c=b; }", "uniform sampler2D s; in highp vec2 t; in vec4 c; out vec4 o; void main(){ o=texture(s,t)*c; }");
  pfin = hazProg("uniform vec2 e; out vec2 t; void main(){ vec2 p=vec2(gl_VertexID==1?3.0:-1.0,gl_VertexID==2?3.0:-1.0); gl_Position=vec4(p,0,1); t=(p*0.5+0.5)*e; }", "uniform sampler2D s; in highp vec2 t; out vec4 o; void main(){ o=vec4(texture(s,t).rgb,1); }"); uEsc = G.GetUniformLocation(pfin, "e");
  G.GenVertexArrays(1, &vaoVacio); G.GenBuffers(1, &instVBO); G.GenVertexArrays(1, &vao2d); G.BindVertexArray(vao2d); G.GenBuffers(1, &vbo2d); G.BindBuffer(0x8892, vbo2d); G.VertexAttribPointer(0, 4, 0x1406, 0, 20, (void*)0); G.VertexAttribPointer(1, 4, 0x1401, 1, 20, (void*)16); G.EnableVertexAttribArray(0); G.EnableVertexAttribArray(1); G.BindVertexArray(0);
  G.PixelStorei(0x0CF5, 1); u32 g = 0xFF808080, w = 0xFFFFFFFF; gris = texChica(&g, 1, 1, 0x2601); blanco = texChica(&w, 1, 1, 0x2601); static u32 at2[256 * 8]; for (auto* q : GLI) if (q[1] == ':') for (int y = 0; y < 5; y++) for (int x = 0; x < 3; x++) if ((q[2 + y] - '0') >> (2 - x) & 1) at2[y * 256 + (q[0] - 32) * 4 + x] = 0xFFFFFFFF; fuente = texChica(at2, 256, 8, 0x2600);
  G.GenTextures(1, &fboTex); G.BindTexture(0x0DE1, fboTex); G.TexImage2D(0x0DE1, 0, 0x8051, VW, VH, 0, 0x1907, 0x1401, nullptr); G.TexParameteri(0x0DE1, 0x2801, 0x2601); G.TexParameteri(0x0DE1, 0x2800, 0x2601); G.TexParameteri(0x0DE1, 0x2802, 0x812F); G.TexParameteri(0x0DE1, 0x2803, 0x812F); G.GenRenderbuffers(1, &fboZ); G.BindRenderbuffer(0x8D41, fboZ); G.RenderbufferStorage(0x8D41, 0x81A6, VW, VH); G.GenFramebuffers(1, &fbo); G.BindFramebuffer(0x8D40, fbo); G.FramebufferTexture2D(0x8D40, 0x8CE0, 0x0DE1, fboTex, 0); G.FramebufferRenderbuffer(0x8D40, 0x8D00, 0x8D41, fboZ); if (G.CheckFramebufferStatus(0x8D40) != 0x8CD5) muere("framebuffer incompleto"); G.BlendFunc(0x0302, 0x0303);
  S.Init(0x10); EspAudio q{}, r{}; q.hz = 32000; q.fmt = 0x8010; q.can = 2; q.mues = 1024; q.cb = mezcla; dev = S.OpenAudioDevice(nullptr, 0, &q, &r, 0); if (dev) { hzSal = r.hz; S.PauseAudioDevice(dev, 0); } else fprintf(stderr, "[biznaga] sin audio: %s\n", S.GetError());
}
void leeIni() { FILE* f = fopen("biznaga.ini", "r"); if (!f) return; char l[128]; while (fgets(l, sizeof l, f)) { char k[32]; float v; if (sscanf(l, " %31[a-z_] = %f", k, &v) != 2) continue; std::string s = k; if (s == "fps") objFps = std::clamp((int)v, 0, 60); else if (s == "escala_min") escMin = std::clamp(v, .4f, 1.f); else if (s == "texturas_mb") topeTex = (size_t)std::clamp(v, 16.f, 400.f) << 20; else if (s == "distancia_lod") distLod = std::max(v, 0.f); else if (s == "mostrar_fps") verFps = v != 0; } fclose(f); }
void captura(const char* r) { std::vector<u8> p(VW * VH * 4); G.ReadPixels(0, 0, VW, VH, 0x1908, 0x1401, p.data()); if (FILE* f = fopen(r, "wb")) { fprintf(f, "P6 %d %d 255\n", VW, VH); for (int y = VH - 1; y >= 0; y--) for (int x = 0; x < VW; x++) fwrite(&p[(y * VW + x) * 4], 1, 3, f); fclose(f); } }
}
namespace bz {
Mat identidad() { return {{1,0,0,0,0,1,0,0,0,0,1,0,0,0,0,1}}; }
Mat por(const Mat& a, const Mat& b) { Mat r; for (int c = 0; c < 4; c++) for (int f = 0; f < 4; f++) r.m[c * 4 + f] = a.m[f] * b.m[c * 4] + a.m[4 + f] * b.m[c * 4 + 1] + a.m[8 + f] * b.m[c * 4 + 2] + a.m[12 + f] * b.m[c * 4 + 3]; return r; }
Mat traslada(float x, float y, float z) { Mat r = identidad(); r.m[12] = x; r.m[13] = y; r.m[14] = z; return r; }
Mat giraY(float a) { Mat r = identidad(); r.m[0] = r.m[10] = cosf(a); r.m[8] = sinf(a); r.m[2] = -sinf(a); return r; } Mat escala(float s) { Mat r = identidad(); r.m[0] = r.m[5] = r.m[10] = s; return r; }
Mat perspectiva(float fv, float as, float n, float f) { float t = 1 / tanf(fv / 2); return {{t / as,0,0,0,0,t,0,0,0,0,(f + n) / (n - f),-1,0,0,2 * f * n / (n - f),0}}; }
Mat mira(const float o[3], const float a[3], const float u[3]) { float f[3], s[3], v[3], l = 0; for (int i = 0; i < 3; i++) { f[i] = a[i] - o[i]; l += f[i] * f[i]; } l = sqrtf(l); for (float& x : f) x /= l; for (int i = 0; i < 3; i++) s[i] = f[(i + 1) % 3] * u[(i + 2) % 3] - f[(i + 2) % 3] * u[(i + 1) % 3]; l = sqrtf(s[0] * s[0] + s[1] * s[1] + s[2] * s[2]); for (float& x : s) x /= l; for (int i = 0; i < 3; i++) v[i] = s[(i + 1) % 3] * f[(i + 2) % 3] - s[(i + 2) % 3] * f[(i + 1) % 3]; Mat r = identidad(); for (int i = 0; i < 3; i++) { r.m[i * 4] = s[i]; r.m[i * 4 + 1] = v[i]; r.m[i * 4 + 2] = -f[i]; r.m[12] -= s[i] * o[i]; r.m[13] -= v[i] * o[i]; r.m[14] += f[i] * o[i]; } return r; }
const Mando& mando() { return man; } uint32_t recurso(const char* n) { return busca(hashNombre(n)); } uint32_t cuantos() { return cab.n; } uint32_t tipo(uint32_t i) { return i && i <= cab.n ? ent[i - 1].tipo : 0; } const char* nombre(uint32_t i) { return i && i <= cab.n ? noms + ent[i - 1].offNombre : ""; } void precarga(uint32_t i) { pide(i); } const void* datos(uint32_t i, size_t& n) { n = 0; if (tipo(i) != T_CRUDO) return nullptr; n = ent[i - 1].tam; return pk + ent[i - 1].off; } bool lista(uint32_t i) { return pide(i); } int medidas(uint32_t t, int& w, int& h) { if (tipo(t) != T_TEXTURA) return 0; w = ent[t - 1].a & 65535; h = ent[t - 1].a >> 16; return 1; }
struct CO { size_t n; const void* p; size_t np; u32 id; }; static std::unordered_map<const void*, CO> co;
uint32_t texturaOriginal(const void* d, size_t n, const void* p, size_t np) { auto i = co.find(d); if (i != co.end() && i->second.n == n && i->second.p == p && i->second.np == np) return i->second.id; u64 h = hash(d, n); if (p) h = hash(p, np, h); auto r = porOrigen.find(h); u32 id = r == porOrigen.end() ? 0 : r->second; co[d] = {n, p, np, id}; return id; }
void olvida(const void* d, size_t n) { auto a = (uintptr_t)d, z = a + n; for (auto i = co.begin(); i != co.end();) { auto b = (uintptr_t)i->first, p = (uintptr_t)i->second.p; bool c = (b < z && b + i->second.n > a) || (p && p < z && p + i->second.np > a); i = c ? co.erase(i) : std::next(i); } }
void camara(const Mat& P, const Mat& V, float x, float y, float w, float h) {
  vacia(); VP = por(P, V); float aw = 1 - lz[0] / 320, ah = 1 - lz[1] / 240; rect[0] = lz[0] / 640 + x * aw; rect[1] = lz[1] / 480 + y * ah; rect[2] = w * aw; rect[3] = h * ah; for (int i = 0; i < 3; i++) ojo[i] = -(V.m[i * 4] * V.m[12] + V.m[i * 4 + 1] * V.m[13] + V.m[i * 4 + 2] * V.m[14]); for (int i = 0; i < 6; i++) { float s = i & 1 ? -1 : 1, l = 0; for (int k = 0; k < 4; k++) planos[i][k] = VP.m[k * 4 + 3] + s * VP.m[k * 4 + i / 2]; for (int k = 0; k < 3; k++) l += planos[i][k] * planos[i][k]; l = sqrtf(l); if (l > 0) for (float& q : planos[i]) q /= l; }
}
void luz(float x, float y, float z, float a, float d) { float l = sqrtf(x * x + y * y + z * z); if (l > 0) { dl[0] = x / l; dl[1] = y / l; dl[2] = z / l; } amb = a; dl[3] = d; } void niebla(float i, float f, float r, float g, float b) { nie[0] = i; nie[1] = f; colN[0] = r; colN[1] = g; colN[2] = b; } void fondo(float r, float g, float b) { cf[0] = r; cf[1] = g; cf[2] = b; }
void dibuja(uint32_t id, const Mat& M, uint32_t col, uint32_t tx) {
  if (tipo(id) != T_MALLA || !pide(id)) return; const Rec& r = rec[id - 1]; const CabMalla& c = *r.m; const float* m = M.m; float p[3], e = 0; for (int i = 0; i < 3; i++) { p[i] = m[i] * c.centro[0] + m[4 + i] * c.centro[1] + m[8 + i] * c.centro[2] + m[12 + i]; e = std::max(e, m[i * 4] * m[i * 4] + m[i * 4 + 1] * m[i * 4 + 1] + m[i * 4 + 2] * m[i * 4 + 2]); } float rad = c.radio * sqrtf(e); for (auto& q : planos) if (q[0] * p[0] + q[1] * p[1] + q[2] * p[2] + q[3] < -rad) return;
  float d = sqrtf((p[0] - ojo[0]) * (p[0] - ojo[0]) + (p[1] - ojo[1]) * (p[1] - ojo[1]) + (p[2] - ojo[2]) * (p[2] - ojo[2])); bool lej = distLod > 0 && d > rad * distLod; const SubMalla* s = (const SubMalla*)((const u8*)&c + c.offSub); float dn = std::clamp(d / 100000.f, 0.f, 1.f);
  for (u32 k = 0; k < c.nSub; k++) { TexImpl t = texDe(tx ? tx : r.tex[k]); u32 g = t.gl ? t.gl : blanco; float al = (col >> 24) / 255.f * s[k].color[3] / 255.f; int fase = al < .999f || (t.b & TX_MEZCLA) || (s[k].banderas & TX_MEZCLA) ? 2 : t.b & TX_RECORTE ? 1 : 0; Inst n; for (int f = 0; f < 3; f++) { for (int j = 0; j < 3; j++) n.m[f * 4 + j] = m[j * 4 + f] * c.escala; n.m[f * 4 + 3] = p[f]; } for (int i = 0; i < 3; i++) n.col[i] = (col >> i * 8 & 255) / 255.f * s[k].color[i] / 255.f; n.col[3] = al; bool lo = lej && s[k].nLod;
    u64 cl = (u64)fase << 60; if (fase == 2) cl |= (u64)((1 - dn) * 0xFFFFFFFu) << 32 | (id & 0xFFFFFF) << 8 | (k & 255); else cl |= (u64)(g & 0xFFFFF) << 40 | (u64)(id & 0xFFFFFF) << 16 | (k & 0x7FFF) << 1 | lo; cola.push_back({cl, id - 1, k, g, (u32)inst.size(), lo}); inst.push_back(n); }
}
static const CabEscena* esc(uint32_t id) { if (tipo(id) != T_ESCENA) return nullptr; const Entrada& e = ent[id - 1]; const CabEscena* c = (const CabEscena*)(pk + e.off); return e.tam >= sizeof *c && sizeof *c + (u64)c->n * sizeof(Objeto) <= e.tam ? c : nullptr; }
bool limites(uint32_t id, float c[3], float& r) { if (tipo(id) == T_MALLA && ent[id - 1].tam >= sizeof(CabMalla)) { CabMalla m; memcpy(&m, pk + ent[id - 1].off, sizeof m); memcpy(c, m.centro, 12); r = m.radio; return true; } const CabEscena* e = esc(id); if (!e) return false; memcpy(c, e->centro, 12); r = e->radio; return true; }
void dibujaEscena(uint32_t id) { const CabEscena* e = esc(id); if (!e) return; const Objeto* o = (const Objeto*)(e + 1); for (u32 i = 0; i < e->n; i++) { Mat m = identidad(); for (int f = 0; f < 3; f++) for (int c = 0; c < 4; c++) m.m[c * 4 + f] = o[i].m[f * 4 + c]; dibuja(busca(o[i].malla), m); } }
static void lote(u32 t) { if (lotes.empty() || lotes.back().tex != t) lotes.push_back({t, (u32)v2.size(), 0}); }
static void q2(u32 t, float x, float y, float w, float h, float a, float b, float c, float d, u32 col) { x = lz[0] + x * lz[2]; y = lz[1] + y * lz[2]; w *= lz[2]; h *= lz[2]; lote(t); V2 v[4] = {{x,y,a,b,col},{x + w,y,c,b,col},{x + w,y + h,c,d,col},{x,y + h,a,d,col}}; for (int i : {0,1,2,0,2,3}) v2.push_back(v[i]); lotes.back().n += 6; }
void lienzo(float w, float h) { if (!(w > 0) || !(h > 0)) return; lz[2] = std::min(640 / w, 480 / h); lz[0] = (640 - w * lz[2]) / 2; lz[1] = (480 - h * lz[2]) / 2; }
void cuadro(uint32_t t, float x, float y, float w, float h, float a, float b, float c, float d, uint32_t col) { u32 g = t ? texDe(t).gl : blanco; if (g) q2(g, x, y, w, h, a, b, c, d, col); }
void texto(float x, float y, float t, const char* s, uint32_t c) { float e = t / 5; for (; *s; s++, x += 4 * e) { int k = *s; if (k >= 'a' && k <= 'z') k -= 32; if (k <= 32 || k > 95) continue; k -= 32; q2(fuente, x, y, 3 * e, t, k * 4 / 256.f, 0, (k * 4 + 3) / 256.f, 5 / 8.f, c); } }
int suena(uint32_t id, float v, float p, bool r) { if (tipo(id) != T_AUDIO || !dev) return 0; const Entrada& e = ent[id - 1]; if (!e.a || !e.c || e.b < 1 || e.b > 2 || (u64)((e.c + BLOQUE_IMA - 1) / BLOQUE_IMA) * e.b * BYTES_IMA > e.tam) return 0; pide(id); S.LockAudioDevice(dev); int k = 0; for (int i = 0; i < 24; i++) if (!voz[i].d) { Voz& z = voz[i]; z.nm = e.c; z.nc = e.b; z.pos = 0; z.paso = (double)e.a / hzSal; z.vi = v * std::min(1.f, 1 - p); z.vd = v * std::min(1.f, 1 + p); z.rep = r; z.bl = -1; z.gen = (z.gen + 1) & 0xFFFFF; z.d = pk + e.off; k = z.gen << 8 | (i + 1); break; } S.UnlockAudioDevice(dev); return k; }
static Voz* vz(int h) { int i = (h & 255) - 1; return i >= 0 && i < 24 && voz[i].gen == (u32)h >> 8 ? &voz[i] : nullptr; } void calla(int h) { if (!dev) return; S.LockAudioDevice(dev); if (Voz* v = vz(h)) v->d = nullptr; S.UnlockAudioDevice(dev); } bool sonando(int h) { if (!dev) return false; S.LockAudioDevice(dev); Voz* v = vz(h); bool r = v && v->d; S.UnlockAudioDevice(dev); return r; }
void paralelo(int n, void (*f)(int, void*), void* u) { if (n <= 0) return; { std::lock_guard<std::mutex> l(om); oF = f; oU = u; oN = n; oI = 0; oAct = obr.size(); oGen++; } ocv.notify_all(); for (int i; (i = oI++) < n;) f(i, u); std::unique_lock<std::mutex> l(om); ofin.wait(l, [] { return oAct == 0; }); }
void etapa(const char* q) { et = q; } const Medidas& medidas() { return ult; } void salir() { sal = true; }
}
int main(int argc, char** argv) {
  setvbuf(stdout, nullptr, _IOLBF, 0); const char* datos = "datos.biz"; const char* cap = nullptr; int lim = 0; bool ven_ = false; for (int i = 1; i < argc; i++) { std::string a = argv[i]; if (a == "--captura" && i + 1 < argc) cap = argv[++i]; else if (a == "--cuadros" && i + 1 < argc) lim = atoi(argv[++i]); else if (a == "--ventana") ven_ = true; else if (a[0] != '-') datos = argv[i]; else i += i + 1 < argc && argv[i + 1][0] != '-'; }
  med.escala = 1; leeIni(); abrePack(datos); rec = std::vector<Rec>(cab.n); printf("[biznaga] %u recursos, %.1f MB\n", cab.n, pkN / 1048576.); iniciaVideo(ven_); hCarga = std::thread(cargador); hVigia = std::thread(vigia); for (int i = 0, n = std::clamp((int)std::thread::hardware_concurrency() - 2, 1, 2); i < n; i++) obr.emplace_back(obrero);
  bool ok = juego_inicia(argc, argv); double ant = ahora(), prox = ant, sumT = 0, subeEn = ant + 3, espera = 3; int nT = 0;
  while (ok && !sal) { double t0 = ahora(); float dt = std::min(t0 - ant, .1); ant = t0; lat++; et = "mando"; leeMando(); et = "carga"; subidas(); ult = med; med.llamadas = med.triangulos = 0; med.texMB = texBytes >> 20; et = "logica"; juego_actualiza(dt); et = "dibujo";
    G.BindFramebuffer(0x8D40, fbo); int w = std::max(1, (int)(VW * med.escala)), h = std::max(1, (int)(VH * med.escala)); G.Viewport(0, 0, w, h); G.Enable(0x0B71); G.DepthMask(1); G.ClearColor(cf[0], cf[1], cf[2], 1); G.Clear(0x4100); juego_dibuja(); vacia();
    static const E z[] = {0x8D00}; G.InvalidateFramebuffer(0x8D40, 1, z); G.BindFramebuffer(0x8D40, 0); G.Viewport(0, 0, VW, VH); G.Disable(0x0B71); G.Clear(0x4000); G.UseProgram(pfin); G.Uniform2f(uEsc, (float)w / VW, (float)h / VH); G.BindTexture(0x0DE1, fboTex); G.BindVertexArray(vaoVacio); G.DrawArrays(4, 0, 3);
    if (verFps) { float g[4]; memcpy(g, lz, sizeof g); lz[0] = lz[1] = 0; lz[2] = 1; char s[96]; snprintf(s, sizeof s, "%.0f FPS  CPU %.1f MS  RES %.0f%%", med.fps, med.msCpu, med.escala * 100); bz::texto(8, 8, 10, s, 0xFF00FFFF); snprintf(s, sizeof s, "%u DIB  %u TRI  %u MB", med.llamadas, med.triangulos, med.texMB); bz::texto(8, 22, 10, s, 0xFF00FFFF); memcpy(lz, g, sizeof g); }
    if (!v2.empty()) { G.Enable(0x0BE2); G.UseProgram(p2d); G.BindVertexArray(vao2d); G.BindBuffer(0x8892, vbo2d); G.BufferData(0x8892, v2.size() * sizeof(V2), v2.data(), 0x88E0); for (auto& l : lotes) { G.BindTexture(0x0DE1, l.tex); G.DrawArrays(4, l.ini, l.n); } G.Disable(0x0BE2); v2.clear(); lotes.clear(); } G.BindVertexArray(0);
    double t1 = ahora(); med.msCpu += ((t1 - t0) * 1000 - med.msCpu) * .1f; if (lim && (int)cuadroN >= lim) { if (cap) captura(cap); sal = true; } et = "pantalla"; S.GL_SwapWindow(ven); cuadroN++;
    // Resolucion dinamica: baja rapido si no se llega al objetivo, sube despacio y espera mas cada vez que subir falla.
    double t2 = ahora(), obj = 1. / (objFps ? objFps : 60); sumT += t2 - t0; if (++nT == 15) { double m = sumT / nT; sumT = nT = 0; if (m > obj * 1.1 && med.escala > escMin) { med.escala = std::max(escMin, med.escala * (float)std::max(.85, sqrt(obj / m))); espera = std::min(30., espera * 1.5); subeEn = t2 + espera; } else if (m < obj * .98 && med.escala < 1 && t2 > subeEn) { med.escala = std::min(1.f, med.escala + .05f); subeEn = t2 + espera; } }
    if (objFps) { prox += obj; if (prox < t2) prox = t2; else { timespec s; s.tv_sec = prox; s.tv_nsec = (prox - s.tv_sec) * 1e9; while (clock_nanosleep(CLOCK_MONOTONIC, TIMER_ABSTIME, &s, nullptr) == 4) {} } } med.fps += (1 / std::max(1e-4, ahora() - t0) - med.fps) * .05f;
    if (cuadroN % 300 == 0) printf("[perf] %.1f fps cpu %.1f ms escala %.2f dib %u tri %u tex %u MB\n", med.fps, med.msCpu, med.escala, med.llamadas, med.triangulos, med.texMB); }
  { std::lock_guard<std::mutex> l(cm); std::lock_guard<std::mutex> k(om); fin = true; } cv.notify_all(); ocv.notify_all(); hCarga.join(); hVigia.join(); for (auto& o : obr) o.join(); if (E e = G.GetError()) fprintf(stderr, "[biznaga] GL error 0x%x\n", e); if (dev) S.CloseAudioDevice(dev); S.Quit(); return ok ? 0 : 1;
}
