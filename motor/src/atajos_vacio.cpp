// Build publico (cmake -DVS_PUBLICO=ON): sin los atajos y recortes del juego de atajos.cpp. El juego corre tal cual, interpretado.
#include "runtime.h"

namespace vs {
bool gRecortes = false;
void recortesFrame(Game&) {}
bool recortePaso(Game&, Instance*) { return false; }
bool recorteLejos(const Game&, const Instance*) { return false; }
}
