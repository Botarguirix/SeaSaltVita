// Funciones integradas de GameMaker Studio 2 (2.0 a 2.2) que usa el juego: camaras, capas, caminos, rejillas de busqueda, texto...
#include "runtime.h"
#include "gfx.h"
#include "audio.h"
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <unordered_set>
namespace vs {
extern uint64_t gGeomEpoch; void geomTouchObj(int obj); extern uint64_t gTileEpoch; extern int gGuiW, gGuiH, gWinW, gWinH;
double momoTextHeight(Game& g, const std::string& s, double sep, double w); int momoSurfHandle(int id);
void pathCompute(Game::RPath& p);   // runtime.cpp
bool mpPaso(Game& g, Ctx& c, double gx, double gy, double st, double obj);   // fn_gms1.cpp
static const double NOONE = -4;
static inline uint32_t col(const Value& v) { return (uint32_t)v.num() & 0xFFFFFF; }

// ---- datos propios de Studio 2 (vsdata/gms2.bin, convert_vsd.cpp)
bool gGms2 = false; std::vector<float> gSprVel; std::unordered_map<int, int> gInstDepth; static std::vector<int> gGlob;
void gms2Load(const std::string& file) {
    FILE* f = std::fopen(file.c_str(), "rb"); if (!f) return;
    char m[4] = {}; uint32_t v = 0; auto u = [&] { v = 0; if (std::fread(&v, 4, 1, f) != 1) v = 0; return v; };
    if (std::fread(m, 1, 4, f) == 4 && !std::memcmp(m, "GM2B", 4)) {
        gGms2 = true; u(); gSprVel.resize(u()); if (!gSprVel.empty() && std::fread(gSprVel.data(), 4, gSprVel.size(), f) != gSprVel.size()) gSprVel.clear();
        for (uint32_t k = u(); k > 0; k--) gGlob.push_back((int)u());
        uint32_t k = u(); gInstDepth.reserve(k); for (; k > 0; k--) { int id = (int)u(); gInstDepth[id] = (int)u(); }
    }
    std::fclose(f); logf("[gms2] %d sprites, %d codigos globales, %d instancias con profundidad de capa\n", (int)gSprVel.size(), (int)gGlob.size(), (int)gInstDepth.size());
}
// Los tiles de cada sala se leen de vsdata/tiles.bin al entrar: todos juntos eran 36 MB (RoomTile tal cual, 48 bytes)
void gms2Tiles(const std::string& dir, int sala, std::vector<RoomTile>& out) {
    static_assert(sizeof(RoomTile) == 48, "tiles.bin guarda RoomTile"); out.clear();
    FILE* f = std::fopen((dir + "/tiles.bin").c_str(), "rb"); if (!f) return;
    uint32_t c[2] = {}, q[2] = {}; bool ok = std::fread(c, 4, 2, f) == 2 && !std::memcmp(c, "TIL1", 4) && sala >= 0 && (uint32_t)sala < c[1];
    ok = ok && !std::fseek(f, 8 + 8 * sala, SEEK_SET) && std::fread(q, 4, 2, f) == 2 && q[1] < 1000000 && !std::fseek(f, (long)(8 + 8 * c[1] + 48 * q[0]), SEEK_SET);
    if (ok) { out.resize(q[1]); if (q[1] && std::fread(out.data(), 48, q[1], f) != q[1]) { out.clear(); ok = false; } }
    std::fclose(f); if (!ok) logf("[gms2] tiles.bin: no se pudieron leer los de la sala %d%c", sala, 10);
}
void gms2Glob(Game& g) {   // gml_pragma("global"): antes de la primera sala
    static Instance* d = nullptr; if (!d) { d = new Instance(); d->id = 0; d->obj = -1; d->vars.bind(-1); }
    for (int k : gGlob) { Ctx c{d, d}; g.call(k, c, nullptr, 0); }
}

#define NADA(f) VS_FN(f) { return Value(); }
#define CERO(f) VS_FN(f) { return Value(0.0); }
// ---- otras consolas: nunca se usan en esta version
CERO(xboxlive_get_user) CERO(xboxone_show_account_picker) CERO(xboxlive_show_account_picker) NADA(xboxone_stats_add_user) NADA(switch_controller_support_show)
NADA(xboxone_set_savedata_user) CERO(xboxone_user_for_pad) NADA(xboxone_suspend) VS_FN(xboxone_gamedisplayname_for_user) { return Value::str(""); } NADA(xboxlive_stats_add_user)
NADA(xboxlive_set_savedata_user) NADA(switch_save_data_unmount) NADA(switch_save_data_mount) CERO(switch_controller_support_get_selected_id) CERO(xboxone_is_suspending)
CERO(xboxone_is_constrained) NADA(xboxone_achievements_set_progress) CERO(xboxlive_user_is_signed_in) NADA(xboxlive_achievements_set_progress)
NADA(switch_save_data_commit) NADA(switch_error_set_dialog_message) NADA(switch_controller_support_set_singleplayer_only) NADA(switch_controller_support_set_all)
NADA(switch_controller_set_supported_styles) CERO(switch_accounts_open_preselected_user) CERO(switch_accounts_is_user_open) CERO(switch_accounts_get_accounts)
NADA(url_open) NADA(layer_force_draw_depth) NADA(keyboard_clear)
VS_FN(gamepad_get_description) { return Value::str(g.in.gpConnected ? "PS Vita" : ""); }
VS_FN(audio_group_is_loaded) { return Value(1.0); }
VS_FN(audio_group_load) { return Value(1.0); }
VS_FN(audio_sound_set_track_position) { if (a[0].ival() >= 400000) audio::seek(a[0].ival() - 400000, a[1].num()); return Value(); }   // 400000: como fn_audio.cpp
VS_FN(audio_sound_get_track_position) { return Value(a[0].ival() >= 400000 ? audio::position(a[0].ival() - 400000) : 0.0); }

// ---- texto y numeros
VS_FN(string_hash_to_newline) {
    std::string s = a[0].toString(), r; r.reserve(s.size());
    for (size_t k = 0; k < s.size(); k++) if (s[k] != '#') r += s[k]; else if (k && s[k - 1] == '\\') r.back() = '#'; else r += "\r\n";
    return Value::str(std::move(r));
}
static size_t u8pos(const std::string& s, int car) { size_t p = 0; while (car > 0 && p < s.size()) { p++; while (p < s.size() && ((uint8_t)s[p] & 0xC0) == 0x80) p++; car--; } return p; }
VS_FN(string_height) { return Value(momoTextHeight(g, a[0].toString(), -1, -1)); }
VS_FN(string_insert) { std::string s = a[1].toString(); s.insert(u8pos(s, a[2].ival() - 1), a[0].toString()); return Value::str(s); }
VS_FN(string_upper) {   // tambien letras con tilde y la enie (UTF-8: C3 A0..BE -> C3 80..9E, salvo la division C3 B7)
    std::string s = a[0].toString();
    for (size_t i = 0; i < s.size(); i++) { unsigned char c = (unsigned char)s[i];
        if (c >= 'a' && c <= 'z') s[i] = (char)(c - 32);
        else if (c == 0xC3 && i + 1 < s.size()) { unsigned char d = (unsigned char)s[i + 1]; if (d >= 0xA0 && d <= 0xBE && d != 0xB7) s[i + 1] = (char)(d - 0x20); i++; } }
    return Value::str(s); }
VS_FN(string_letters) { std::string r; for (char ch : a[0].toString()) if ((ch >= 'a' && ch <= 'z') || (ch >= 'A' && ch <= 'Z')) r += ch; return Value::str(r); }
VS_FN(string_digits) { std::string r; for (char ch : a[0].toString()) if (ch >= '0' && ch <= '9') r += ch; return Value::str(r); }
VS_FN(chr) {
    uint32_t k = (uint32_t)a[0].num(); std::string r;
    if (k < 0x80) r += (char)k; else if (k < 0x800) { r += (char)(0xC0 | k >> 6); r += (char)(0x80 | (k & 63)); } else { r += (char)(0xE0 | k >> 12); r += (char)(0x80 | ((k >> 6) & 63)); r += (char)(0x80 | (k & 63)); }
    return Value::str(r);
}
VS_FN(ord) {
    const std::string s = a[0].toString(); if (s.empty()) return Value(0.0); uint8_t b = (uint8_t)s[0];
    if (b >= 0xE0 && s.size() > 2) return Value((double)((b & 15) << 12 | (s[1] & 63) << 6 | (s[2] & 63)));
    if (b >= 0xC0 && s.size() > 1) return Value((double)((b & 31) << 6 | (s[1] & 63)));
    return Value((double)b);
}
VS_FN(mean) { double s = 0; for (int k = 0; k < n; k++) s += a[k].num(); return Value(n ? s / n : 0.0); }
VS_FN(array_length_1d) { return Value(a[0].isArr() && !a[0].a->rows.empty() ? (double)a[0].a->rows[0].size() : 0.0); }
static BuiltinReg regNewArr("@@NewGMLArray@@", [](Game&, Ctx&, Value* a, int n) -> Value { Value r = Value::newArr(); r.a->rows.resize(1); for (int k = 0; k < n; k++) r.a->rows[0].push_back(a[k]); return r; });
VS_FN(merge_colour) { uint32_t p = col(a[0]), q = col(a[1]), r = 0; double t = a[2].num(); for (int s = 0; s < 24; s += 8) r |= (uint32_t)std::clamp((int)(((p >> s) & 255) * (1 - t) + ((q >> s) & 255) * t), 0, 255) << s; return Value((double)r); }
VS_FN(point_in_rectangle) { double x = a[0].num(), y = a[1].num(); return Value(x >= a[2].num() && y >= a[3].num() && x <= a[4].num() && y <= a[5].num()); }
VS_FN(point_in_circle) { double x = a[0].num() - a[2].num(), y = a[1].num() - a[3].num(), r = a[4].num(); return Value(x * x + y * y <= r * r); }
VS_FN(rectangle_in_rectangle) {   // 0 fuera, 1 dentro, 2 a medias
    double v[8]; for (int k = 0; k < 8; k++) v[k] = a[k].num();
    for (int k = 0; k < 8; k += 4) { if (v[k] > v[k + 2]) std::swap(v[k], v[k + 2]); if (v[k + 1] > v[k + 3]) std::swap(v[k + 1], v[k + 3]); }
    if (v[0] > v[6] || v[2] < v[4] || v[1] > v[7] || v[3] < v[5]) return Value(0.0);
    return Value(v[0] >= v[4] && v[2] <= v[6] && v[1] >= v[5] && v[3] <= v[7] ? 1.0 : 2.0);
}

// ---- salas, objetos, instancias
VS_FN(room_restart) { g.pendingRoom = g.room; return Value(); }
VS_FN(object_get_sprite) { int o = a[0].ival(); return Value(o >= 0 && o < (int)g.d.objects.size() ? (double)g.d.objects[o].sprite : -1.0); }
VS_FN(sprite_exists) { int s = a[0].ival(); return Value(s >= 0 && s < (int)g.sprites.size() && g.sprites[s].valid); }
VS_FN(instance_create_depth) {
    Instance* i = g.createInstance(a[0].num(), a[1].num(), a[3].ival(), false); if (!i) return Value(NOONE);
    i->depth = (float)a[2].num(); int id = i->id; g.fireEvent(i, EV_CREATE, 0); return Value((double)id);
}
VS_FN(instance_furthest) {
    double x = a[0].num(), y = a[1].num(), m = -1; int id = -4;
    g.eachTarget(a[2].num(), c, [&](Instance* i) { double dx = i->x - x, dy = i->y - y, q = dx * dx + dy * dy; if (q > m) { m = q; id = i->id; } return false; });
    return Value((double)id);
}
VS_FN(window_mouse_get_x) { return Value(0.0); }
VS_FN(window_mouse_get_y) { return Value(0.0); }
VS_FN(display_get_gui_width) { return Value((double)(gGuiW > 0 ? gGuiW : gWinW)); }
VS_FN(display_get_gui_height) { return Value((double)(gGuiH > 0 ? gGuiH : gWinH)); }

// ---- vistas y camaras: la camara N es la de la vista N
static ViewState& vw(Game& g, const Value& v) { return g.views[std::clamp(v.ival(), 0, 7)]; }
VS_FN(view_get_camera) { return Value((double)a[0].ival()); }
NADA(view_set_camera)
#define VISTA(f, campo) VS_FN(view_get_##f) { return Value((double)vw(g, a[0]).campo); } VS_FN(view_set_##f) { vw(g, a[0]).campo = a[1].num(); return Value(); }
VISTA(xport, xport) VISTA(yport, yport) VISTA(wport, wport) VISTA(hport, hport)
VS_FN(view_get_visible) { return Value(vw(g, a[0]).visible); }
VS_FN(view_set_visible) { vw(g, a[0]).visible = a[1].truthy(); return Value(); }
VS_FN(view_get_surface_id) { return Value(-1.0); }
VS_FN(view_set_surface_id) { if (a[1].num() >= 0) g.warnOnce("view_set_surface_id sin efecto"); return Value(); }
#define CAM(f, campo) VS_FN(camera_get_view_##f) { return Value((double)vw(g, a[0]).campo); }
CAM(x, xview) CAM(y, yview) CAM(width, wview) CAM(height, hview) CAM(angle, angle) CAM(border_x, hborder) CAM(border_y, vborder) CAM(speed_x, hspeed) CAM(speed_y, vspeed) CAM(target, obj)
VS_FN(camera_set_view_pos) { auto& v = vw(g, a[0]); v.xview = a[1].num(); v.yview = a[2].num(); return Value(); }
VS_FN(camera_set_view_size) { auto& v = vw(g, a[0]); v.wview = a[1].num(); v.hview = a[2].num(); return Value(); }
VS_FN(camera_set_view_border) { auto& v = vw(g, a[0]); v.hborder = a[1].ival(); v.vborder = a[2].ival(); return Value(); }
VS_FN(camera_set_view_speed) { auto& v = vw(g, a[0]); v.hspeed = a[1].ival(); v.vspeed = a[2].ival(); return Value(); }
VS_FN(camera_set_view_target) { vw(g, a[0]).obj = a[1].ival(); return Value(); }
VS_FN(camera_set_view_angle) { vw(g, a[0]).angle = a[1].num(); return Value(); }

// ---- capas: solo las usan tile_layer_show y tile_layer_hide (aqui, directas)
VS_FN(layer_get_all) { std::vector<int> d; for (auto& t : g.tiles) if (d.empty() || d.back() != t.depth) d.push_back(t.depth); std::sort(d.begin(), d.end()); d.erase(std::unique(d.begin(), d.end()), d.end());
    Value r = Value::newArr(); r.a->rows.resize(1); for (int k : d) r.a->rows[0].push_back(Value((double)k)); return r; }
VS_FN(layer_get_depth) { return Value(a[0].num()); }
VS_FN(layer_get_all_elements) { Value r = Value::newArr(); r.a->rows.resize(1); for (auto& t : g.tiles) if (t.depth == a[0].ival()) r.a->rows[0].push_back(Value((double)t.id)); return r; }
VS_FN(layer_get_element_type) { return Value(7.0); }   // layerelementtype_tile
VS_FN(layer_tile_visible) { int id = a[0].ival(); for (auto& t : g.tiles) if (t.id == id) { if (t.visible != a[1].truthy()) { t.visible = !t.visible; gTileEpoch++; } break; } return Value(); }

// ---- caminos creados por el juego. Cada numero se usa una vez libre; los del archivo de datos no se borran
static std::unordered_set<int> gPLibre;
static Game::RPath* cam(Game& g, const Value& v) { int k = v.ival(); return k >= 0 && k < (int)g.paths.size() && !gPLibre.count(k) ? &g.paths[k] : nullptr; }
VS_FN(path_add) {
    int k; if (gPLibre.size() > 256) { k = *std::min_element(gPLibre.begin(), gPLibre.end()); gPLibre.erase(k); g.paths[k] = Game::RPath(); } else { k = (int)g.paths.size(); g.paths.emplace_back(); }
    g.paths[k].closed = true; return Value((double)k);
}
VS_FN(path_exists) { return Value(cam(g, a[0]) != nullptr); }
VS_FN(path_delete) { if (auto* p = cam(g, a[0])) { *p = Game::RPath(); gPLibre.insert(a[0].ival()); } return Value(); }
VS_FN(path_get_length) { auto* p = cam(g, a[0]); return Value(p ? (double)p->len : 0.0); }
VS_FN(path_get_point_x) { auto* p = cam(g, a[0]); int k = a[1].ival(); return Value(p && k >= 0 && k < (int)p->px.size() ? (double)p->px[k] : 0.0); }
VS_FN(path_get_point_y) { auto* p = cam(g, a[0]); int k = a[1].ival(); return Value(p && k >= 0 && k < (int)p->py.size() ? (double)p->py[k] : 0.0); }
static void pPon(Game::RPath& p, size_t k, double x, double y, double s) { p.px.insert(p.px.begin() + k, (float)x); p.py.insert(p.py.begin() + k, (float)y); p.ps.insert(p.ps.begin() + k, (float)s); }
VS_FN(path_add_point) { if (auto* p = cam(g, a[0])) { pPon(*p, p->px.size(), a[1].num(), a[2].num(), a[3].num()); pathCompute(*p); } return Value(); }
VS_FN(path_insert_point) { if (auto* p = cam(g, a[0])) { pPon(*p, (size_t)std::clamp(a[1].ival(), 0, (int)p->px.size()), a[2].num(), a[3].num(), a[4].num()); pathCompute(*p); } return Value(); }
VS_FN(path_change_point) { auto* p = cam(g, a[0]); int k = a[1].ival(); if (p && k >= 0 && k < (int)p->px.size()) { p->px[k] = (float)a[2].num(); p->py[k] = (float)a[3].num(); p->ps[k] = (float)a[4].num(); pathCompute(*p); } return Value(); }
VS_FN(path_clear_points) { if (auto* p = cam(g, a[0])) { p->px.clear(); p->py.clear(); p->ps.clear(); pathCompute(*p); } return Value(); }
VS_FN(path_set_closed) { if (auto* p = cam(g, a[0])) { p->closed = a[1].truthy(); pathCompute(*p); } return Value(); }
VS_FN(path_set_kind) { if (auto* p = cam(g, a[0])) { p->smooth = a[1].truthy(); pathCompute(*p); } return Value(); }

// ---- rejillas de busqueda (mp_grid): -1 ocupada, 0 libre
struct Rejilla { double x, y, cw, ch; int w, h; std::vector<int> d; };
static std::vector<Rejilla> gRej; extern bool gRecortes;
static uint64_t gRejVer = 1;   // cambia con cada cambio de una rejilla
static Rejilla* rej(const Value& v) { int k = v.ival(); return k >= 0 && k < (int)gRej.size() ? &gRej[k] : nullptr; }
VS_FN(mp_grid_create) { Rejilla r{a[0].num(), a[1].num(), a[4].num(), a[5].num(), std::max(0, a[2].ival()), std::max(0, a[3].ival()), {}}; r.d.assign((size_t)r.w * r.h, 0); gRej.push_back(std::move(r)); return Value((double)(gRej.size() - 1)); }
VS_FN(mp_grid_clear_all) { gRejVer++; if (auto* r = rej(a[0])) std::fill(r->d.begin(), r->d.end(), 0); return Value(); }
static void zona(const Rejilla& r, double l, double t, double rr, double b, int& x0, int& y0, int& x1, int& y1) {
    if (l > rr) std::swap(l, rr); if (t > b) std::swap(t, b);
    x0 = std::max(0, (int)std::floor((l - r.x) / r.cw)); x1 = std::min(r.w - 1, (int)std::floor((rr - r.x) / r.cw)); y0 = std::max(0, (int)std::floor((t - r.y) / r.ch)); y1 = std::min(r.h - 1, (int)std::floor((b - r.y) / r.ch));
}
VS_FN(mp_grid_clear_rectangle) { gRejVer++; if (auto* r = rej(a[0])) { int x0, y0, x1, y1; zona(*r, a[1].num(), a[2].num(), a[3].num(), a[4].num(), x0, y0, x1, y1); for (int x = x0; x <= x1; x++) for (int y = y0; y <= y1; y++) r->d[x * r->h + y] = 0; } return Value(); }
VS_FN(mp_grid_add_instances) {
    gRejVer++; auto* r = rej(a[0]); if (!r) return Value(); bool prec = a[2].truthy();
    g.eachTarget(a[1].num(), c, [&](Instance* i) {
        if (!i->active || g.maskOf(i) < 0) return false;
        double l, t, rr, b; g.bbox(i, l, t, rr, b); int x0, y0, x1, y1; zona(*r, l, t, rr, b, x0, y0, x1, y1);
        for (int x = x0; x <= x1; x++) for (int y = y0; y <= y1; y++) { int& q = r->d[x * r->h + y]; if (q >= 0 && (!prec || g.rectInInstance(i, r->x + x * r->cw, r->y + y * r->ch, r->x + (x + 1) * r->cw - 1, r->y + (y + 1) * r->ch - 1, true))) q = -1; }
        return false;
    });
    return Value();
}
VS_FN(mp_grid_path) {   // por anchura desde el origen; primero en recto y luego en diagonal si las dos casillas de al lado estan libres
    auto* r = rej(a[0]); auto* p = cam(g, a[1]); if (!r || !p) return Value(0.0);
    double sx = a[2].num(), sy = a[3].num(), gx = a[4].num(), gy = a[5].num(); bool diag = a[6].truthy(); const int H = r->h, W = r->w;
    int xs = (int)std::floor((sx - r->x) / r->cw), ys = (int)std::floor((sy - r->y) / r->ch), xg = (int)std::floor((gx - r->x) / r->cw), yg = (int)std::floor((gy - r->y) / r->ch);
    auto en = [&](int x, int y) { return x >= 0 && y >= 0 && x < W && y < H; };
    if (!en(xs, ys) || !en(xg, yg) || r->d[xs * H + ys] < 0 || r->d[xg * H + yg] < 0) return Value(0.0);
    // Recorte: muchas criaturas piden camino hasta el mismo sitio en el mismo frame (20 a la vez: 85 ms en la Vita). La busqueda se hace una
    // vez desde la meta y cada una la sigue desde su casilla: caminos igual de cortos, aunque pueden elegir otro lado al empatar.
    if (gRecortes) {
        static std::vector<int> f, cf; static size_t qi = 0; static uint64_t ver = 0; static int rk = -1, met = -1; static bool dg = false; static std::vector<int> base; const int m = xg * H + yg;
        static const bool completa = std::getenv("VS_BFSCOMPLETO") != nullptr;   // como antes: toda la rejilla de una vez
        // la rejilla se borra y se rellena igual una y otra vez: lo que cuenta es si ha cambiado el contenido
        if (ver != gRejVer && base == r->d) ver = gRejVer;
        if (ver != gRejVer || rk != a[0].ival() || met != m || dg != diag) { base = r->d;
            ver = gRejVer; rk = a[0].ival(); met = m; dg = diag; f = r->d; cf.clear(); f[m] = 1; cf.push_back(m); qi = 0;
        }
        // La busqueda desde la meta avanza solo hasta etiquetar la casilla de quien pregunta y sigue donde se quedo si otra esta mas lejos: las
        // etiquetas salen en orden de distancia, asi que las de las casillas ya etiquetadas son las mismas que con la rejilla entera
        while (qi < cf.size() && (completa || f[xs * H + ys] == 0)) {
            const int v = cf[qi++], x = v / H, y = v % H, k = f[v] + 1; auto paso = [&](int dx, int dy) { return en(x + dx, y + dy) && r->d[(x + dx) * H + y + dy] >= 0; };
            auto pon = [&](int dx, int dy) { int& w = f[(x + dx) * H + y + dy]; if (w == 0) { w = k; cf.push_back((x + dx) * H + y + dy); } };
            const bool f4 = paso(-1, 0), f6 = paso(1, 0), f8 = paso(0, -1), f2 = paso(0, 1);
            if (f4) pon(-1, 0); if (f6) pon(1, 0); if (f8) pon(0, -1); if (f2) pon(0, 1);
            if (diag) { if (f4 && f2 && paso(-1, 1)) pon(-1, 1); if (f6 && f2 && paso(1, 1)) pon(1, 1); if (f4 && f8 && paso(-1, -1)) pon(-1, -1); if (f6 && f8 && paso(1, -1)) pon(1, -1); }
        }
        int x = xs, y = ys; if (f[x * H + y] <= 0) return Value(0.0);
        p->px.clear(); p->py.clear(); p->ps.clear(); p->closed = false; p->smooth = false;
        auto add = [&](double X, double Y) { p->px.push_back((float)X); p->py.push_back((float)Y); p->ps.push_back(100); };
        add(sx, sy); static const int ex[8] = {-1, 1, 0, 0, -1, 1, -1, 1}, ey[8] = {0, 0, -1, 1, 1, 1, -1, -1};
        while (x != xg || y != yg) {
            const int k = f[x * H + y] - 1; int n = 0;
            for (; n < (diag ? 8 : 4); n++) if (en(x + ex[n], y + ey[n]) && f[(x + ex[n]) * H + y + ey[n]] == k && (n < 4 || (f[(x + ex[n]) * H + y] >= 0 && f[x * H + y + ey[n]] >= 0))) break;
            if (n >= (diag ? 8 : 4)) break;
            x += ex[n]; y += ey[n]; if (x != xg || y != yg) add(r->x + r->cw * x + r->cw / 2, r->y + r->ch * y + r->ch / 2);
        }
        add(gx, gy); pathCompute(*p); return Value(true);
    }
    static std::vector<int> cola; cola.clear(); auto& d = r->d; bool ok = false;
    d[xs * H + ys] = 1; cola.push_back(xs * H + ys);
    for (size_t q = 0; q < cola.size(); q++) {
        int v = cola[q], x = v / H, y = v % H; if (x == xg && y == yg) { ok = true; break; }
        int k = d[v] + 1; auto lib = [&](int dx, int dy) { return en(x + dx, y + dy) && d[(x + dx) * H + y + dy] == 0; };
        bool f4 = lib(-1, 0), f6 = lib(1, 0), f8 = lib(0, -1), f2 = lib(0, 1), f1 = diag && f4 && f2 && lib(-1, 1), f7 = diag && f4 && f8 && lib(-1, -1), f3 = diag && f6 && f2 && lib(1, 1), f9 = diag && f6 && f8 && lib(1, -1);
        auto pon = [&](bool f, int dx, int dy) { if (f) { int w = (x + dx) * H + y + dy; d[w] = k; cola.push_back(w); } };
        pon(f4, -1, 0); pon(f6, 1, 0); pon(f8, 0, -1); pon(f2, 0, 1); pon(f1, -1, 1); pon(f3, 1, 1); pon(f7, -1, -1); pon(f9, 1, -1);
    }
    if (ok) {
        static const int dx[8] = {-1, 1, 0, 0, -1, 1, -1, 1}, dy[8] = {0, 0, -1, 1, 1, 1, -1, -1};
        p->px.clear(); p->py.clear(); p->ps.clear(); p->closed = false; p->smooth = false;
        auto add = [&](double x, double y) { p->px.push_back((float)x); p->py.push_back((float)y); p->ps.push_back(100); };
        add(gx, gy); int x = xg, y = yg;
        while (x != xs || y != ys) {
            int k = d[x * H + y] - 1, m = 0; for (; m < (diag ? 8 : 4); m++) if (en(x + dx[m], y + dy[m]) && d[(x + dx[m]) * H + y + dy[m]] == k) break;
            if (m >= (diag ? 8 : 4)) break;
            x += dx[m]; y += dy[m]; if (x != xs || y != ys) add(r->x + r->cw * x + r->cw / 2, r->y + r->ch * y + r->ch / 2);
        }
        add(sx, sy); std::reverse(p->px.begin(), p->px.end()); std::reverse(p->py.begin(), p->py.end()); pathCompute(*p);
    }
    for (int v : cola) d[v] = 0;
    return Value(ok);
}
VS_FN(mp_potential_path_object) {   // pasos de mp_potential_step_object desde donde esta la instancia, que luego vuelve a su sitio
    auto* p = cam(g, a[0]); Instance* s = c.self; if (!p || !s) return Value(0.0);
    double gx = a[1].num(), gy = a[2].num(), st = a[3].num(), f = a[4].num(); const float x0 = s->x, y0 = s->y, d0 = s->direction;
    double lim = f * std::hypot(gx - x0, gy - y0); bool ok = false;
    p->px.assign(1, x0); p->py.assign(1, y0); p->ps.assign(1, 100); p->closed = false; p->smooth = false;
    for (double l = 0; st > 0 && l <= lim;) {
        float ax = s->x, ay = s->y; bool fin = mpPaso(g, c, gx, gy, st, a[5].num()); double q = std::hypot(s->x - ax, s->y - ay);
        if (q <= 0) { ok = fin; break; }
        p->px.push_back(s->x); p->py.push_back(s->y); p->ps.push_back(100); l += q; if (fin) { ok = true; break; }
    }
    s->x = x0; s->y = y0; s->direction = d0; gGeomEpoch++; geomTouchObj(s->obj); pathCompute(*p); return Value(ok);
}

// ---- dibujo
VS_FN(gpu_set_blendmode) { g.blendMode = a[0].ival(); gfx::setBlend(g.blendMode); return Value(); }
static const SFrame* marco(Game& g, Ctx& c, const Value& spr, const Value& sub) {
    int s = spr.ival(); if (s < 0 || s >= (int)g.sprites.size() || g.sprites[s].frames.empty()) return nullptr;
    double k = sub.num(); if (k < 0 && c.self) k = c.self->image_index;
    int n = (int)g.sprites[s].frames.size(); return &g.sprites[s].frames[((int)std::floor(k) % n + n) % n];
}
VS_FN(draw_sprite_part) { if (auto* f = marco(g, c, a[0], a[1])) g.drawFramePart(*f, a[2].num(), a[3].num(), a[4].num(), a[5].num(), a[6].num(), a[7].num(), 1, 1, 0xFFFFFF, g.drawAlpha); return Value(); }
VS_FN(draw_sprite_general) {   // sprite, sub, izq, arriba, ancho, alto, x, y, escx, escy, giro, c1..c4, alfa
    auto* f = marco(g, c, a[0], a[1]); if (!f) return Value();
    double l = a[2].num(), t = a[3].num(), w = a[4].num(), h = a[5].num(), xs = a[8].num(), ys = a[9].num(), r = a[10].num() * M_PI / 180, ca = std::cos(r), sa = std::sin(r), x = a[6].num(), y = a[7].num();
    double x0 = std::max(l, (double)f->tx), y0 = std::max(t, (double)f->ty), x1 = std::min(l + w, (double)f->tx + f->sw), y1 = std::min(t + h, (double)f->ty + f->sh); if (x1 <= x0 || y1 <= y0) return Value();
    double px[4] = {x0, x1, x1, x0}, py[4] = {y0, y0, y1, y1}; float xy[8], uv[8]; uint32_t cc[4] = {col(a[11]), col(a[12]), col(a[13]), col(a[14])};
    for (int k = 0; k < 4; k++) { double q = (px[k] - l) * xs, z = (py[k] - t) * ys; xy[k * 2] = (float)(x + q * ca + z * sa); xy[k * 2 + 1] = (float)(y - q * sa + z * ca); uv[k * 2] = (float)(f->sx + px[k] - f->tx); uv[k * 2 + 1] = (float)(f->sy + py[k] - f->ty); }
    gfx::quad(f->tex, xy, uv, cc, (float)a[15].num()); return Value();
}
VS_FN(draw_circle_colour) {
    const int N = 24; double x = a[0].num(), y = a[1].num(), r = a[2].num(); uint32_t c1 = col(a[3]), c2 = col(a[4]); float xy[N * 6], al[N * 3]; uint32_t cc[N * 3];
    for (int k = 0; k < N; k++) {
        double p = k * 2 * M_PI / N, q = (k + 1) * 2 * M_PI / N; float v[6] = {(float)x, (float)y, (float)(x + r * std::cos(p)), (float)(y + r * std::sin(p)), (float)(x + r * std::cos(q)), (float)(y + r * std::sin(q))};
        if (a[5].truthy()) { gfx::line(v[2], v[3], v[4], v[5], c2, c2, (float)g.drawAlpha, 1); continue; }
        std::memcpy(xy + k * 6, v, sizeof v); cc[k * 3] = c1; cc[k * 3 + 1] = cc[k * 3 + 2] = c2; al[k * 3] = al[k * 3 + 1] = al[k * 3 + 2] = (float)g.drawAlpha;
    }
    if (!a[5].truthy()) gfx::tris(-1, N * 3, xy, nullptr, cc, al);
    return Value();
}
VS_FN(sprite_create_from_surface) {   // superficie, x, y, ancho, alto, quitar fondo, suavizar, origen x, origen y: una copia en otra superficie
    int src = momoSurfHandle(a[0].ival()), w = a[3].ival(), h = a[4].ival(); if (!src || w <= 0 || h <= 0) return Value(-1.0);
    int d = gfx::surfaceCreate(w, h); if (d == -1) return Value(-1.0);
    int pr = gfx::shaderCurrent(); gfx::shaderSet(-1); gfx::surfaceSetTarget(d); gfx::setBlendExt(2, 1);
    float x = (float)a[1].num(), y = (float)a[2].num(), fw = (float)w, fh = (float)h, xy[8] = {0, 0, fw, 0, fw, fh, 0, fh}, uv[8] = {x, y, x + fw, y, x + fw, y + fh, x, y + fh}; uint32_t cc[4] = {0xFFFFFF, 0xFFFFFF, 0xFFFFFF, 0xFFFFFF};
    gfx::quad(src, xy, uv, cc, 1); gfx::surfaceResetTarget(); gfx::setBlend(g.blendMode); gfx::shaderSet(pr);
    RSprite s; s.name = "@superficie"; s.w = w; s.h = h; s.ox = a[7].ival(); s.oy = a[8].ival(); s.br = w - 1; s.bb = h - 1;
    SFrame f; f.tex = d; f.texW = w; f.texH = h; f.sw = w; f.sh = h; f.bw = w; f.bh = h; s.frames.push_back(f); g.sprites.push_back(std::move(s)); return Value((double)(g.sprites.size() - 1));
}
// texturas de los shaders. Numero de textura: sprite * 1024 + imagen (sprite_get_texture) o kSurf + superficie
static const int kSurf = 1 << 28;
int shProgDe(Game& g, const Value& v);   // fn_momo.cpp
VS_FN(shader_get_sampler_index) { return Value((double)gfx::shaderUniform(shProgDe(g, a[0]), a[1].toString())); }
VS_FN(surface_get_texture) { return Value((double)(kSurf + a[0].ival())); }
VS_FN(texture_set_stage) {
    int t = a[1].ival(), h = 0;
    if (t >= kSurf) h = momoSurfHandle(t - kSurf); else if (t >= 0) { int s = t / 1024, f = t % 1024; if (s < (int)g.sprites.size() && f < (int)g.sprites[s].frames.size()) h = g.sprites[s].frames[f].tex; else h = -1; } else h = -1;
    gfx::texStage(a[0].ival(), h); return Value();
}
VS_FN(shader_set_uniform_f_array) { if (a[1].isArr() && !a[1].a->rows.empty()) { std::vector<float> v; for (auto& q : a[1].a->rows[0]) v.push_back((float)q.num()); gfx::shaderUniformArr(a[0].ival(), v.data(), (int)v.size()); } return Value(); }
} // namespace vs
