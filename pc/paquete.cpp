// Zip para PortMaster. Se guarda sin comprimir (los datos ETC2/ADPCM ya no bajan) y con permisos de ejecucion.
#include "pc.h"
#include <filesystem>
#include <fstream>
namespace fs = std::filesystem;
struct Zip { std::ofstream f; Bytes dir; u64 pos = 0; u32 n = 0; static void p(Bytes& b, u32 v, int k) { while (k--) { b.push_back(v); v >>= 8; } }
  static u32 crc(const Bytes& d) { static u32 T[256]; if (!T[1]) for (u32 i = 0; i < 256; i++) { u32 c = i; for (int k = 0; k < 8; k++) c = c & 1 ? c >> 1 ^ 0xEDB88320 : c >> 1; T[i] = c; } u32 c = ~0u; for (u8 b : d) c = T[(c ^ b) & 255] ^ c >> 8; return ~c; }
  void mete(const Txt& nom, const Bytes& d, bool ej) { if (pos + d.size() + 4096 > 0xFFFFFFFFull) throw Error("el zip pasaria de 4 GB: copia el .biz aparte"); u32 c = crc(d); Bytes h; p(h, 0x04034b50, 4); p(h, 20, 2); p(h, 0x800, 2); p(h, 0, 2); p(h, 0, 2); p(h, 0x5C21, 2); p(h, c, 4); p(h, d.size(), 4); p(h, d.size(), 4); p(h, nom.size(), 2); p(h, 0, 2); h.insert(h.end(), nom.begin(), nom.end());
    p(dir, 0x02014b50, 4); p(dir, 0x0314, 2); p(dir, 20, 2); p(dir, 0x800, 2); p(dir, 0, 2); p(dir, 0, 2); p(dir, 0x5C21, 2); p(dir, c, 4); p(dir, d.size(), 4); p(dir, d.size(), 4); p(dir, nom.size(), 2); p(dir, 0, 2); p(dir, 0, 2); p(dir, 0, 2); p(dir, 0, 2); p(dir, (u32)(ej ? 0100755 : 0100644) << 16, 4); p(dir, pos, 4); dir.insert(dir.end(), nom.begin(), nom.end()); f.write((char*)h.data(), h.size()); f.write((const char*)d.data(), d.size()); pos += h.size() + d.size(); n++; }
  void cierra() { Bytes e; p(e, 0x06054b50, 4); p(e, 0, 4); p(e, n, 2); p(e, n, 2); p(e, dir.size(), 4); p(e, pos, 4); p(e, 0, 2); f.write((char*)dir.data(), dir.size()); f.write((char*)e.data(), e.size()); f.close(); if (!f) throw Error("no se pudo terminar el zip"); } };
