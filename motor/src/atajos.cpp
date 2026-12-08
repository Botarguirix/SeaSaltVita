// Recortes de Sea Salt para la Vita (save/sinrecortes los quita; en PC, VS_RECORTES=1 los pone).
// 1. Las criaturas que siguen al jugador (mode "follow", sin path) ejecutan su Step 1 de cada 2 frames (1 de cada 3 con mas de 60) y en
//    los demas repiten el ultimo desplazamiento si el sitio esta libre. Su Step no lleva contadores en ese modo; al atacar, corre siempre.
//    La que esta atascada (no se movio) espera el doble, salvo en los frames siguientes a pulsar o soltar un boton.
//    Fuera de la lista quedan las que cuentan frames (toad, cat, madman, flesh, fishman, hermit).
// 2. BUDGET_MODE: el modo economico del propio juego (version de Switch): sin niebla, menos fuego, sangre y particulas.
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
std::unordered_map<int, Ant> gAnt; int gUrge = 0, gSala = -1, gPadre = -1, gMode = -1, gBudget = -1; std::vector<char> gLista;
bool sigue(const Instance* i) { if (i->path_index >= 0) return false; const Value* v = i->vars.get(gMode); return v && v->t == VT::Str && v->s->s == "follow"; }
}
void recortesFrame(Game& g) {   // al empezar cada paso
    if (!gRecortes) return;
    if (gLista.empty()) {
        gLista.assign(g.d.objects.size(), 0);
        for (const char* n : {"basic", "locust", "ghost", "fly", "crab", "sword", "big", "worm", "corpseworm", "cultist", "shaman", "witch", "necro", "spitter", "spitter_cosmic", "snail", "demon", "cultist_demon"})
            for (size_t o = 0; o < g.d.objects.size(); o++) if (g.d.objects[o].name == std::string("obj_minion_") + n) gLista[o] = 1;
        for (size_t o = 0; o < g.d.objects.size(); o++) if (g.d.objects[o].name == "obj_minion") gPadre = (int)o;
        for (size_t k = 0; k < g.d.varNames.size(); k++) { if (g.d.varNames[k] == "mode") gMode = (int)k; if (g.d.varNames[k] == "BUDGET_MODE") gBudget = (int)k; }
    }
    if (gUrge > 0) gUrge--;
    for (int b = 0; b < 32; b++) if (g.in.gpPressed[b] || g.in.gpReleased[b]) gUrge = 6;
    for (int k = 2; k < 256; k++) if (g.in.pressed[k] || g.in.released[k]) gUrge = 6;
    if (g.room != gSala) { gSala = g.room; gAnt.clear(); if (gBudget >= 0) g.globals[gBudget] = Value(1.0); }
}
// Step de la instancia i: true si ya esta hecho
bool recortePaso(Game& g, Instance* i) {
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
