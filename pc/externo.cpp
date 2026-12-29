// Formatos que ffmpeg ya sabe leer. Es opcional: si no esta instalado, el archivo queda sin convertir.
#include "pc.h"
#include <fcntl.h>
#include <set>
#include <sys/wait.h>
#include <unistd.h>
bool conFFmpeg(const Bytes& b, const Txt& ext, Pcm& p) {
  static const std::set<Txt> E = {"mp3","ogg","adx","at3","at9","flac","m4a","aac","wma","wav","ast","aif","aiff"}; if (!E.count(ext) || b.empty()) return false;
  char n[] = "/tmp/biznagaXXXXXX"; int f = mkstemp(n); if (f < 0) return false; size_t k = 0; ssize_t r = 0; while (k < b.size() && (r = write(f, &b[k], b.size() - k)) > 0) k += r; close(f); int t[2]; if (k < b.size() || pipe2(t, O_CLOEXEC)) { unlink(n); return false; }
  pid_t h = fork(); if (!h) { dup2(t[1], 1); int z = open("/dev/null", O_RDWR); dup2(z, 0); dup2(z, 2); execlp("ffmpeg", "ffmpeg", "-nostdin", "-protocol_whitelist", "file,pipe", "-i", n, "-vn", "-ac", "2", "-ar", "32000", "-f", "s16le", "-", (char*)nullptr); _exit(127); } close(t[1]);
  Bytes o; u8 q[65536]; while ((r = read(t[0], q, sizeof q)) > 0) { if (o.size() > (1u << 30)) break; o.insert(o.end(), q, q + r); } close(t[0]); int e = 1; if (h > 0) waitpid(h, &e, 0); unlink(n); if (e || o.size() < 4) return false;
  p = Pcm(); p.hz = 32000; p.can.resize(2); Vista v(o); bool mono = true; for (size_t i = 0; i + 3 < v.n; i += 4) { s16 a = v.l16(i), c = v.l16(i + 2); mono &= a == c; p.can[0].push_back(a); p.can[1].push_back(c); } if (mono) p.can.resize(1); p.origen = hash(b.data(), b.size()); return true;
}
