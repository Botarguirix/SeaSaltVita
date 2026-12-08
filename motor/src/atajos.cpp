// Recortes de Sea Salt para la Vita (save/sinrecortes los quita; en PC, VS_RECORTES=1 los pone).
// 1. Las criaturas que siguen al jugador (mode "follow", sin path) ejecutan su Step 1 de cada 2 frames (1 de cada 3 con mas de 60) y en
//    los demas repiten el ultimo desplazamiento si el sitio esta libre. Su Step no lleva contadores en ese modo; al atacar, corre siempre.
//    La que esta atascada (no se movio) espera el doble, salvo en los frames siguientes a pulsar o soltar un boton.
//    Fuera de la lista quedan las que cuentan frames (toad, cat, madman, flesh, fishman, hermit).
// 2. BUDGET_MODE: el modo economico del propio juego (version de Switch): sin niebla, menos fuego, sangre y particulas.
// 3. Enemigos corrientes (obj_peasant_*, obj_hound) a mas de 96 pixeles de la pantalla: sus Step, 1 de cada 4 frames.
// 5. La hierba rompible mira si la pisan 1 de cada 4 frames, y solo en pantalla. La ceniza del fuego no mancha el suelo (cada mota cambiaba de superficie).
// 4. obj_sound ajusta su volumen 1 de cada 3 frames. Tope de adornos a la vez (gotas de gusano, criaturas deshaciendose): se quita el mas viejo.
// 6. Las llamas quietas (obj_fire) hacen su Step 1 de cada 3 frames; su tiempo de vida se cuenta igual y los choques siguen en todos.
#include "runtime.h"
#include <cmath>
#include <cstdlib>
#include <cstring>

