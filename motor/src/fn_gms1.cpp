// Funciones integradas de GMS 1.x que usa este juego y que el motor no tenia.
#include "runtime.h"
#include "gfx.h"
#include "audio.h"
#include <algorithm>
#include <cmath>
#include <cstdlib>
namespace vs {
extern uint64_t gGeomEpoch; void geomTouchObj(int obj);
int gGuiW = 0, gGuiH = 0;   // display_set_gui_size (0 = ventana)
static const double NOONE = -4;
static inline uint32_t col(const Value& v) { return (uint32_t)v.num() & 0xFFFFFF; }
#define ALIAS(nuevo, viejo) VS_FN(nuevo) { static BuiltinFn f = builtinRegistry()[#viejo]; return f ? f(g, c, a, n) : Value(); }
ALIAS(draw_set_color, draw_set_colour)
ALIAS(make_colour_rgb, make_color_rgb)
ALIAS(draw_rectangle_colour, draw_rectangle_color)

VS_FN(sqrt) { return Value(std::sqrt(std::max(0.0, a[0].num()))); }
VS_FN(median) { std::vector<double> v; for (int i = 0; i < n; i++) v.push_back(a[i].num()); if (v.empty()) return Value(0.0); std::sort(v.begin(), v.end()); return Value(v[(v.size() - 1) / 2 + (v.size() % 2 == 0 ? 0 : 0)]); }
VS_FN(angle_difference) { double d = std::fmod(a[0].num() - a[1].num(), 360.0); if (d > 180) d -= 360; if (d < -180) d += 360; return Value(d); }
VS_FN(string_format) {
    int dec = std::clamp(a[2].ival(), 0, 15), tot = std::clamp(a[1].ival(), 0, 30); char b[400];
    std::snprintf(b, sizeof b, "%*.*f", tot + (dec ? dec + 1 : 0), dec, a[0].num()); return Value::str(b);
}
VS_FN(motion_add) {
    if (!c.self) return Value(); double r = a[0].num() * M_PI / 180;
    c.self->hspeed = Instance::snapI((float)(c.self->hspeed + std::cos(r) * a[1].num())); c.self->vspeed = Instance::snapI((float)(c.self->vspeed - std::sin(r) * a[1].num()));
    c.self->setHV(); return Value();
}
VS_FN(object_exists) { int o = a[0].ival(); return Value(o >= 0 && o < (int)g.d.objects.size() ? 1.0 : 0.0); }
VS_FN(instance_find) {
    if (int t = a[0].ival(), k = a[1].ival(); t >= 0 && t < (int)g.isA.size()) {   // sin copiar la lista
        // los bucles piden 0, 1, 2...: se sigue desde la anterior si la lista es la misma y no ha muerto nadie
        extern uint64_t gMuertes; extern long gByObjRebuilds; const auto& li = g.instancesOf(t); static int ut = -1, uk = 0; static size_t up = 0, un = 0; static const void* ud = nullptr; static uint64_t um = 0; static long ur = 0;
        if (k < 0) return Value(NOONE);
        size_t q = 0; int v = 0; if (ut == t && k > uk && ud == li.data() && un == li.size() && um == gMuertes && ur == gByObjRebuilds) { q = up + 1; v = uk + 1; }
        for (; q < li.size(); q++) if (li[q]->alive && v++ == k) { ut = t; uk = k; up = q; ud = li.data(); un = li.size(); um = gMuertes; ur = gByObjRebuilds; return Value((double)li[q]->id); }
        return Value(NOONE);
    }
    std::vector<Instance*> v; g.collectTargets(a[0].num(), c, v); int k = a[1].ival(); return Value(k >= 0 && k < (int)v.size() ? (double)v[k]->id : NOONE); }
extern bool gByObjBajas; const std::vector<Instance*>& instanciasConBajas(const Game& g, int obj);   // runtime.cpp
VS_FN(instance_deactivate_object) {
    int t = a[0].ival(); if (t == -1 && c.self) t = c.self->id;
    if (t >= 0 && t < (int)g.isA.size()) {
        bool hay = false;
        for (Instance* p : instanciasConBajas(g, t)) if (p->active) { p->active = false; geomTouchObj(p->obj); hay = true; }
        if (hay) { gByObjBajas = true; gGeomEpoch++; }
        return Value();
    }
    for (auto& p : g.insts) if (t == -3 || (t >= 100000 && p->id == t) || (t >= 0 && t < (int)g.isA.size() && p->obj >= 0 && g.isA[p->obj][t])) if (p->active) { p->active = false; geomTouchObj(p->obj); }
    g.byObjDirty = true; gGeomEpoch++; return Value();
}
VS_FN(instance_activate_region) {
    double l = a[0].num(), t = a[1].num(), r = l + a[2].num(), b = t + a[3].num(); bool in = a[4].truthy(), cambio = false;
    for (auto& p : g.insts) if (p->alive && !p->active) {
        double l2 = p->x, t2 = p->y, r2 = p->x, b2 = p->y; if (g.maskOf(p.get()) >= 0) g.bbox(p.get(), l2, t2, r2, b2);
        if ((r2 >= l && l2 <= r && b2 >= t && t2 <= b) == in) { p->active = true; cambio = true; geomTouchObj(p->obj); }
    }
    if (cambio) { g.byObjDirty = true; gGeomEpoch++; }
    return Value();
}
VS_FN(collision_circle) {   // caja contra circulo; con "prec" ademas la mascara en el cuadrado que rodea al circulo
    double x = a[0].num(), y = a[1].num(), r = a[2].num(); bool prec = a[4].truthy(), notme = a[5].truthy(); int found = -1;
    g.eachTarget(a[3].num(), c, [&](Instance* i) {
        if ((notme && i == c.self) || g.maskOf(i) < 0) return false;
        double l, t, rr, b; g.bbox(i, l, t, rr, b);
        double dx = std::max({l - x, x - rr, 0.0}), dy = std::max({t - y, y - b, 0.0});
        if (dx * dx + dy * dy > r * r) return false;
        if (prec && !g.rectInInstance(i, x - r, y - r, x + r, y + r, true)) return false;
        found = i->id; return true;
    });
    return Value(found >= 0 ? (double)found : NOONE);
}
const void* placeGridGet(Game& g, int target); void placeGridQuery(const void* G, double l, double t, double r, double b, std::vector<int>& out);   // runtime.cpp
void pasoIni(Game& g, const Instance* s); int pasoMas(Game& g, const Instance* i); bool pasoChoca(Game& g, const Instance* s, double l, double t, double r, double b, int k, const Instance* i); bool pasoDirecto(int k);   // runtime.cpp
struct PasoUlt { int id = -1; double gx = 0, gy = 0, obj = 0; }; PasoUlt gPasoUlt;   // ultimo paso pedido (atajos.cpp)
static Value paso(Game& g, Ctx& c, double gx, double gy, double st, double obj, bool soloSolidos) {
    Instance* s = c.self; if (!s) return Value(0.0);
    static BuiltinFn pm = builtinRegistry()["place_meeting"], pf = builtinRegistry()["place_free"];
    gPasoUlt.id = s->id; gPasoUlt.gx = gx; gPasoUlt.gy = gy; gPasoUlt.obj = obj;
    double dx = gx - s->x, dy = gy - s->y, dist = std::sqrt(dx * dx + dy * dy);
    // Los obstaculos que puede tocar en este paso se apuntan una vez (su caja contra la de la instancia mas 3 pasos por cada lado) y las
    // hasta 74 pruebas miran solo esos: mismo resultado. VS_PASOLENTO: como antes
    static const bool lento = std::getenv("VS_PASOLENTO") != nullptr; struct Ob { double l, t, r, b; Instance* i; bool fino; int k; }; static std::vector<Ob> cerca; const bool rap = !lento && !soloSolidos && g.maskOf(s) >= 0;
    auto fina = [&](Instance* i) { const RSprite& q = g.sprites[g.maskOf(i)]; return q.precise && !q.masks.empty(); }; const bool sf = rap && fina(s);
    if (rap) {
        pasoIni(g, s); cerca.clear(); double l, t, r, b, m = std::fabs(st) * 3 + 2; g.bbox(s, l, t, r, b); l -= m; t -= m; r += m; b += m;
        const float cx = (float)((l + r) / 2), cy = (float)((t + b) / 2), hw = (float)((r - l) / 2) + 3, hh = (float)((b - t) / 2) + 3;   // descarte por distancia, sin leer la caja guardada (en la Vita, memoria lejana)
        auto lejos = [&](const Instance* i) { const int m = g.maskOf(i); if (m < 0 || m >= (int)g.sprites.size()) return m < 0; const float R = g.sprites[m].ext * std::max(std::fabs(i->xscale), std::fabs(i->yscale)); return std::fabs(i->x - cx) > R + hw || std::fabs(i->y - cy) > R + hh; };
        auto mira = [&](Instance* i) { if (i != s && !lejos(i) && i->alive && i->active && g.maskOf(i) >= 0) { double l2, t2, r2, b2; g.bbox(i, l2, t2, r2, b2); if (l2 <= r && r2 >= l && t2 <= b && b2 >= t) cerca.push_back({l2, t2, r2, b2, i, sf || fina(i), -1}); } return false; };
        const void* G = obj >= 0 && obj < (double)g.d.objects.size() && g.instancesOf((int)obj).size() >= 400 ? placeGridGet(g, (int)obj) : nullptr; static std::vector<int> cand;   // paredes: rejilla por zonas
        if (G) { placeGridQuery(G, l, t, r, b, cand); const auto& li = g.instancesOf((int)obj); for (int k : cand) mira(li[k]); } else g.eachTarget(obj, c, mira);
    }
    // Atajo: sin giro y con escala 1 o -1, la caja (redondeada) y la mascara de la instancia caen en los mismos pixeles en todo el cuadrado
    // de medio pixel donde esta, asi que la respuesta se apunta por cuadrado. Las criaturas apretadas prueban 37 direcciones a 1-2 pixeles.
    struct Cua { int x, y; unsigned gen; bool choca; }; static Cua cua[1024]; static unsigned gen = 0; gen++; constexpr double kEps = 0.008;   // error de la direccion aproximada, en medios pixeles
    const bool medios = rap && !cerca.empty() && s->angle == 0 && std::fabs(s->xscale) == 1 && std::fabs(s->yscale) == 1 && std::fabs(s->x) < 1e4f && std::fabs(s->y) < 1e4f && std::fabs(st) < 100;
    auto cuadro = [&](double x, double y, double eps, int& hx, int& hy) -> Cua* {   // nullptr: en un borde (o a menos de eps)
        const double X = x * 2 + 1048576, Y = y * 2 + 1048576; hx = (int)X; hy = (int)Y; const double fx = X - hx, fy = Y - hy;
        return fx <= eps || fx >= 1 - eps || fy <= eps || fy >= 1 - eps ? nullptr : &cua[(hx & 31) << 5 | (hy & 31)];
    };
    auto seguro = [&](double x, double y) { int hx, hy; const Cua* q = cuadro(x, y, kEps, hx, hy); return q && q->gen == gen && q->x == hx && q->y == hy && q->choca; };   // choca sin duda
    auto libre = [&](double x, double y) {
        if (rap) {
            if (cerca.empty()) return true;
            const float fx = (float)x, fy = (float)y; int hx = 0, hy = 0; Cua* q = medios && std::fabs(fx) < 2e4f && std::fabs(fy) < 2e4f ? cuadro(fx, fy, 0, hx, hy) : nullptr;
            if (q && q->gen == gen && q->x == hx && q->y == hy) return !q->choca;
            float ox = s->x, oy = s->y; s->x = fx; s->y = fy; s->bbc.m = -2; bool hit = false, apunta = q != nullptr;
            double l, t, r, b; g.bbox(s, l, t, r, b);
            for (size_t k = 0; k < cerca.size(); k++) {
                Ob& o = cerca[k]; if (!(l <= o.r && o.l <= r && t <= o.b && o.t <= b)) continue;
                if (o.fino) { if (o.k < 0) o.k = pasoMas(g, o.i); if (!pasoDirecto(o.k)) apunta = false; if (!pasoChoca(g, s, l, t, r, b, o.k, o.i)) continue; }
                hit = true; if (k) std::swap(cerca[k], cerca[k / 2]); break;
            }
            if (apunta) *q = {hx, hy, gen, hit};
            s->x = ox; s->y = oy; s->bbc.m = -2; return !hit;
        }
        Value v[3] = {Value(x), Value(y), Value(obj)}; if (soloSolidos) return !pf || pf(g, c, v, 2).truthy(); return !pm(g, c, v, 3).truthy(); };
    auto mover = [&](double x, double y) { s->x = (float)x; s->y = (float)y; gGeomEpoch++; geomTouchObj(s->obj); };
    if (dist == 0) return Value(1.0);
    double dir = std::atan2(-dy, dx) * 180 / M_PI;
    if (dist <= st) { if (libre(gx, gy)) { mover(gx, gy); s->direction = (float)(dir < 0 ? dir + 360 : dir); return Value(1.0); } return Value(0.0); }
    static double tc[19], ts[19]; if (tc[0] == 0) for (int k = 0; k <= 18; k++) { tc[k] = std::cos(k * M_PI / 18); ts[k] = std::sin(k * M_PI / 18); }
    const double c0 = dx / dist, s0 = -dy / dist;
    extern bool gRecortes; const int kMax = gRecortes && rap ? 9 : 18;   // recorte: solo hasta 90 grados a cada lado
    for (int k = 0; k <= kMax; k++) for (int sg = 1; sg >= -1; sg -= 2) {   // direccion a la meta y, si choca, giros de 10 grados
        if (medios && k) { const double ax = (c0 * tc[k] - sg * s0 * ts[k]) * st, ay = -(s0 * tc[k] + sg * c0 * ts[k]) * st; if (seguro(s->x + ax, s->y + ay) || seguro(s->x + ax * 3, s->y + ay * 3)) continue; }
        double d = dir + sg * k * 10, r = d * M_PI / 180, cx = std::cos(r), sy = -std::sin(r);
        if (libre(s->x + cx * st, s->y + sy * st) && libre(s->x + cx * st * 3, s->y + sy * st * 3)) { mover(s->x + cx * st, s->y + sy * st); d = std::fmod(d + 720, 360); s->direction = (float)d; return Value(0.0); }
        if (!k) break;
    }
    return Value(0.0);
}
bool mpPaso(Game& g, Ctx& c, double gx, double gy, double st, double obj) { return paso(g, c, gx, gy, st, obj, false).truthy(); }
bool pasoLibre(Game& g, Instance* s, double x, double y, double obj) {   // una sola prueba: place_meeting en (x, y)
    static BuiltinFn pm = builtinRegistry()["place_meeting"]; Ctx c{s, s}; Value v[3] = {Value(x), Value(y), Value(obj)}; return !pm(g, c, v, 3).truthy();
}
VS_FN(mp_potential_step) { return paso(g, c, a[0].num(), a[1].num(), a[2].num(), -3, !a[3].truthy()); }
VS_FN(mp_potential_step_object) { return paso(g, c, a[0].num(), a[1].num(), a[2].num(), a[3].num(), false); }
VS_FN(path_reverse) {   // cambia el path para todos, como en GameMaker
    int k = a[0].ival(); if (k < 0 || k >= (int)g.paths.size()) return Value();
    auto& p = g.paths[k]; for (auto* v : {&p.px, &p.py, &p.ps, &p.x, &p.y, &p.s, &p.l}) std::reverse(v->begin(), v->end());
    for (float& l : p.l) l = p.len - l;
    return Value();
}
VS_FN(effect_create_above) { g.warnOnce("effect_create_above sin efecto"); return Value(); }
VS_FN(ini_section_delete) { if (g.ini.erase(a[0].toString())) g.iniDirty = true; return Value(); }

// ---- dibujo
VS_FN(display_set_gui_size) { gGuiW = a[0].ival(); gGuiH = a[1].ival(); return Value(); }
VS_FN(draw_set_alpha_test) { return Value(); }
VS_FN(draw_set_alpha_test_ref_value) { return Value(); }
VS_FN(draw_line_width_colour) { gfx::line((float)a[0].num(), (float)a[1].num(), (float)a[2].num(), (float)a[3].num(), col(a[5]), col(a[6]), (float)g.drawAlpha, (float)a[4].num()); return Value(); }
VS_FN(draw_text_transformed) { uint32_t k = g.drawColour; g.drawText(a[0].num(), a[1].num(), a[2].toString(), a[3].num(), a[4].num(), a[5].num(), k, k, k, k, g.drawAlpha, -1, -1); return Value(); }
VS_FN(draw_text_ext_transformed) { uint32_t k = g.drawColour; g.drawText(a[0].num(), a[1].num(), a[2].toString(), a[5].num(), a[6].num(), a[7].num(), k, k, k, k, g.drawAlpha, a[3].num(), a[4].num()); return Value(); }
static void caja(Game& g, double x1, double y1, double x2, double y2, uint32_t k) {
    float xy[8] = {(float)x1, (float)y1, (float)x2 + 1, (float)y1, (float)x2 + 1, (float)y2 + 1, (float)x1, (float)y2 + 1}, uv[8] = {}; uint32_t cc[4] = {k, k, k, k}; gfx::quad(-1, xy, uv, cc, (float)g.drawAlpha);
}
VS_FN(draw_healthbar) {
    double x1 = a[0].num(), y1 = a[1].num(), x2 = a[2].num(), y2 = a[3].num(), f = std::clamp(a[4].num() / 100, 0.0, 1.0); int dir = a[8].ival();
    if (a[9].truthy()) caja(g, x1, y1, x2, y2, col(a[5]));
    uint32_t m = col(a[6]), M = col(a[7]), k = 0; for (int s = 0; s < 24; s += 8) k |= (uint32_t)std::lround(((m >> s) & 255) * (1 - f) + ((M >> s) & 255) * f) << s;
    double l = x1, t = y1, r = x2, b = y2;
    if (dir == 0) r = x1 + (x2 - x1) * f; else if (dir == 1) l = x2 - (x2 - x1) * f; else if (dir == 2) b = y1 + (y2 - y1) * f; else t = y2 - (y2 - y1) * f;
    if (f > 0) caja(g, l, t, r, b, k);
    return Value();
}

// ---- raton (no hay) y mando
VS_FN(mouse_check_button) { return Value(0.0); }
VS_FN(mouse_check_button_released) { return Value(0.0); }
VS_FN(mouse_clear) { return Value(); }
VS_FN(mouse_wheel_down) { return Value(0.0); }
VS_FN(mouse_wheel_up) { return Value(0.0); }
VS_FN(gamepad_set_axis_deadzone) { g.in.gpThreshold = (float)a[1].num(); return Value(); }

// ---- audio
static const int kInstBase = 400000;   // como fn_audio.cpp
VS_FN(audio_master_gain) { audio::setMasterGain((float)a[0].num()); return Value(); }
VS_FN(audio_pause_sound) { int i = a[0].ival(); audio::pause(i >= kInstBase ? i - kInstBase : -1, i, true); return Value(); }
VS_FN(audio_resume_sound) { int i = a[0].ival(); audio::pause(i >= kInstBase ? i - kInstBase : -1, i, false); return Value(); }
VS_FN(audio_is_paused) { int i = a[0].ival(); return Value(audio::paused(i >= kInstBase ? i - kInstBase : -1, i) ? 1.0 : 0.0); }
VS_FN(audio_emitter_free) { return Value(); }
VS_FN(audio_emitter_exists) { return Value(a[0].num() >= 0 ? 1.0 : 0.0); }

// Prueba: save/guion.txt, mando programado. Lineas "FRAME DURACION b BOTON" (0 X, 1 O, 2 cuadrado, 3 triangulo, 4 L1, 5 R1, 6 L, 7 R, 9 START)
// o "FRAME DURACION e EJE VALOR" (0-1 izquierdo, 2-3 derecho; -1 a 1). "info N" anota el submarino cada N frames.
void guionMando(Game& g, const std::string& dir) {
    struct Ev { int f, d; char t; int k; float v; }; static std::vector<Ev> ev; static int info = 0; static bool leido = false;
    if (!leido) {
        leido = true;
        if (FILE* f = std::fopen((dir + "/guion.txt").c_str(), "r")) {
            char l[128];
            while (std::fgets(l, sizeof l, f)) { Ev e{0, 0, 0, 0, 0}; if (std::sscanf(l, "info %d", &info) == 1) continue; if (std::sscanf(l, "%d %d %c %d %f", &e.f, &e.d, &e.t, &e.k, &e.v) >= 4) ev.push_back(e); }
            std::fclose(f); logf("[guion] %d ordenes de mando\n", (int)ev.size());
        }
    }
    if (ev.empty() && !info) return;
    static bool puesto[32] = {}; static bool eje[4] = {};
    for (int k = 0; k < 32; k++) if (puesto[k]) { puesto[k] = false; g.in.gpBtn[k] = false; }
    for (int k = 0; k < 4; k++) if (eje[k]) { eje[k] = false; g.in.gpAxis[k] = 0; }
    g.in.gpConnected = true;
    for (auto& e : ev) if (g.frame >= e.f && g.frame < e.f + e.d) {
        if (e.t == 'b' && e.k >= 0 && e.k < 32) g.in.gpBtn[e.k] = puesto[e.k] = true;
        else if (e.t == 'e' && e.k >= 0 && e.k < 4) { g.in.gpAxis[e.k] = e.v; eje[e.k] = true; }
    }
    if (info && g.frame % info == 0)
        for (size_t o = 0; o < g.d.objects.size(); o++) if (g.d.objects[o].name == "obj_player")
            for (Instance* in : g.instancesOf((int)o)) logf("[guion] f%d %s submarino %.1f,%.1f\n", g.frame, g.d.rooms[g.room].name.c_str(), (double)in->x, (double)in->y);
}
} // namespace vs