static Txt esc(const Txt& s, bool xml) { Txt o; for (char c : s) { if (xml) { if (c == '&') { o += "&amp;"; continue; } if (c == '<') { o += "&lt;"; continue; } } else if (c == '"' || c == '\\') o += '\\'; if ((u8)c >= 32) o += c; } return o; }
int empaquetar(const Txt& bin, const Txt& nom, const Txt& tit, const Txt& sal, const Txt& datos) {
  if (nom.empty()) throw Error("falta --nombre"); for (char c : nom) if (!((c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') || c == '_' || c == '-')) throw Error("--nombre solo admite minusculas, numeros, - y _"); for (char c : tit) if (strchr("/\\:*?\"<>|$`'", c)) throw Error("--titulo tiene caracteres que no se pueden usar en un archivo");
  if (!fs::is_directory(fs::u8path(bin))) throw Error("no existe la carpeta " + bin); bool hay = false; for (auto& f : fs::directory_iterator(fs::u8path(bin))) if (f.is_regular_file()) { Bytes b = leerDisco(f.path().u8string()); Vista v(b); if (v.es(0, "\x7f" "ELF") && v.l16(18) == 183) hay = true; } if (!hay) throw Error("no hay ningun ejecutable ARM64 en " + bin + " (corre primero ./construir.sh consola)");
  auto P = fs::u8path(sal); if (P.has_parent_path()) fs::create_directories(P.parent_path()); Zip z; z.f.open(P, std::ios::binary); if (!z.f) throw Error("no se puede escribir " + sal); auto T = [](const Txt& s) { return Bytes(s.begin(), s.end()); };
  Txt sh = R"(#!/bin/bash
XDG_DATA_HOME=${XDG_DATA_HOME:-$HOME/.local/share}
if [ -d "/opt/system/Tools/PortMaster/" ]; then controlfolder="/opt/system/Tools/PortMaster"
elif [ -d "/opt/tools/PortMaster/" ]; then controlfolder="/opt/tools/PortMaster"
elif [ -d "$XDG_DATA_HOME/PortMaster/" ]; then controlfolder="$XDG_DATA_HOME/PortMaster"
else controlfolder="/roms/ports/PortMaster"; fi
source "$controlfolder/control.txt"
[ -f "${controlfolder}/mod_${CFW_NAME}.txt" ] && source "${controlfolder}/mod_${CFW_NAME}.txt"
get_controls
GAMEDIR="/$directory/ports/@N@"
cd "$GAMEDIR" || exit 1
> "$GAMEDIR/log.txt" && exec > >(tee "$GAMEDIR/log.txt") 2>&1
export SDL_GAMECONTROLLERCONFIG="$sdl_controllerconfig"
if [ ! -f datos.biz ]; then
  pm_message "Falta datos.biz. Conviertelo en tu PC con Biznaga y copialo a ports/@N@/"
  sleep 6; pm_finish; exit 1
fi
$ESUDO chmod +x "$GAMEDIR/juego"
pm_platform_helper "$GAMEDIR/juego"
./juego datos.biz
pm_finish
)"; for (size_t q; (q = sh.find("@N@")) != Txt::npos;) sh.replace(q, 3, nom);
  z.mete(tit + ".sh", T(sh), true); for (auto& f : fs::recursive_directory_iterator(fs::u8path(bin))) if (f.is_regular_file()) { Txt r = fs::relative(f.path(), fs::u8path(bin)).generic_u8string(); if (extension(r) == "biz") continue; Bytes b = leerDisco(f.path().u8string()); bool ej = Vista(b).es(0, "\x7f" "ELF") || extension(r) == "sh"; z.mete(nom + "/" + r, b, ej); }
  z.mete(nom + "/port.json", T("{\n  \"version\": 4,\n  \"name\": \"" + nom + ".zip\",\n  \"items\": [\"" + esc(tit, false) + ".sh\", \"" + nom + "\"],\n  \"items_opt\": [],\n  \"attr\": {\n    \"title\": \"" + esc(tit, false) + "\",\n    \"porter\": [],\n    \"desc\": \"Port nativo hecho con Biznaga. Requiere datos.biz creado desde tu propia copia.\",\n    \"inst\": \"Copia datos.biz a ports/" + nom + "/\",\n    \"genres\": [],\n    \"image\": null,\n    \"rtr\": false,\n    \"exp\": false,\n    \"runtime\": [],\n    \"reqs\": [\"analog_2\"],\n    \"arch\": [\"aarch64\"]\n  }\n}\n"), false);
  z.mete(nom + "/gameinfo.xml", T("<?xml version=\"1.0\" encoding=\"utf-8\"?>\n<gameList>\n  <game>\n    <path>./" + esc(tit, true) + ".sh</path>\n    <name>" + esc(tit, true) + "</name>\n  </game>\n</gameList>\n"), false);
  if (!datos.empty()) { z.mete(nom + "/datos.biz", leerDisco(datos), false); printf("OJO: este zip lleva datos de tu juego. Es solo para tu consola, no lo compartas.\n"); } z.cierra(); printf("Listo: %s (%u archivos, %.1f MB)\n", sal.c_str(), z.n, z.pos / 1048576.); return 0;
}