namespace vs {
bool gRecortes = std::getenv("VS_RECORTES") != nullptr;
bool pasoLibre(Game& g, Instance* s, double x, double y, double obj);   // fn_gms1.cpp
void geomTouchObj(int obj);
extern uint64_t gGeomEpoch;
struct PasoUlt { int id = -1; double gx = 0, gy = 0, obj = 0; }; extern PasoUlt gPasoUlt;

namespace {
struct Ant { float dx = 0, dy = 0; double gx = 0, gy = 0, obj = 0; bool ok = false; };
std::unordered_map<int, Ant> gAnt; int gUrge = 0, gSala = -1, gPadre = -1, gMode = -1, gBudget = -1, gLive = -1; std::vector<char> gLista;   // 1 criatura, 2 enemigo corriente, 4 sonido
std::vector<std::pair<int, size_t>> gTope;
bool sigue(const Instance* i) { if (i->path_index >= 0) return false; const Value* v = i->vars.get(gMode); return v && v->t == VT::Str && v->s->s == "follow"; }
}
// Scripts sustituidos por codigo propio (los originales, en gOrig)
namespace {
Game::AotFn gOrig[2] = {};
Value rejillaUnaVez(Game& g, Ctx& c, Value* a, int n) {   // scr_update_grid: borra y vuelve a poner las paredes; las paredes casi no cambian: cada 15 frames
    static int f = -1, s = -1; if (s == g.room && g.frame - f < 15 && g.frame >= f) return Value(); f = g.frame; s = g.room; return gOrig[0](g, c, a, n);
}
Value velocidadGrupo(Game& g, Ctx& c, Value* a, int n) {   // scr_controller_minion_walk_speed: la velocidad de la mas lenta, cada 8 frames o si cambia el grupo
    static int f = -100, s = -1; static size_t k = 0; const size_t m = g.instancesOf(gPadre).size(); if (s == g.room && k == m && g.frame - f < 8 && g.frame >= f) return Value(); f = g.frame; s = g.room; k = m; return gOrig[1](g, c, a, n);
}
Game::AotFn gVista = nullptr;
Value vistaRapida(Game& g, Ctx& c, Value* a, int n) {   // __view_get: el mismo valor sin pasar por tres funciones (cientos de veces por frame)
    if (n >= 2 && a[0].t == VT::Real && a[1].t == VT::Real && a[1].r >= 0 && a[1].r < 8) {
        const ViewState& v = g.views[(int)a[1].r];
        if (a[0].r == 0) return Value((double)v.xview); if (a[0].r == 1) return Value((double)v.yview); if (a[0].r == 2) return Value((double)v.wview); if (a[0].r == 3) return Value((double)v.hview);
    }
    return gVista(g, c, a, n);
}
Value ceniza(Game& g, Ctx& c, Value*, int) { if (c.self) g.destroyInstance(c.self, true); return Value(); }
Game::AotFn gCeniza = nullptr, gYerba = nullptr;
Value dibujaYo(Game& g, Ctx& c, Value*, int) { if (c.self) g.drawInstanceDefault(c.self); return Value(); }   // Draw que solo hace draw_self
void cambia(Game& g, const char* n, Game::AotFn nueva, Game::AotFn& orig) {
    for (size_t k = 0; k < g.d.codes.size() && k < g.aot.size(); k++) if (g.d.codes[k].name == n && g.aot[k]) { orig = g.aot[k]; g.aot[k] = nueva; return; }
}
}
void recortesFrame(Game& g) {   // al empezar cada paso
    static bool ini = false; if (!ini) { ini = true; cambia(g, "gml_Script___view_get", vistaRapida, gVista); cambia(g, "gml_Object_obj_farm_grass_breakable_Draw_0", dibujaYo, gYerba); }
    if (!gRecortes) return;
    if (gLista.empty()) {
        gLista.assign(g.d.objects.size(), 0);
        for (const char* n : {"basic", "locust", "ghost", "fly", "crab", "sword", "big", "worm", "corpseworm", "cultist", "shaman", "witch", "necro", "spitter", "spitter_cosmic", "snail", "demon", "cultist_demon"})
            for (size_t o = 0; o < g.d.objects.size(); o++) if (g.d.objects[o].name == std::string("obj_minion_") + n) gLista[o] = 1;
        for (size_t o = 0; o < g.d.objects.size(); o++) {
            const std::string& n = g.d.objects[o].name; if (n == "obj_minion") gPadre = (int)o;
            if (n.rfind("obj_peasant_", 0) == 0 || n == "obj_hound") gLista[o] = 2;
            if (n == "obj_sound") gLista[o] = 4; if (n == "obj_farm_grass_breakable") gLista[o] = 8; if (n == "obj_fire") gLista[o] = 16;
            for (auto& t : {std::make_pair("obj_ash_glow", 24), {"obj_smoke_cloud", 16}, {"obj_water_splat", 24}, {"obj_blood_splat", 30}, {"obj_flesh_particle", 24}, {"obj_cultist_projectile_decay", 16}}) if (n == t.first) gTope.push_back({(int)o, (size_t)t.second});
            if (n == "obj_worm_juice") gTope.push_back({(int)o, 30}); if (n == "obj_minion_ghost_decay") gTope.push_back({(int)o, 24});
        }
        for (size_t k = 0; k < g.d.varNames.size(); k++) { if (g.d.varNames[k] == "mode") gMode = (int)k; if (g.d.varNames[k] == "live_t") gLive = (int)k; if (g.d.varNames[k] == "BUDGET_MODE") gBudget = (int)k; }
    }
    if (!gOrig[0]) { cambia(g, "gml_Script_scr_update_grid", rejillaUnaVez, gOrig[0]); cambia(g, "gml_Script_scr_controller_minion_walk_speed", velocidadGrupo, gOrig[1]); cambia(g, "gml_Object_obj_ash_Draw_0", ceniza, gCeniza); }
    if (gUrge > 0) gUrge--;
    for (int b = 0; b < 32; b++) if (g.in.gpPressed[b] || g.in.gpReleased[b]) gUrge = 6;
    for (int k = 2; k < 256; k++) if (g.in.pressed[k] || g.in.released[k]) gUrge = 6;
    for (auto& t : gTope) { const auto& li = g.instancesOf(t.first); if (li.size() > t.second) { static std::vector<Instance*> q; q.assign(li.begin(), li.begin() + (li.size() - t.second)); for (Instance* i : q) g.destroyInstance(i, false); } }
    if (g.room != gSala) { gSala = g.room; gAnt.clear(); if (gBudget >= 0) g.globals[gBudget] = Value(1.0); }
}
bool recorteLejos(const Game& g, const Instance* i) {
    if (!gRecortes || i->obj < 0 || !((g.frame + i->id) & 3) || !(gLista[i->obj] & 2)) return false;
    const ViewState& v = g.views[0]; return i->x < v.xview - 96 || i->x > v.xview + v.wview + 96 || i->y < v.yview - 96 || i->y > v.yview + v.hview + 96;
}
// Step de la instancia i: true si ya esta hecho
bool recortePaso(Game& g, Instance* i) {
    if (gRecortes && i->obj >= 0 && gLista[i->obj] > 1) {
        if (gLista[i->obj] == 16) {
            if (!((g.frame + i->id) % 3) || i->speed != 0 || gLive < 0) return false;
            Value* v = i->vars.get(gLive); if (!v || v->t != VT::Real || v->r < 2) return false;
            v->r += 1; return true;
        }
        if (gLista[i->obj] == 8) { const ViewState& v = g.views[0]; return ((g.frame + i->id) & 3) || i->x < v.xview - 32 || i->x > v.xview + v.wview + 32 || i->y < v.yview - 32 || i->y > v.yview + v.hview + 32; }
        return gLista[i->obj] == 4 ? (g.frame + i->id) % 3 != 0 : recorteLejos(g, i);
    }
    if (!gRecortes || i->obj < 0 || !gLista[i->obj] || gMode < 0 || !i->alive || !i->active) return false;
    Ant& a = gAnt[i->id]; int n = g.instancesOf(gPadre).size() > 60 ? 3 : 2; if (a.dx == 0 && a.dy == 0 && !gUrge) n *= 2;
    if (a.ok && (g.frame + i->id) % n && sigue(i)) {
        if (a.dx == 0 && a.dy == 0) return true;
        const double ex = a.gx - i->x, ey = a.gy - i->y;
        if (ex * ex + ey * ey <= 4 * (a.dx * a.dx + a.dy * a.dy)) return true;   // ya esta junto a su meta
        const float x = i->x + a.dx, y = i->y + a.dy;
        if (pasoLibre(g, i, x, y, a.obj)) { i->x = x; i->y = y; gGeomEpoch++; geomTouchObj(i->obj); }
        return true;
    }
    a.ok = false; const float x0 = i->x, y0 = i->y; const int id = i->id; gPasoUlt.id = -1;
    g.fireEvent(i, EV_STEP, STEP_NORMAL);
    if (!i->alive || !sigue(i)) return true;
    Ant& b = gAnt[id]; b.ok = true; b.dx = b.dy = 0;
    if (gPasoUlt.id == id) { b.dx = i->x - x0; b.dy = i->y - y0; b.gx = gPasoUlt.gx; b.gy = gPasoUlt.gy; b.obj = gPasoUlt.obj; }
    return true;
}
} // namespace vs
