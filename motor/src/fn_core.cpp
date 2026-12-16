// Funciones builtin GML (no graficas) usadas por Valdis Story.
#include <unordered_map>
#include "runtime.h"
#include "gfx.h"
#include "bgio.h"
#include <algorithm>
#include <cstring>
#include <fstream>
#include <sstream>
#include <sys/stat.h>
#include <cstdio>

namespace vs {

extern int gWinW, gWinH;
static const double NOONE = -4;

// ------------------------------------------------------------------ matematicas / cadenas
VS_FN(ceil) { return Value(std::ceil(a[0].num())); }
VS_FN(floor) { return Value(std::floor(a[0].num())); }
VS_FN(round) { double v = a[0].num(); double r = std::nearbyint(v); return Value(r); } // banker's como GMS
VS_FN(random) { return Value(g.random(a[0].num())); }
VS_FN(choose) { if (n <= 0) return Value(); return a[(int)g.random(n) % n]; }
VS_FN(point_direction) {
    double dx = a[2].num() - a[0].num(), dy = a[3].num() - a[1].num();
    if (dx == 0 && dy == 0) return Value(0.0);
    double d = std::atan2(-dy, dx) * 180.0 / M_PI; if (d < 0) d += 360; return Value(d);
}
VS_FN(point_distance) { double dx = a[2].num() - a[0].num(), dy = a[3].num() - a[1].num(); return Value(std::sqrt(dx * dx + dy * dy)); }
VS_FN(make_color_rgb) { return Value((double)((a[0].ival() & 255) | ((a[1].ival() & 255) << 8) | ((a[2].ival() & 255) << 16))); }

VS_FN(string) { return Value::str(a[0].toString()); }
VS_FN(string_length) { const std::string s = a[0].toString(); return Value((double)(gGms2 ? u8len(s) : (int)s.size())); }
VS_FN(string_copy) {
    std::string s = a[0].toString(); int idx = a[1].ival() - 1, cnt = a[2].ival();
    if (idx < 0) idx = 0;
    if (gGms2 && !u8ascii(s)) {
        if (idx >= u8len(s) || cnt <= 0) return Value::str("");
        size_t b = u8off(s, idx); size_t e = b + u8off(s.substr(b), cnt); return Value::str(s.substr(b, e - b));
    }
    if (idx >= (int)s.size() || cnt <= 0) return Value::str("");
    return Value::str(s.substr(idx, cnt));
}
VS_FN(string_repeat) { std::string s = a[0].toString(), r; int k = a[1].ival(); for (int i = 0; i < k; i++) r += s; return Value::str(r); }
VS_FN(string_replace) {
    std::string s = a[0].toString(), f = a[1].toString(), r = a[2].toString();
    if (f.empty()) return Value::str(s);
    size_t p = s.find(f); if (p != std::string::npos) s.replace(p, f.size(), r);
    return Value::str(s);
}

// ------------------------------------------------------------------ scripts
VS_FN(script_execute) { return g.runScript(a[0].ival(), c, a + 1, n - 1); }

// ------------------------------------------------------------------ instancias
VS_FN(instance_create) {
    Instance* i = g.createInstance(a[0].num(), a[1].num(), a[2].ival(), true);
    return Value(i ? (double)i->id : NOONE);
}
VS_FN(instance_destroy) {   // Studio 2: instance_destroy(id u objeto, con evento)
    if (n < 1) { g.destroyInstance(c.self); return Value(); }
    std::vector<Instance*> v; g.collectTargets(a[0].num(), c, v); bool ev = n < 2 || a[1].truthy(); for (Instance* i : v) g.destroyInstance(i, ev); return Value();
}
VS_FN(instance_exists) {
    int t = a[0].ival();
    if (t >= 100000) return Value(g.findInstance(t) ? 1.0 : 0.0);
    if (t == -1) return Value(c.self && c.self->alive ? 1.0 : 0.0);
    if (t == -2) return Value(c.other && c.other->alive ? 1.0 : 0.0);
    return Value(g.firstOf(t) ? 1.0 : 0.0);
}
VS_FN(instance_number) {
    int cnt = 0; g.eachTarget(a[0].num(), c, [&](Instance*) { cnt++; return false; }); return Value((double)cnt);
}
VS_FN(instance_nearest) {
    double best = 1e300; Instance* bi = nullptr; double x = a[0].num(), y = a[1].num();
    g.eachTarget(a[2].num(), c, [&](Instance* i) { double d = (i->x - x) * (i->x - x) + (i->y - y) * (i->y - y); if (d < best) { best = d; bi = i; } return false; });
    return Value(bi ? (double)bi->id : NOONE);
}
VS_FN(instance_position) {
    double px = a[0].num(), py = a[1].num(); int found = -1;
    g.eachTarget(a[2].num(), c, [&](Instance* i) { if (g.pointInInstance(i, px, py)) { found = i->id; return true; } return false; });
    return found >= 0 ? Value((double)found) : Value(NOONE);
}
// ---- rejilla espacial para consultas de colision contra objetos con muchas instancias: la misma que la fase de colisiones (runtime.cpp).
// Solo se rehace si se mueve alguna instancia de ese objeto. La de antes se rehacia con cualquier movimiento de la sala: en Sea Salt, el
// jugador empujando una pared (position_meeting contra ~100 muros tras cada pixel) costaba 3 ms por frame en la Vita.
extern uint64_t gGeomEpoch;
const void* placeGridGet(Game& g, int target); void placeGridQuery(const void* G, double l, double t, double r, double b, std::vector<int>& out);
namespace {
// recorre los destinos como eachTarget, usando la rejilla si el destino es un objeto con muchas instancias
template <class F> bool eachTargetNear(Game& g, double target, Ctx& c, double l, double t, double r, double b, F&& f) {
    int tg = (int)target;
    if (tg >= 0 && tg < 100000 && tg < (int)g.isA.size()) {
        if (const void* G = placeGridGet(g, tg)) {
            static std::vector<int> cand; placeGridQuery(G, l, t, r, b, cand);
            const auto& list = g.instancesOf(tg);
            for (int k : cand) { Instance* p = list[k]; if (p->alive && f(p)) return true; }
            return false;
        }
    }
    return g.eachTarget(target, c, f);
}
} // namespace

// pruebas (PC): VS_POSMSTAT=1 anota, cada 1000 frames, las llamadas de position_meeting por objetivo (tamano de la lista y si usa la rejilla)
static long gPosN[1024], gPosLista[1024], gPosHit[1024], gPosRej[1024];
static void posmDump(Game& g) {
    for (int k = 0; k < 1024; k++) if (gPosN[k]) { logf("[posm] f%d objetivo %s: %ld llamadas, lista %.1f, rejilla %.0f%%, choca %.0f%%%c", g.frame, k < (int)g.d.objects.size() ? g.d.objects[k].name.c_str() : "otro",
        gPosN[k], (double)gPosLista[k] / gPosN[k], 100.0 * gPosRej[k] / gPosN[k], 100.0 * gPosHit[k] / gPosN[k], 10); gPosN[k] = gPosLista[k] = gPosHit[k] = gPosRej[k] = 0; }
}
VS_FN(position_meeting) {
    double px = a[0].num(), py = a[1].num();
    static const bool st = std::getenv("VS_POSMSTAT") != nullptr;
    if (st) {
        int t = a[2].ival(), k = t >= 0 && t < (int)g.d.objects.size() && t < 1023 ? t : 1023; bool rej = t >= 0 && t < 100000 && t < (int)g.isA.size() && g.instancesOf(t).size() >= 32;
        bool hit = eachTargetNear(g, a[2].num(), c, px, py, px, py, [&](Instance* i) { return g.pointInInstance(i, px, py); });
        gPosN[k]++; gPosHit[k] += hit; gPosRej[k] += rej; if (k < 1023) gPosLista[k] += (long)g.instancesOf(t).size();
        static int lf = -1; if (g.frame % 1000 == 0 && lf != g.frame) { lf = g.frame; posmDump(g); }
        return Value(hit ? 1.0 : 0.0);
    }
    return Value(eachTargetNear(g, a[2].num(), c, px, py, px, py, [&](Instance* i) { return g.pointInInstance(i, px, py); }) ? 1.0 : 0.0);
}
VS_FN(collision_rectangle) {
    bool prec = a[5].truthy(), notme = a[6].truthy();
    double x1 = a[0].num(), y1 = a[1].num(), x2 = a[2].num(), y2 = a[3].num(); int found = -1;
    eachTargetNear(g, a[4].num(), c, x1, y1, x2, y2, [&](Instance* i) {
        if (notme && i == c.self) return false;
        if (g.rectInInstance(i, x1, y1, x2, y2, prec)) { found = i->id; return true; }
        return false;
    });
    return found >= 0 ? Value((double)found) : Value(NOONE);
}
static double rectDist(double l, double t, double r, double b, double l2, double t2, double r2, double b2) {
    double dx = std::max(0.0, std::max(l2 - r, l - r2)), dy = std::max(0.0, std::max(t2 - b, t - b2));
    return std::sqrt(dx * dx + dy * dy);
}
VS_FN(distance_to_object) {
    if (!c.self) return Value(0.0);
    static std::vector<Instance*> v; v.clear(); g.collectTargets(a[0].num(), c, v);
    double l, t, r, b; g.bbox(c.self, l, t, r, b);
    double best = 1000000;
    for (Instance* i : v) { if (i == c.self) continue; double l2, t2, r2, b2; g.bbox(i, l2, t2, r2, b2); best = std::min(best, rectDist(l, t, r, b, l2, t2, r2, b2)); }
    return Value(best);
}
VS_FN(distance_to_point) {
    if (!c.self) return Value(0.0);
    double l, t, r, b; g.bbox(c.self, l, t, r, b);
    return Value(rectDist(l, t, r, b, a[0].num(), a[1].num(), a[0].num(), a[1].num()));
}
VS_FN(move_towards_point) {   // GMS 1.4 F_MoveTowardsPoint -> Command_MoveTowards: SetHspeed(px - x), SetVspeed(py - y), SetSpeed(sp), en float
    if (!c.self) return Value();
    float px = (float)a[0].num(), py = (float)a[1].num(), sp = (float)a[2].num();
    c.self->setHspeed(px - (float)c.self->x); c.self->setVspeed(py - (float)c.self->y); c.self->setSpeed(sp);
    return Value();
}

// ---- Copiadas del ejecutable de Mac (GMS 1.4, F_LengthDirX/Y, F_DegToRad, F_MotionSet + CInstance::SetDirection/SetSpeed):
// todo en float con cosf/sinf; lengthdir se queda con la parte entera si la fraccion es < 1e-4 (modff); las velocidades h/v se
// redondean a entero si estan a menos de 1e-4 de el (lrint). Mismas constantes: 0.017453292f, 1e-4f.
static const float kDegRadF = 0.017453292f, kSnapF = 9.99999975e-05f;
static float snapFrac(float r) { float ip; float fr = std::modf(r, &ip); return std::fabs(fr) < kSnapF ? ip : r; }
VS_FN(lengthdir_x) { float len = (float)a[0].num(), dir = (float)a[1].num(); return Value((double)snapFrac(std::cos(dir * kDegRadF) * len)); }
VS_FN(lengthdir_y) { float len = (float)a[0].num(), dir = (float)a[1].num(); return Value((double)snapFrac(len * std::sin(dir * -kDegRadF))); }
VS_FN(degtorad) { return Value(a[0].num() * 0.017453293005625408); }
VS_FN(motion_set) { if (c.self) { c.self->setDirection((float)a[0].num()); c.self->setSpeed((float)a[1].num()); } return Value(); }

// ------------------------------------------------------------------ rooms / juego
VS_FN(room_goto) {
    g.pendingRoom = a[0].ival();
    if (g.curCode >= 0) logf("[room_goto] %d desde %s\n", g.pendingRoom, g.d.codes[g.curCode].name.c_str());
    return Value();
}
VS_FN(room_set_persistent) { g.roomPersistOverride[a[0].ival()] = a[1].truthy(); if (a[0].ival() == g.room) g.roomPersistent = a[1].truthy(); return Value(); }
VS_FN(room_set_view) {
    int r = a[0].ival(), v = a[1].ival();
    if (r < 0 || r >= (int)g.d.rooms.size() || v < 0 || v > 7) return Value();
    auto& rm = g.d.rooms[r];
    if ((int)rm.views.size() <= v) rm.views.resize(v + 1, RoomView{});
    RoomView& rv = rm.views[v];
    rv.enabled = a[2].truthy(); rv.vx = a[3].ival(); rv.vy = a[4].ival(); rv.vw = a[5].ival(); rv.vh = a[6].ival();
    rv.px = a[7].ival(); rv.py = a[8].ival(); rv.pw = a[9].ival(); rv.ph = a[10].ival();
    rv.bx = a[11].ival(); rv.by = a[12].ival(); rv.hs = a[13].ival(); rv.vs = a[14].ival(); rv.obj = a[15].ival();
    rm.flags |= 1;
    return Value();
}
VS_FN(game_end) { g.endRequested = true; return Value(); }
VS_FN(game_restart) { g.restartRequested = true; return Value(); }
VS_FN(os_is_paused) { return Value(0.0); }
VS_FN(display_reset) { return Value(); }
VS_FN(window_get_fullscreen) { return Value(1.0); }
VS_FN(window_set_fullscreen) { return Value(); }
VS_FN(window_get_width) { return Value((double)gWinW); }
VS_FN(window_get_height) { return Value((double)gWinH); }
extern bool gMomoDraw;
VS_FN(window_set_size) { if (gMomoDraw) return Value(); /* Momodora: la ventana es la pantalla (960x544) */ gWinW = std::max(1, a[0].ival()); gWinH = std::max(1, a[1].ival()); return Value(); }
VS_FN(window_set_caption) { return Value(); }
VS_FN(highscore_add) { return Value(); }
VS_FN(highscore_value) { return Value(0.0); }

// ------------------------------------------------------------------ tiles
// Indices de tiles: antes tile_get_* y tile_layer_find recorrian todos los tiles de la sala en cada llamada (~33 us
// en la Vita; el Alarm 0 de cada bloque hace 2 tile_layer_find y 12 tile_get_*). Se invalidan con gTileEpoch (cambio
// de sala, tile_add, cambios de region/escala/posicion) y comprobando tamano y direccion del vector.
uint64_t gTileEpoch = 1, gTileCapas = 1;   // gTileCapas: tiles nuevos o de otra sala (la profundidad de un tile no cambia)
namespace {
struct LayerGrid { double ox = 0, oy = 0; int gw = 0, gh = 0; std::vector<std::vector<int>> cells; std::vector<int> always; };
struct TileIndex {
    uint64_t epoch = 0; const Tile* data = nullptr; size_t n = 0;
    std::unordered_map<int, int> byId;
    std::unordered_map<int, LayerGrid> layers;   // se construyen al pedirlas
};
TileIndex gTI;
constexpr double kTileCell = 128;
void tileIndexCheck(Game& g) {
    if (gTI.epoch == gTileEpoch && gTI.data == g.tiles.data() && gTI.n == g.tiles.size()) return;
    gTI.epoch = gTileEpoch; gTI.data = g.tiles.data(); gTI.n = g.tiles.size();
    gTI.byId.clear(); gTI.layers.clear();
    for (size_t k = 0; k < g.tiles.size(); k++) gTI.byId.emplace(g.tiles[k].id, (int)k);   // emplace: gana el primero, como el recorrido lineal
}
bool tileHit(const Tile& t, int dep, double x, double y) {
    return t.depth == dep && x >= t.x && x < t.x + t.w * t.xscale && y >= t.y && y < t.y + t.h * t.yscale;
}
LayerGrid& layerGrid(Game& g, int dep) {
    auto it = gTI.layers.find(dep);
    if (it != gTI.layers.end()) return it->second;
    LayerGrid& L = gTI.layers[dep];
    double minx = 1e18, miny = 1e18, maxx = -1e18, maxy = -1e18;
    std::vector<int> ks;
    for (size_t k = 0; k < g.tiles.size(); k++) {
        const Tile& t = g.tiles[k];
        if (t.depth != dep) continue;
        double x1 = t.x + t.w * t.xscale, y1 = t.y + t.h * t.yscale;
        if (t.xscale <= 0 || t.yscale <= 0 || x1 - t.x > 8 * kTileCell || y1 - t.y > 8 * kTileCell) { L.always.push_back((int)k); continue; }
        ks.push_back((int)k);
        minx = std::min(minx, (double)t.x); miny = std::min(miny, (double)t.y); maxx = std::max(maxx, x1); maxy = std::max(maxy, y1);
    }
    if (ks.empty()) return L;
    L.ox = minx; L.oy = miny;
    L.gw = std::min(1024, (int)((maxx - minx) / kTileCell) + 1); L.gh = std::min(1024, (int)((maxy - miny) / kTileCell) + 1);
    L.cells.assign((size_t)L.gw * L.gh, {});
    for (int k : ks) {
        const Tile& t = g.tiles[k];
        int cx0 = (int)((t.x - L.ox) / kTileCell), cx1 = std::min(L.gw - 1, (int)((t.x + t.w * t.xscale - L.ox) / kTileCell));
        int cy0 = (int)((t.y - L.oy) / kTileCell), cy1 = std::min(L.gh - 1, (int)((t.y + t.h * t.yscale - L.oy) / kTileCell));
        for (int cy = cy0; cy <= cy1; cy++) for (int cx = cx0; cx <= cx1; cx++) L.cells[(size_t)cy * L.gw + cx].push_back(k);
    }
    return L;
}
} // namespace
static Tile* tileById(Game& g, int id) {
    tileIndexCheck(g);
    auto it = gTI.byId.find(id);
    if (it == gTI.byId.end()) return nullptr;
    Tile* t = &g.tiles[it->second];
    return t->id == id ? t : nullptr;
}
VS_FN(tile_add) {
    Tile t; t.id = g.nextTileId++; t.bg = a[0].ival(); t.sx = a[1].ival(); t.sy = a[2].ival(); t.w = a[3].ival(); t.h = a[4].ival();
    t.x = a[5].ival(); t.y = a[6].ival(); t.depth = a[7].ival();
    g.tiles.push_back(t); gTileEpoch++; gTileCapas++; return Value((double)t.id);
}
VS_FN(tile_exists) { return Value(tileById(g, a[0].ival()) ? 1.0 : 0.0); }
#define TILE_GET(fname, expr) VS_FN(fname) { Tile* t = tileById(g, a[0].ival()); return t ? Value((double)(expr)) : Value(-1.0); }
TILE_GET(tile_get_background, t->bg)
TILE_GET(tile_get_blend, t->blend)
TILE_GET(tile_get_height, t->h)
TILE_GET(tile_get_width, t->w)
TILE_GET(tile_get_left, t->sx)
TILE_GET(tile_get_top, t->sy)
TILE_GET(tile_get_xscale, t->xscale)
TILE_GET(tile_get_yscale, t->yscale)
TILE_GET(tile_get_y, t->y)
VS_FN(tile_set_blend) { if (Tile* t = tileById(g, a[0].ival())) t->blend = (uint32_t)a[1].num() & 0xFFFFFF; return Value(); }
VS_FN(tile_set_region) { if (Tile* t = tileById(g, a[0].ival())) { t->sx = a[1].ival(); t->sy = a[2].ival(); t->w = a[3].ival(); t->h = a[4].ival(); gTileEpoch++; } return Value(); }
VS_FN(tile_set_scale) { if (Tile* t = tileById(g, a[0].ival())) { t->xscale = a[1].num(); t->yscale = a[2].num(); gTileEpoch++; } return Value(); }
VS_FN(tile_layer_find) {
    int dep = a[0].ival(); double x = a[1].num(), y = a[2].num();
    tileIndexCheck(g);
    LayerGrid& L = layerGrid(g, dep);
    int best = -1;   // el primero en el orden del vector, como el recorrido lineal
    for (int k : L.always) if (tileHit(g.tiles[k], dep, x, y)) { best = k; break; }
    if (L.gw > 0) {
        int cx = (int)std::floor((x - L.ox) / kTileCell), cy = (int)std::floor((y - L.oy) / kTileCell);
        if (cx >= 0 && cy >= 0 && cx < L.gw && cy < L.gh)
            for (int k : L.cells[(size_t)cy * L.gw + cx]) { if (best >= 0 && k > best) break; if (tileHit(g.tiles[k], dep, x, y)) { best = k; break; } }
    }
    return best >= 0 ? Value((double)g.tiles[best].id) : Value(-1.0);
}
VS_FN(tile_layer_hide) { for (auto& t : g.tiles) if (t.depth == a[0].ival()) t.visible = false; gTileEpoch++; return Value(); }
VS_FN(tile_layer_show) { for (auto& t : g.tiles) if (t.depth == a[0].ival()) t.visible = true; gTileEpoch++; return Value(); }
VS_FN(tile_layer_shift) {   // 31 veces por frame (fondos con paralaje): los tiles de cada profundidad, apuntados una vez por sala
    static std::unordered_map<int, std::vector<int>> capas; static uint64_t ep = 0; static size_t nt = 0;
    if (ep != gTileCapas || nt != g.tiles.size()) { ep = gTileCapas; nt = g.tiles.size(); capas.clear(); for (size_t k = 0; k < nt; k++) capas[g.tiles[k].depth].push_back((int)k); }
    int dx = a[1].ival(), dy = a[2].ival(); if (!dx && !dy) return Value();
    auto it = capas.find(a[0].ival()); if (it == capas.end()) return Value();
    for (int k : it->second) { g.tiles[k].x += dx; g.tiles[k].y += dy; }
    gTileEpoch++; return Value();
}

// ------------------------------------------------------------------ sprites / backgrounds dinamicos
static std::string assetPath(Game& g, std::string f) {
    for (auto& ch : f) if (ch == '\\') ch = '/';
    return g.gameDir + "/" + f;
}
static std::unordered_map<std::string, std::pair<int, std::pair<int, int>>> gTexCache; // ruta -> handle,w,h

static int loadTexCached(Game& g, const std::string& path, int& w, int& h) {
    auto it = gTexCache.find(path);
    if (it != gTexCache.end()) { w = it->second.second.first; h = it->second.second.second; return it->second.first; }
    int hnd = gfx::loadDynamic(path, w, h);
    gTexCache[path] = {hnd, {w, h}};
    if (hnd == -1) return -1;
    (void)g;
    return hnd;
}

VS_FN(sprite_add) {
    std::string path = assetPath(g, a[0].toString());
    int frames = std::max(1, a[1].ival());
    RSprite s; s.name = a[0].toString();
    {   // tira mas ancha que el maximo de la GPU: un trozo de frames por textura (cacheado por ruta, como loadTexCached)
        struct Strip { std::vector<int> hnd, offs; int w, h, cw; };
        static std::unordered_map<std::string, Strip> strips;
        auto it = strips.find(path);
        if (it == strips.end()) {
            Strip st;
            if (!gfx::loadDynamicStrip(path, frames, st.hnd, st.offs, st.w, st.h, st.cw)) st.hnd.clear();   // vacio = no hace falta partirla
            it = strips.emplace(path, std::move(st)).first;
        }
        if (it != strips.end() && (int)it->second.hnd.size() == frames) {
            const Strip& st = it->second;
            s.w = st.w / frames; s.h = st.h; s.ox = a[4].ival(); s.oy = a[5].ival();
            s.bl = 0; s.bt = 0; s.br = s.w - 1; s.bb = s.h - 1; s.precise = false;
            for (int k = 0; k < frames; k++) {
                int tw, th; gfx::texSize(st.hnd[k], tw, th);
                SFrame f; f.tex = st.hnd[k]; f.texW = tw; f.texH = th; f.sx = st.offs[k]; f.sy = 0; f.sw = s.w; f.sh = s.h; f.tx = 0; f.ty = 0; f.bw = s.w; f.bh = s.h;
                s.frames.push_back(f);
            }
            g.sprites.push_back(std::move(s));
            return Value((double)(g.sprites.size() - 1));
        }
    }
    int w, h; int tex = loadTexCached(g, path, w, h);
    if (tex == -1) { g.warnOnce("sprite_add: falta " + path); return Value(-1.0); }
    s.w = w / frames; s.h = h; s.ox = a[4].ival(); s.oy = a[5].ival();
    s.bl = 0; s.bt = 0; s.br = s.w - 1; s.bb = s.h - 1; s.precise = false;
    for (int k = 0; k < frames; k++) {
        SFrame f; f.tex = tex; f.texW = w; f.texH = h; f.sx = k * s.w; f.sy = 0; f.sw = s.w; f.sh = s.h; f.tx = 0; f.ty = 0; f.bw = s.w; f.bh = s.h;
        s.frames.push_back(f);
    }
    g.sprites.push_back(std::move(s));
    return Value((double)(g.sprites.size() - 1));
}
VS_FN(sprite_assign) {
    int dst = a[0].ival(), src = a[1].ival();
    if (dst < 0 || src < 0 || dst >= (int)g.sprites.size() || src >= (int)g.sprites.size()) return Value();
    std::string name = g.sprites[dst].name;
    g.sprites[dst] = g.sprites[src]; g.sprites[dst].name = name;
    return Value();
}
VS_FN(sprite_delete) {
    int s = a[0].ival();
    if (s >= (int)g.d.sprites.size() && s < (int)g.sprites.size()) { if (g.sprites[s].name == "@superficie") for (auto& f : g.sprites[s].frames) gfx::surfaceFree(f.tex); g.sprites[s].valid = false; g.sprites[s].frames.clear(); }
    return Value();
}
VS_FN(sprite_collision_mask) {
    int s = a[0].ival(); if (s < 0 || s >= (int)g.sprites.size()) return Value();
    RSprite& r = g.sprites[s];
    int mode = a[2].ival();
    if (mode == 2) { r.bl = a[3].ival(); r.bt = a[4].ival(); r.br = a[5].ival(); r.bb = a[6].ival(); }
    else if (mode == 1) { r.bl = 0; r.bt = 0; r.br = r.w - 1; r.bb = r.h - 1; }
    r.kind = a[7].ival(); r.precise = r.kind == 0 && !r.masks.empty();
    return Value();
}
VS_FN(sprite_get_width) { int s = a[0].ival(); return Value(s >= 0 && s < (int)g.sprites.size() ? (double)g.sprites[s].w : 0.0); }
VS_FN(sprite_get_height) { int s = a[0].ival(); return Value(s >= 0 && s < (int)g.sprites.size() ? (double)g.sprites[s].h : 0.0); }
VS_FN(sprite_get_xoffset) { int s = a[0].ival(); return Value(s >= 0 && s < (int)g.sprites.size() ? (double)g.sprites[s].ox : 0.0); }
VS_FN(sprite_get_yoffset) { int s = a[0].ival(); return Value(s >= 0 && s < (int)g.sprites.size() ? (double)g.sprites[s].oy : 0.0); }

static bool loadBg(Game& g, const std::string& file, RBackground& b) {
    std::string path = assetPath(g, file);
    int w, h; int tex = loadTexCached(g, path, w, h);
    if (tex == -1) { g.warnOnce("background_add: falta " + path); return false; }
    b.name = file; b.w = w; b.h = h; b.valid = true;
    b.f = SFrame{}; b.f.tex = tex; b.f.texW = w; b.f.texH = h; b.f.sw = w; b.f.sh = h; b.f.bw = w; b.f.bh = h;
    return true;
}
VS_FN(background_add) {
    RBackground b; if (!loadBg(g, a[0].toString(), b)) return Value(-1.0);
    g.backgrounds.push_back(b); return Value((double)(g.backgrounds.size() - 1));
}
VS_FN(background_assign) {
    int dst = a[0].ival(), src = a[1].ival();
    if (dst < 0 || src < 0 || dst >= (int)g.backgrounds.size() || src >= (int)g.backgrounds.size()) return Value();
    std::string name = g.backgrounds[dst].name; g.backgrounds[dst] = g.backgrounds[src]; g.backgrounds[dst].name = name;
    return Value();
}
VS_FN(background_delete) {
    int b = a[0].ival(); if (b >= (int)g.d.backgrounds.size() && b < (int)g.backgrounds.size()) g.backgrounds[b].valid = false;
    return Value();
}
VS_FN(background_replace) {
    int b = a[0].ival(); if (b < 0 || b >= (int)g.backgrounds.size()) return Value();
    RBackground nb; if (loadBg(g, a[1].toString(), nb)) { nb.name = g.backgrounds[b].name; g.backgrounds[b] = nb; }
    return Value();
}

// ------------------------------------------------------------------ archivos / ini
std::string Game::savePath(const std::string& name) const {
    std::string n = name; for (auto& ch : n) if (ch == '\\') ch = '/';
    return saveDir + "/" + n;
}
static bool fileExists(const std::string& p) { struct stat st; return stat(p.c_str(), &st) == 0; }

// Los archivos de guardado pasan por bgio (vista en memoria + escritura a disco en segundo plano).
VS_FN(file_exists) {
    std::string f = a[0].toString();
    if (bgio::exists(g.savePath(f))) return Value(1.0);
    // los recursos del juego no cambian mientras se juega: se consulta el disco una vez por nombre (el menu principal pregunta
    // por las partidas en cada frame y en la Vita cada consulta al disco costaba 5-7 ms)
    static std::unordered_map<std::string, bool> assetCache;
    auto it = assetCache.find(f);
    if (it == assetCache.end()) it = assetCache.emplace(f, fileExists(assetPath(g, f))).first;
    return Value(it->second ? 1.0 : 0.0);
}
VS_FN(file_delete) { return Value(bgio::remove(g.savePath(a[0].toString())) ? 1.0 : 0.0); }
void (*gRenameHook)(Game&, const std::string&, const std::string&) = nullptr;   // bossrush.cpp: graba el estado de cada jefe
VS_FN(file_rename) {
    std::string from = a[0].toString(), to = a[1].toString();
    bool ok = bgio::rename(g.savePath(from), g.savePath(to));
    if (ok && gRenameHook) gRenameHook(g, from, to);
    return Value(ok ? 1.0 : 0.0);
}

static std::string trim(const std::string& s) {
    size_t a = s.find_first_not_of(" \t\r\n"), b = s.find_last_not_of(" \t\r\n");
    return a == std::string::npos ? "" : s.substr(a, b - a + 1);
}
static void iniFlush(Game& g) {
    if (!g.iniOpen || !g.iniDirty) return;
    std::string o; o.reserve(64 * 1024);
    for (auto& [sec, kv] : g.ini) {
        o += "["; o += sec; o += "]\r\n";
        for (auto& [k, v] : kv) { o += k; o += "=\""; o += v; o += "\"\r\n"; }
        o += "\r\n";
    }
    bgio::write(g.iniPath, std::move(o));
    g.iniDirty = false;
}
VS_FN(ini_open) {
    iniFlush(g);
    g.ini.clear(); g.iniPath = g.savePath(a[0].toString()); g.iniOpen = true; g.iniDirty = false;
    std::string text; bgio::read(g.iniPath, text);
    std::istringstream f(text);
    std::string line, sec;
    while (std::getline(f, line)) {
        line = trim(line);
        if (line.empty() || line[0] == ';') continue;
        if (line[0] == '[') { size_t e = line.find(']'); sec = line.substr(1, e == std::string::npos ? std::string::npos : e - 1); continue; }
        size_t eq = line.find('=');
        if (eq == std::string::npos) continue;
        std::string k = trim(line.substr(0, eq)), v = trim(line.substr(eq + 1));
        if (v.size() >= 2 && v.front() == '"' && v.back() == '"') v = v.substr(1, v.size() - 2);
        g.ini[sec][k] = v;
    }
    return Value();
}
VS_FN(ini_close) { iniFlush(g); g.iniOpen = false; g.ini.clear(); return Value::str(""); }
static const std::string* iniGet(Game& g, const Value& s, const Value& k) {
    auto it = g.ini.find(s.toString()); if (it == g.ini.end()) return nullptr;
    auto jt = it->second.find(k.toString()); if (jt == it->second.end()) return nullptr;
    return &jt->second;
}
VS_FN(ini_read_real) { const std::string* v = iniGet(g, a[0], a[1]); return v ? Value(std::atof(v->c_str())) : a[2]; }
void langTranslateRead(std::string& s);   // lang.cpp: textos guardados en la partida, al idioma activo
VS_FN(ini_read_string) { const std::string* v = iniGet(g, a[0], a[1]); std::string r = v ? *v : a[2].toString(); langTranslateRead(r); return Value::str(r); }
VS_FN(ini_write_real) {
    char b[64]; std::snprintf(b, sizeof b, "%.6f", a[2].num());
    g.ini[a[0].toString()][a[1].toString()] = b; g.iniDirty = true; return Value();
}
VS_FN(ini_write_string) { g.ini[a[0].toString()][a[1].toString()] = a[2].toString(); g.iniDirty = true; return Value(); }

// ------------------------------------------------------------------ teclado
static int key(const Value& v) { int k = v.ival(); return k < 0 ? 0 : (k > 255 ? 255 : k); }
VS_FN(keyboard_check) { return Value(g.in.down[key(a[0])] ? 1.0 : 0.0); }
VS_FN(keyboard_check_pressed) { return Value(g.in.pressed[key(a[0])] ? 1.0 : 0.0); }
VS_FN(keyboard_check_released) { return Value(g.in.released[key(a[0])] ? 1.0 : 0.0); }
VS_FN(keyboard_key_press) {
    int k = key(a[0]);
    if (!g.in.down[k]) { g.in.pressed[k] = true; g.in.lastKey = k; }
    g.in.virt[k] = true; g.in.down[k] = true;
    return Value();
}
VS_FN(keyboard_key_release) {
    int k = key(a[0]);
    if (g.in.down[k] && !g.in.phys[k]) g.in.released[k] = true;
    g.in.virt[k] = false; if (!g.in.phys[k]) g.in.down[k] = false;
    return Value();
}

// ------------------------------------------------------------------ mando (slot 0)
static int gpBtn(const Value& v) { int b = v.ival() - 32769; return (b >= 0 && b < 16) ? b : -1; }
VS_FN(gamepad_get_device_count) { return Value(4.0); }
VS_FN(gamepad_is_connected) { return Value(a[0].ival() == 0 && g.in.gpConnected ? 1.0 : 0.0); }
VS_FN(gamepad_button_check) { int b = gpBtn(a[1]); return Value(a[0].ival() == 0 && b >= 0 && g.in.gpBtn[b] ? 1.0 : 0.0); }
VS_FN(gamepad_button_value) { int b = gpBtn(a[1]); return Value(a[0].ival() == 0 && b >= 0 && g.in.gpBtn[b] ? 1.0 : 0.0); }
VS_FN(gamepad_axis_value) {
    int ax = a[1].ival() - 32785; if (a[0].ival() != 0 || ax < 0 || ax > 3) return Value(0.0);
    return Value((double)g.in.gpAxis[ax]);
}
VS_FN(gamepad_get_button_threshold) { return Value((double)g.in.gpThreshold); }
VS_FN(gamepad_set_button_threshold) { g.in.gpThreshold = (float)a[1].num(); return Value(); }
VS_FN(joystick_exists) { return Value(0.0); }
VS_FN(joystick_check_button) { return Value(0.0); }
VS_FN(joystick_pov) { return Value(-1.0); }
VS_FN(joystick_xpos) { return Value(0.0); }
VS_FN(joystick_ypos) { return Value(0.0); }

// ------------------------------------------------------------------ ds / json
VS_FN(ds_list_destroy) { int i = a[0].ival(); if (i >= 0 && i < (int)g.dsLists.size()) g.dsLists[i].reset(); return Value(); }
VS_FN(ds_list_size) { int i = a[0].ival(); return Value(i >= 0 && i < (int)g.dsLists.size() && g.dsLists[i] ? (double)g.dsLists[i]->size() : 0.0); }
VS_FN(ds_list_find_value) {
    int i = a[0].ival(), k = a[1].ival();
    if (i < 0 || i >= (int)g.dsLists.size() || !g.dsLists[i] || k < 0 || k >= (int)g.dsLists[i]->size()) return Value::undef();
    return (*g.dsLists[i])[k];
}
VS_FN(ds_map_destroy) { int i = a[0].ival(); if (i >= 0 && i < (int)g.dsMaps.size()) g.dsMaps[i].reset(); return Value(); }
VS_FN(ds_map_exists) {
    int i = a[0].ival(); if (i < 0 || i >= (int)g.dsMaps.size() || !g.dsMaps[i]) return Value(0.0);
    return Value(g.dsMaps[i]->count(a[1].toString()) ? 1.0 : 0.0);
}
VS_FN(ds_map_find_value) {
    int i = a[0].ival(); if (i < 0 || i >= (int)g.dsMaps.size() || !g.dsMaps[i]) return Value::undef();
    auto it = g.dsMaps[i]->find(a[1].toString()); return it == g.dsMaps[i]->end() ? Value::undef() : it->second;
}
// json_decode: implementacion completa en fn_momo.cpp (Momodora guarda las partidas en JSON)

// ------------------------------------------------------------------ Steam (sin Steam en Vita)
VS_FN(steam_is_cloud_enabled_for_account) { return Value(0.0); }
VS_FN(steam_is_cloud_enabled_for_app) { return Value(0.0); }
VS_FN(steam_is_screenshot_requested) { return Value(0.0); }
VS_FN(steam_get_quota_total) { return Value(0.0); }
VS_FN(steam_file_persisted) { return Value(0.0); }
VS_FN(steam_file_share) { return Value(-1.0); }
VS_FN(steam_file_write_file) { return Value(0.0); }
VS_FN(steam_send_screenshot) { return Value(); }
VS_FN(steam_upload_score) { return Value(-1.0); }
VS_FN(steam_download_scores) { return Value(-1.0); }
VS_FN(steam_download_friends_scores) { return Value(-1.0); }

} // namespace vs
