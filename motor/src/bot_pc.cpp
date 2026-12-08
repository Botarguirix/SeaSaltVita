// Prueba de PC: VS_BOT=1 juega solo. Lleva el ejercito junto al enemigo mas cercano atacando, las criaturas no mueren, y sin enemigos
// va a la salida y pulsa X. No es una partida de verdad (salta paredes): sirve para ver que niveles, jefes y guardado encadenan.
#include "runtime.h"
#include <cmath>
#include <cstdlib>
namespace vs {
void geomTouchObj(int obj); extern uint64_t gGeomEpoch; void logf(const char* fmt, ...);
static int objN(Game& g, const char* n) { for (size_t k = 0; k < g.d.objects.size(); k++) if (g.d.objects[k].name == n) return (int)k; return -1; }
void botPaso(Game& g) {
    static const bool on = std::getenv("VS_BOT") != nullptr; if (!on) return;
    static int oM = objN(g, "obj_minion"), oP = objN(g, "obj_player"), oE = objN(g, "obj_hunter_parent"), oF = objN(g, "obj_level_end"), oB = objN(g, "obj_minion_basic"), hp = -1, act = -1;
    static int sala = -1, t0 = 0, sinEn = 0, obj = -1, objT = 0, muertos = 0, f = 0, rz = 0; f++;
    if (hp < 0) for (size_t k = 0; k < g.d.varNames.size(); k++) { if (g.d.varNames[k] == "hp") hp = (int)k; if (g.d.varNames[k] == "active") act = (int)k; }
    if (g.room != sala) { if (sala >= 0) logf("[bot] fin de %s: %d pasos, %d objetivos, %d rematados\n", g.d.rooms[sala].name.c_str(), f - t0, muertos, rz); sala = g.room; t0 = f; sinEn = 0; obj = -1; muertos = rz = 0; }
    g.in.gpConnected = true; for (int k = 0; k < 16; k++) g.in.gpBtn[k] = false;
    for (int k = 0; k < 4; k++) g.in.gpAxis[k] = 0;
    const int t = f - t0; g.in.gpBtn[0] = t % 40 >= 34;   // X: menus, dialogos y salida
    std::vector<Instance*> M; for (Instance* i : g.instancesOf(oM)) if (i->alive && i->active) M.push_back(i);
    Instance* pl = nullptr; for (Instance* i : g.instancesOf(oP)) if (i->alive) pl = i;
    if (!pl) { if (t > 1200 && t % 400 < 8) g.in.gpBtn[12 + (t / 400) % 4] = true; return; }   // menu atascado: probar direcciones
    g.in.gpBtn[7] = true;   // atacar
    for (Instance* i : M) if (Value* v = const_cast<Value*>(i->vars.get(hp))) if (v->num() < 50) *v = Value(50.0);
    Instance* e = nullptr; double bd = 1e18; int nE = 0;
    for (Instance* i : g.instancesOf(oE)) if (i->alive && i->active && i->x > 0 && i->y > 0) { nE++; double d = std::hypot(i->x - pl->x, i->y - pl->y) - (i->id == obj ? 1e6 : 0); if (d < bd) { bd = d; e = i; } }
    if (f % 600 == 0) logf("[bot] f%d %s: %d criaturas, %d enemigos, pos %.0f,%.0f\n", f, g.d.rooms[g.room].name.c_str(), (int)M.size(), nE, (double)pl->x, (double)pl->y);
    if (t < 150) return;
    if ((int)M.size() < 12 && f % 30 == 0 && oB >= 0) { g.createInstance(pl->x, pl->y, oB); return; }
    auto llevar = [&](double x, double y) { int k = 0; for (Instance* i : M) { i->x = (float)(x + (k % 5 - 2) * 3); i->y = (float)(y + (k / 5 % 5 - 2) * 3); k++; geomTouchObj(i->obj); } pl->x = (float)x; pl->y = (float)y; geomTouchObj(pl->obj); gGeomEpoch++; };
    static int esc = 0; if (t == 150) { esc = 0; for (auto& q : g.insts) if (q->alive && q->active && q->obj >= 0 && g.d.objects[q->obj].name.find("obj_cinema") == 0 && g.maskOf(q.get()) >= 0) { double l, t2, r, b; g.bbox(q.get(), l, t2, r, b); llevar((l + r) / 2, (t2 + b) / 2); esc = 1500; break; } }   // jefe: primero su escena
    if (t < 150 + esc) return;
    if (e) {
        sinEn = 0; if (e->id != obj) { obj = e->id; objT = f; muertos++; }
        if ((f - objT) % 180 == 1) llevar(e->x, e->y);
        if (f - objT > 3000 && f % 60 == 0) if (Value* v = const_cast<Value*>(e->vars.get(hp))) if (v->num() > 1) { *v = Value(1.0); rz++; logf("[bot] remato %s\n", g.d.objects[e->obj].name.c_str()); }
        if (f - objT < 6000) return;
    }
    if (++sinEn > 60 && sinEn % 120 == 61) {   // visitar por turno circulos, escenas y salidas; la salida normal, la ultima
        std::vector<Instance*> v, fin;
        for (auto& q : g.insts) if (q->alive && q->active && q->obj >= 0) {
            const std::string& n = g.d.objects[q->obj].name; auto tiene = [&](const char* c) { return n.find(c) != std::string::npos; };
            if (q->obj == oF) fin.push_back(q.get()); else if (n == "obj_ritual_circle" || tiene("cinema") || tiene("_exit") || tiene("climb_start") || tiene("_zone") || tiene("_door") || tiene("trigger") || tiene("lever") || tiene("switch")) v.push_back(q.get());
        }
        v.insert(v.end(), fin.begin(), fin.end()); if (v.empty()) return;
        Instance* q = v[(sinEn / 120) % v.size()]; if (sinEn < 4000) logf("[bot] visita %s en %.0f,%.0f\n", g.d.objects[q->obj].name.c_str(), (double)q->x, (double)q->y);
        double x = q->x, y = q->y; if (g.maskOf(q) >= 0) { double l, t2, r, b; g.bbox(q, l, t2, r, b); x = (l + r) / 2; y = (t2 + b) / 2; }
        llevar(x, y);
    }
}
} // namespace vs
