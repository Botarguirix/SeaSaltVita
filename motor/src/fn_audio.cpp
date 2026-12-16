// Funciones audio_* de GMS1 sobre el mezclador propio.
#include "runtime.h"
#include "audio.h"
#include <algorithm>
#include <cstring>
#include <dirent.h>
#include <unordered_set>

namespace vs {

static const int kInstBase = 400000; // ids de instancias de sonido: como el original de GMS 1.4 (medido en M4: 400000 + n, docs/M4_HUELLA.md)
static std::map<int, int> gEmitterGain; // emitter -> gain*1000
static float gEmitter[64] = {};
static int gNextEmitter = 0;
static int gMusicVoice = 0; static float gMusicGain = 1;

static std::unordered_set<int> gOggs;   // sonidos de snd/ que son .ogg (largos, en streaming)
static std::unordered_set<int> gOgas;   // los que son .oga: efectos en ogg que se descomprimen al cargar (suenan como wav)
static bool soundPath(Game& g, int snd, std::string& path, bool& ogg) {
    if (snd < 0 || snd >= (int)g.d.sounds.size()) return false;
    const Sound& s = g.d.sounds[snd];
    if (s.embedded >= 0) {   // los largos estan comprimidos (tools/vsaudio)
        // lista de .ogg leida una vez (audioInit): probar con fopen costaba 40-100 ms en la Vita la primera vez que sonaba cada efecto
        if (gOggs.count(s.embedded)) { path = g.dataDir + "/snd/" + std::to_string(s.embedded) + ".ogg"; ogg = true; return true; }
        if (gOgas.count(s.embedded)) { path = g.dataDir + "/snd/" + std::to_string(s.embedded) + ".oga"; ogg = false; return true; }
    }
    if (s.embedded >= 0) { path = g.dataDir + "/snd/" + std::to_string(s.embedded) + ".wav"; ogg = false; return true; }
    if (!s.file.empty()) {
        path = g.gameDir + "/" + s.file;
        ogg = s.file.size() > 4 && (s.file.substr(s.file.size() - 4) == ".ogg" || s.file.substr(s.file.size() - 4) == ".OGG");
        if (s.file.size() > 5 && s.file.substr(s.file.size() - 5) == ".oggx") ogg = true;   // Momodora: Ogg con otra extension
        if (!ogg && s.file.find('.') == std::string::npos) { path += ".ogg"; ogg = true; }
        return true;
    }
    return false;
}

// Bucles que se quedan sin dueno al cambiar de sala: cada enemigo de Sea Salt toca sus pasos en bucle y solo los para al morir. Sin esto se
// juntaban mas de 100, se acababan los archivos abiertos de la Vita y ya no sonaba nada (gira del 08-12). Los de los controladores de
// sonido (musica, ambiente) siguen, pero solo el mas nuevo de cada uno y si no esta en silencio.
struct Bucle { int voz, snd, de; bool musica, loop; }; static std::vector<Bucle> gBucles;
void audioPurga(Game& g, const std::unordered_set<int>& vivas) {
    int n = 0; std::unordered_set<int> ya; std::vector<Bucle> q;
    for (size_t k = gBucles.size(); k-- > 0;) {
        const Bucle& b = gBucles[k]; if (!audio::playing(b.voz)) continue;
        const bool primera = ya.insert(b.snd).second;
        if (!vivas.count(b.de) && (b.musica ? !primera || audio::gain(b.voz) <= 0 : b.loop)) { audio::stop(b.voz); n++; continue; }
        q.push_back(b);
    }
    std::reverse(q.begin(), q.end()); gBucles.swap(q);
    if (n) logf("[audio] %d bucles sin dueno parados, quedan %d%c", n, (int)gBucles.size(), 10);
}
static int gDetId = 1;
static int playSnd(Game& g, int snd, bool loop, float gain, const Instance* de = nullptr) {
    if (g.det) return kInstBase + gDetId++;   // modo determinista: el audio no influye en la logica
    std::string path; bool ogg;
    if (!soundPath(g, snd, path, ogg)) { g.warnOnce("sonido invalido " + std::to_string(snd)); return -1; }
    float vol = g.d.sounds[snd].volume > 0 ? g.d.sounds[snd].volume : 1.0f;
    double t0 = Game::profNow();
    int v = audio::play(path, ogg, loop, gain * vol, 1.0f, snd);
    double ms = (Game::profNow() - t0) / 1000.0; g.audioMs += ms; g.audioCalls++;
    if (ms > 20 || g.perfVerbose) logf("[audio] play %.1f ms %s\n", ms, path.c_str());
    if (v > 0 && (loop || ogg) && de && de->obj >= 0) { const std::string& n = g.d.objects[de->obj].name; gBucles.push_back({v, snd, de->id, n.find("sound_controller") != std::string::npos || n.find("menu") != std::string::npos || n.find("credits") != std::string::npos || n.find("map") != std::string::npos, loop}); }
    return v > 0 ? kInstBase + v : -1;
}

// Momodora: musica por streams (audio_create_stream con los .oggx de music/) y sonidos con posicion (sin posicion de momento)
VS_FN(audio_create_stream) {
    Sound snd; snd.name = a[0].toString(); snd.file = a[0].toString(); snd.embedded = -1; snd.volume = 1;
    g.d.sounds.push_back(snd); return Value((double)(g.d.sounds.size() - 1));
}
VS_FN(audio_destroy_stream) { return Value(); }
VS_FN(audio_play_sound_at) { return Value((double)playSnd(g, a[0].ival(), a[7].truthy(), 1.0f)); }
VS_FN(audio_sound_gain) {
    int id = a[0].ival();
    if (id >= kInstBase) audio::setGain(id - kInstBase, (float)a[1].num(), (int)a[2].num());
    else if (id >= 0 && id < (int)g.d.sounds.size()) { g.d.sounds[id].volume = std::max(0.0001f, (float)a[1].num()); audio::setGainTag(id, (float)a[1].num(), (int)a[2].num()); }
    return Value();
}
VS_FN(audio_sound_get_gain) {
    int id = a[0].ival(); if (g.det) return Value(1.0);
    return Value(id >= kInstBase ? (double)audio::gain(id - kInstBase) : id >= 0 && id < (int)g.d.sounds.size() ? (double)g.d.sounds[id].volume : 0.0);
}

void Game::audioInit() {
    audio::init();
    if (DIR* dd = opendir((dataDir + "/snd").c_str())) {
        while (dirent* e = readdir(dd)) { const char* p = std::strrchr(e->d_name, '.'); if (p && !std::strcmp(p, ".ogg")) gOggs.insert(std::atoi(e->d_name)); else if (p && !std::strcmp(p, ".oga")) gOgas.insert(std::atoi(e->d_name)); }
        closedir(dd);
    }
    logf("[audio] %d sonidos ogg y %d efectos oga\n", (int)gOggs.size(), (int)gOgas.size());
}
void Game::audioUpdate() {}

VS_FN(audio_play_sound) { return Value((double)playSnd(g, a[0].ival(), a[2].truthy(), 1.0f, c.self)); }
VS_FN(sound_play) { return Value((double)playSnd(g, a[0].ival(), false, 1.0f)); }
VS_FN(audio_play_sound_on) {
    int em = a[0].ival(); float gain = (em >= 0 && em < 64) ? gEmitter[em] : 1.0f;
    return Value((double)playSnd(g, a[1].ival(), a[2].truthy(), gain));
}
VS_FN(audio_play_music) {
    if (gMusicVoice) audio::stop(gMusicVoice - kInstBase);
    gMusicVoice = playSnd(g, a[0].ival(), a[1].truthy(), gMusicGain);
    return Value((double)gMusicVoice);
}
VS_FN(audio_stop_music) { if (gMusicVoice > 0) audio::stop(gMusicVoice - kInstBase); gMusicVoice = 0; return Value(); }
VS_FN(audio_music_gain) {
    gMusicGain = (float)a[0].num();
    if (gMusicVoice > 0) audio::setGain(gMusicVoice - kInstBase, gMusicGain, (int)a[1].num());
    return Value();
}
VS_FN(audio_stop_sound) {
    int id = a[0].ival();
    if (id >= kInstBase) audio::stop(id - kInstBase); else audio::stopTag(id);
    return Value();
}
VS_FN(audio_stop_all) { audio::stopAll(); gMusicVoice = 0; return Value(); }
VS_FN(audio_is_playing) {
    int id = a[0].ival();
    if (g.det) return Value(0.0);
    return Value((id >= kInstBase ? audio::playing(id - kInstBase) : audio::playingTag(id)) ? 1.0 : 0.0);
}
VS_FN(audio_sound_pitch) {
    int id = a[0].ival();
    if (id >= kInstBase) audio::setPitch(id - kInstBase, (float)a[1].num());
    return Value();
}
VS_FN(audio_sound_length) {
    std::string path; bool ogg; int id = a[0].ival();
    if (!soundPath(g, id, path, ogg)) return Value(0.0);
    double t0 = Game::profNow();
    float len = audio::lengthSeconds(path, ogg);
    double ms = (Game::profNow() - t0) / 1000.0; g.audioMs += ms; g.audioCalls++;
    if (ms > 20 || g.perfVerbose) logf("[audio] length %.1f ms %s\n", ms, path.c_str());
    return Value((double)len);
}
void audioResetForRestart() { audio::stopAll(); gMusicVoice = 0; gMusicGain = 1; }
VS_FN(audio_emitter_create) { int e = gNextEmitter++ % 64; gEmitter[e] = 1; return Value((double)e); }
VS_FN(audio_emitter_gain) { int e = a[0].ival(); if (e >= 0 && e < 64) gEmitter[e] = (float)a[1].num(); return Value(); }
VS_FN(audio_emitter_position) { return Value(); }
VS_FN(audio_listener_position) { return Value(); }

} // namespace vs
