#include "audio.h"
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <dirent.h>
#include <chrono>
#include <cstring>
#include <cstdlib>
#include <new>
#include <map>
#include <pthread.h>
#include <memory>
#include "sysmutex.h"
#include <vector>
#include <vorbis/vorbisfile.h>

namespace vs { void logf(const char* fmt, ...); }   // los errores de audio van a vsrunner.log (9.1: antes solo a la consola)
namespace audio {

// Muestras en memoria propia (malloc): si no hay memoria, el sonido se salta en vez de cerrar el juego (con
// -fno-exceptions un std::vector sin memoria aborta). Ver el volcado del 22-11: el hilo cargador se cayo leyendo un wav.
struct Pcm {
    int rate = 44100, ch = 2; int16_t* data = nullptr; size_t samples = 0; uint64_t lastUse = 0;
    ~Pcm() { std::free(data); }
    size_t frames() const { return samples / ch; }
    size_t bytes() const { return samples * 2; }
};

struct Voice {
    int id = 0, tag = -1; bool loop = false, done = false, paused = false;
    float gain = 1, target = 1, gainStep = 0, pitch = 1;
    // memoria
    const Pcm* pcm = nullptr; double pos = 0;   // propiedad de gCache (no se libera mientras una voz lo use)
    bool streaming = false;                     // voz de ogg (no cambia mientras un hilo reabre el archivo)
    bool pending = false;                       // wav aun cargandose en segundo plano (suena en silencio hasta entonces)
    bool opening = false;                       // ogg abriendose en el hilo cargador: no se libera hasta que acabe
    // streaming
    OggVorbis_File vf; bool ogg = false; int oggCh = 2, oggRate = 44100;
    std::vector<int16_t> buf; size_t bufPos = 0; double frac = 0;
    // descompresion por adelantado en hilos aparte: el mezclador solo consume 'buf' y cambia a 'nbuf' cuando esta lista
    std::vector<int16_t> nbuf; volatile int nstate = 0;   // 0 nada pedido, 1 en un hilo, 2 lista
    volatile bool dec = false, nend = false;             // dec: un hilo la esta usando (no se libera); nend: fin del ogg sin bucle
    std::string path;
    volatile double ir = -1; volatile double t = 0;   // ir: segundo al que saltar (lo hace el mezclador); t: segundo actual (ogg)
};

// gMx protege gVoices (hilo de audio + hilo principal). Sin std::mutex/shared_ptr: en la Vita no son seguros (sysmutex.h)
static vs::SysMutex gMx;
static std::vector<std::unique_ptr<Voice>> gVoices;
static std::map<std::string, Pcm*> gCache;   // protegido por gMx (lo rellena el hilo cargador); nullptr = fallo
// Tope de la cache de efectos: los 137 wav suman ~37 MB y antes no se liberaba ninguno (en una sesion larga se juntaban
// todos y, con el heap a 108 MB, faltaba memoria). Se libera el menos usado que no este sonando.
static const size_t kWavBudget = 16u * 1024 * 1024;
static uint64_t gUseTick = 0;   // con gMx
static int gNextId = 1;
static float gMaster = 1;
static volatile int gOggMezcla = 0;   // ogg descomprimidos en la ultima mezcla (para el registro)
int oggMezclados() { return gOggMezcla; }

void init() {}
void setMasterGain(float g) { gMaster = g; }

// lee y decodifica un wav del disco (sin tocar estructuras compartidas). Lee los datos directamente a su sitio:
// antes se cargaba el archivo entero y luego se copiaba (el doble de memoria durante la carga).
// Efecto guardado como ogg (.oga, tools/vsaudio): se descomprime entero UNA vez al cargarlo y suena como un wav (sin coste de decodificar al mezclar).
static bool esOga(const std::string& p) { return p.size() > 4 && p.compare(p.size() - 4, 4, ".oga") == 0; }
static Pcm* readOga(const std::string& path) {
    FILE* f = std::fopen(path.c_str(), "rb"); if (!f) return nullptr;
    OggVorbis_File vf; if (ov_open_callbacks(f, &vf, nullptr, 0, OV_CALLBACKS_DEFAULT) != 0) { std::fclose(f); return nullptr; }   // cierra f con ov_clear
    vorbis_info* vi = ov_info(&vf, -1); const int ch = vi ? vi->channels : 0; const ogg_int64_t tot = ov_pcm_total(&vf, -1);
    if (ch < 1 || ch > 2 || tot <= 0 || tot > (ogg_int64_t)64 * 1024 * 1024) { ov_clear(&vf); return nullptr; }
    std::unique_ptr<Pcm> p(new (std::nothrow) Pcm()); if (!p) { ov_clear(&vf); return nullptr; }
    p->ch = ch; p->rate = (int)vi->rate; p->data = (int16_t*)std::malloc((size_t)tot * ch * 2 + 2);
    if (!p->data) { vs::logf("[audio] sin memoria para %s (%u KB)\n", path.c_str(), (unsigned)((size_t)tot * ch * 2 / 1024)); ov_clear(&vf); return nullptr; }
    size_t hechos = 0; const size_t total = (size_t)tot * ch * 2; int bs;
    while (hechos < total) { long got = ov_read(&vf, (char*)p->data + hechos, (int)std::min<size_t>(total - hechos, 16384), 0, 2, 1, &bs); if (got <= 0) break; hechos += (size_t)got; }
    ov_clear(&vf);
    p->samples = hechos / 2; return hechos ? p.release() : nullptr;
}
static Pcm* readWav(const std::string& path) {
    if (esOga(path)) return readOga(path);
    FILE* f = std::fopen(path.c_str(), "rb");
    if (!f) return nullptr;
    uint8_t h[12];
    if (std::fread(h, 1, 12, f) != 12 || std::memcmp(h, "RIFF", 4) || std::memcmp(h + 8, "WAVE", 4)) { std::fclose(f); return nullptr; }
    std::unique_ptr<Pcm> p(new (std::nothrow) Pcm());
    if (!p) { std::fclose(f); return nullptr; }
    int bits = 16; bool ok = false; uint8_t c[8];
    while (std::fread(c, 1, 8, f) == 8) {
        uint32_t sz; std::memcpy(&sz, c + 4, 4);
        if (!std::memcmp(c, "fmt ", 4)) {
            uint8_t fm[16] = {}; size_t got = std::fread(fm, 1, std::min<uint32_t>(sz, 16), f);
            if (got >= 16) { uint16_t ch, bt; uint32_t r; std::memcpy(&ch, fm + 2, 2); std::memcpy(&r, fm + 4, 4); std::memcpy(&bt, fm + 14, 2); p->ch = ch; p->rate = (int)r; bits = bt; }
            if (sz > got) std::fseek(f, (long)(sz - got + (sz & 1)), SEEK_CUR); else if (sz & 1) std::fseek(f, 1, SEEK_CUR);
        } else if (!std::memcmp(c, "data", 4)) {
            size_t n = bits == 16 ? sz / 2 : sz;   // muestras
            p->data = (int16_t*)std::malloc(n * 2 + 2);
            if (!p->data) { std::fclose(f); vs::logf("[audio] sin memoria para %s (%u KB)\n", path.c_str(), (unsigned)(n * 2 / 1024)); return nullptr; }
            if (bits == 16) p->samples = std::fread(p->data, 2, n, f);
            else if (bits == 8) {
                uint8_t tmp[4096]; size_t done = 0;
                while (done < n) {
                    size_t k = std::fread(tmp, 1, std::min<size_t>(sizeof tmp, n - done), f);
                    if (!k) break;
                    for (size_t i = 0; i < k; i++) p->data[done + i] = (int16_t)((tmp[i] - 128) << 8);
                    done += k;
                }
                p->samples = done;
            }
            ok = true; break;
        } else std::fseek(f, (long)(sz + (sz & 1)), SEEK_CUR);
    }
    std::fclose(f);
    if (!ok || p->ch < 1 || p->ch > 2) return nullptr;
    return p.release();
}

// Cargador en segundo plano: leer un wav de la tarjeta costaba 30-250 ms y congelaba el juego la primera vez que
// sonaba cada efecto. Ahora play() no espera: la voz empieza en cuanto el archivo esta en memoria.
static vs::SysMutex& loadMx() { static vs::SysMutex m; return m; }
static vs::SysSema& loadSema() { static vs::SysSema s; return s; }
struct LoadJob { std::string path; Voice* ogg = nullptr; };   // ogg != nullptr: abrir ese ogg (la voz sigue viva: opening)
static std::vector<LoadJob> gLoadQueue;  // protegido por loadMx
static bool openOgg(Voice& v);
static bool gLoader = false;

static void* loaderThread(void*) {
#ifdef __vita__
    vs::pinThisThread(0x80000 /* nucleo 3, CapUnlocker */, 0x40000 /* nucleo 2 */);
    sceKernelChangeThreadPriority(0, 0x10000100 + 30);   // menos prioridad que la mezcla: al entrar en una sala descomprime muchos efectos y no debe dejarla sin CPU
#endif
    for (;;) {
        loadSema().wait();
        LoadJob job;
        { vs::SysLock lk(loadMx()); if (gLoadQueue.empty()) continue; job = gLoadQueue.front(); gLoadQueue.erase(gLoadQueue.begin()); }
        if (job.ogg) {
            // el mezclador no toca la voz mientras pending/opening (nextFrame devuelve silencio)
            bool ok = openOgg(*job.ogg);
            vs::SysLock lk(gMx);
            job.ogg->pending = false; job.ogg->opening = false;
            if (!ok) { job.ogg->done = true; vs::logf("[audio] no se pudo abrir %s\n", job.ogg->path.c_str()); }
            continue;
        }
        const std::string& path = job.path;
        Pcm* p = readWav(path);
        vs::SysLock lk(gMx);
        gCache[path] = p;
        if (p) {
            p->lastUse = ++gUseTick;
            size_t total = 0; for (auto& kv : gCache) if (kv.second) total += kv.second->bytes();
            while (total > kWavBudget) {
                auto victim = gCache.end();
                for (auto it = gCache.begin(); it != gCache.end(); ++it) {
                    Pcm* q = it->second; if (!q || q == p) continue;
                    bool inUse = false; for (auto& v : gVoices) if (v->pcm == q) { inUse = true; break; }
                    if (!inUse && (victim == gCache.end() || q->lastUse < victim->second->lastUse)) victim = it;
                }
                if (victim == gCache.end()) break;
                total -= victim->second->bytes(); delete victim->second; gCache.erase(victim);
            }
        }
        for (auto& v : gVoices) if (v->pending && v->path == path) { v->pending = false; v->pcm = p; if (!p) v->done = true; }
        if (!p) vs::logf("[audio] wav invalido %s\n", path.c_str());
    }
    return nullptr;
}

// Descompresion de ogg: 2 hilos (nucleos 3 y 2 de la Vita). Un ogg cuesta ~5 ms por cada 23 ms de sonido en un nucleo a 444 MHz:
// con 8 a la vez no cabia en el hilo de mezcla (registro del 09-12). Cada voz pide un trozo de ~190 ms por adelantado.
static vs::SysMutex& decMx() { static vs::SysMutex m; return m; }
static vs::SysSema& decSema() { static vs::SysSema s; return s; }
static std::vector<Voice*> gDecQueue;   // con decMx
static bool gDecStarted = false;        // solo lo toca el hilo de mezcla
static const size_t kChunk = 8192;      // frames por trozo

static void decodeJob(Voice& v) {
    const bool reabrir = v.ir >= 0;   // salto de posicion
    if (reabrir) { ov_clear(&v.vf); if (!openOgg(v)) { v.ogg = false; v.nend = true; v.nbuf.clear(); return; } }
    v.nbuf.clear(); v.nbuf.reserve(kChunk * v.oggCh);
    int16_t tmp[4096 * 2]; int reaperturas = 0;
    while (v.nbuf.size() < kChunk * v.oggCh) {
        int bs; long got = ov_read(&v.vf, (char*)tmp, (int)sizeof tmp, 0, 2, 1, &bs);
        if (got > 0) { v.nbuf.insert(v.nbuf.end(), tmp, tmp + got / 2); continue; }
        if (v.loop && reaperturas++ < 2) { ov_clear(&v.vf); if (openOgg(v)) continue; v.ogg = false; }
        v.nend = true; break;
    }
}
static void* decodeThread(void* arg) {
#ifdef __vita__
    if (arg) vs::pinThisThread(0x80000 /* nucleo 3 */, 0x20000); else vs::pinThisThread(0x40000 /* nucleo 2 */, 0x20000);
#endif
    for (;;) {
        decSema().wait();
        Voice* v;
        { vs::SysLock lk(decMx()); if (gDecQueue.empty()) continue; v = gDecQueue.front(); gDecQueue.erase(gDecQueue.begin()); }
        decodeJob(*v);
        v->nstate = 2; v->dec = false;
    }
    return nullptr;
}
static void pedirDecodificar(Voice& v) {   // desde el hilo de mezcla
    if (!gDecStarted) {
        gDecStarted = true; decSema();
        for (int i = 0; i < 2; i++) {
            pthread_attr_t at; pthread_attr_init(&at); pthread_attr_setstacksize(&at, 192 * 1024);
            pthread_t th; if (pthread_create(&th, &at, decodeThread, (void*)(intptr_t)(i == 0)) == 0) pthread_detach(th);
            pthread_attr_destroy(&at);
        }
    }
    v.nstate = 1; v.dec = true;
    { vs::SysLock lk(decMx()); gDecQueue.push_back(&v); }
    decSema().post();
}

// con gMx tomado: devuelve el pcm si ya esta, o encola la carga (true en 'queued')
// con loadMx tomado
static bool startLoader() {
    if (!gLoader) {
        loadSema();   // construir antes de que exista el hilo
        pthread_attr_t at; pthread_attr_init(&at); pthread_attr_setstacksize(&at, 128 * 1024);
        pthread_t th; gLoader = pthread_create(&th, &at, loaderThread, nullptr) == 0;
        pthread_attr_destroy(&at);
        if (gLoader) pthread_detach(th);
    }
    return gLoader;
}

static const Pcm* requestWav(const std::string& path, bool& queued) {
    queued = false;
    auto it = gCache.find(path);
    if (it != gCache.end()) { if (it->second) it->second->lastUse = ++gUseTick; return it->second; }
    {
        vs::SysLock lk(loadMx());
        if (!startLoader()) { Pcm* p = readWav(path); gCache[path] = p; return p; }   // sin hilo: sincrono
        bool dup = false;
        for (auto& j : gLoadQueue) dup |= !j.ogg && j.path == path;
        if (!dup) gLoadQueue.push_back({path, nullptr});
    }
    loadSema().post();
    queued = true;
    return nullptr;
}

// ogg como flujo NO buscable: ov_fopen recorria el archivo para medirlo (~1 s por musica en la tarjeta de la Vita).
// Para repetir en bucle se vuelve a abrir desde el principio.
static size_t oggRead(void* p, size_t s, size_t n, void* ds) { return std::fread(p, s, n, (FILE*)ds); }
static int oggClose(void* ds) { return std::fclose((FILE*)ds); }
static int oggSeek(void* ds, ogg_int64_t o, int w) { return std::fseek((FILE*)ds, (long)o, w); }
static long oggTell(void* ds) { return std::ftell((FILE*)ds); }
static bool openOgg(Voice& v) {
    FILE* f = std::fopen(v.path.c_str(), "rb");
    if (!f) return false;
    std::setvbuf(f, nullptr, _IOFBF, 64 * 1024);
    const double ir = v.ir; v.ir = -1; v.t = 0; ov_callbacks cb{oggRead, ir > 0 ? oggSeek : nullptr, oggClose, ir > 0 ? oggTell : nullptr};
    if (ov_open_callbacks(f, &v.vf, nullptr, 0, cb) != 0) { std::fclose(f); return false; }
    vorbis_info* vi = ov_info(&v.vf, -1); v.oggCh = vi->channels; v.oggRate = (int)vi->rate; v.ogg = true;
    if (ir > 0) { double tot = ov_time_total(&v.vf, -1), q = tot > 0 ? std::fmod(ir, tot) : 0; if (ov_time_seek(&v.vf, q) == 0) v.t = q; }
    return true;
}

// Limite de voces (como los canales de GameMaker): si un efecto se repite sin parar (o hay muchisimos a la vez) la
// mezcla crece sin limite. Se corta el efecto mas antiguo que no este en bucle. Con gMx tomado.
static const int kMaxVoices = 64;
static void capVoices() {
    // la Vita deja abrir unos 64 archivos: con 40 ogg abiertos, fuera el mas antiguo que este en silencio
    { int og = 0; for (auto& v : gVoices) og += !v->done && (v->ogg || v->opening); if (og >= 40) for (auto& v : gVoices) if (!v->done && v->ogg && !v->opening && v->gain == 0 && v->target == 0) { v->done = true; break; } }
    int n = 0; for (auto& v : gVoices) n += !v->done;
    if (n < kMaxVoices) return;
    for (auto& v : gVoices) if (!v->done && !v->loop && !v->opening) { v->done = true; break; }
}

int play(const std::string& path, bool isOgg, bool loop, float gain, float pitch, int tag) {
    auto v = std::make_unique<Voice>();
    v->streaming = isOgg; v->loop = loop; v->gain = v->target = gain; v->pitch = pitch; v->tag = tag; v->path = path;
    // ogg: abrirlo (leer cabeceras de la tarjeta, 20-60 ms en la Vita) en el hilo cargador; suena en cuanto este
    if (isOgg) {
        bool started; { vs::SysLock lk(loadMx()); started = startLoader(); }
        if (started) {
            v->pending = v->opening = true;
            Voice* raw = v.get();
            int id;
            { vs::SysLock lk(gMx); capVoices(); id = v->id = gNextId++; gVoices.push_back(std::move(v)); }
            { vs::SysLock lk(loadMx()); gLoadQueue.push_back({path, raw}); }
            loadSema().post();
            return id;
        }
        if (!openOgg(*v)) { vs::logf("[audio] no se pudo abrir %s\n", path.c_str()); return 0; }
    }
    vs::SysLock lk(gMx);
    if (!isOgg) {
        bool queued;
        v->pcm = requestWav(path, queued);
        if (queued) v->pending = true;
        else if (!v->pcm) return 0;   // fallo ya conocido
    }
    capVoices();
    v->id = gNextId++;
    int id = v->id;
    gVoices.push_back(std::move(v));
    return id;
}

static Voice* find(int id) { for (auto& v : gVoices) if (v->id == id && !v->done) return v.get(); return nullptr; }
void stop(int id) { vs::SysLock lk(gMx); if (Voice* v = find(id)) v->done = true; }
void stopTag(int tag) { vs::SysLock lk(gMx); for (auto& v : gVoices) if (v->tag == tag) v->done = true; }
void stopAll() { vs::SysLock lk(gMx); for (auto& v : gVoices) v->done = true; }
bool playing(int id) { vs::SysLock lk(gMx); return find(id) != nullptr; }
bool playingTag(int tag) { vs::SysLock lk(gMx); for (auto& v : gVoices) if (v->tag == tag && !v->done) return true; return false; }
void setGain(int id, float g, int ms) {
    vs::SysLock lk(gMx);
    if (Voice* v = find(id)) { v->target = g; if (ms <= 0) { v->gain = g; v->gainStep = 0; } else v->gainStep = (g - v->gain) / (ms * kRate / 1000.0f); }
}
void pause(int id, int tag, bool on) { vs::SysLock lk(gMx); for (auto& v : gVoices) if (id >= 0 ? v->id == id : v->tag == tag) v->paused = on; }
bool paused(int id, int tag) { vs::SysLock lk(gMx); for (auto& v : gVoices) if ((id >= 0 ? v->id == id : v->tag == tag) && !v->done) return v->paused; return false; }
void setGainTag(int tag, float g, int ms) {
    vs::SysLock lk(gMx);
    for (auto& v : gVoices) if (v->tag == tag) { v->target = g; if (ms <= 0) { v->gain = g; v->gainStep = 0; } else v->gainStep = (g - v->gain) / (ms * kRate / 1000.0f); }
}
void seek(int id, double s) { vs::SysLock lk(gMx); if (Voice* v = find(id)) v->ir = std::max(0.0, s); }
double position(int id) { vs::SysLock lk(gMx); Voice* v = find(id); if (!v) return 0; if (v->ir >= 0) return v->ir; return v->ogg ? (double)v->t : v->pcm ? v->pos / v->pcm->rate : 0; }
std::string resumen() {
    vs::SysLock lk(gMx); int n = 0, og = 0, lo = 0, mu = 0; std::map<int, int> t; for (auto& v : gVoices) if (!v->done) { n++; og += v->ogg || v->opening; lo += v->loop; mu += v->gain == 0 && v->target == 0; if (v->loop) t[v->tag]++; }
    std::string r = std::to_string(n) + " voces, " + std::to_string(og) + " ogg, " + std::to_string(lo) + " en bucle, " + std::to_string(mu) + " mudas |"; for (auto& q : t) r += " " + std::to_string(q.first) + "x" + std::to_string(q.second); return r;
}
float gain(int id) { vs::SysLock lk(gMx); Voice* v = find(id); return v ? v->gain : 0; }
void setPitch(int id, float p) { vs::SysLock lk(gMx); if (Voice* v = find(id)) v->pitch = std::max(0.01f, p); }

float lengthSeconds(const std::string& path, bool isOgg) {
    static std::map<std::string, float> lenCache;   // solo hilo principal; ov_fopen recorre el ogg entero (~1 s en la Vita)
    auto lc = lenCache.find(path);
    if (lc != lenCache.end()) return lc->second;
    if (isOgg || esOga(path)) { OggVorbis_File vf; if (ov_fopen(path.c_str(), &vf) != 0) return 0; double t = ov_time_total(&vf, -1); ov_clear(&vf); return lenCache[path] = (float)t; }
    const Pcm* p = nullptr;
    {
        vs::SysLock lk(gMx);
        auto it = gCache.find(path);
        if (it != gCache.end()) p = it->second;
    }
    if (!p) {   // duracion pedida antes de cargarlo: solo la cabecera (leer el wav entero costaba 0,5-0,8 s en la Vita)
        float s = 0;
        if (FILE* f = std::fopen(path.c_str(), "rb")) {
            uint8_t h[12]; int ch = 0, bits = 16; uint32_t rate = 0;
            if (std::fread(h, 1, 12, f) == 12 && !std::memcmp(h, "RIFF", 4) && !std::memcmp(h + 8, "WAVE", 4)) {
                uint8_t c[8];
                while (std::fread(c, 1, 8, f) == 8) {
                    uint32_t sz; std::memcpy(&sz, c + 4, 4);
                    if (!std::memcmp(c, "fmt ", 4)) {
                        uint8_t fm[16] = {};
                        size_t got = std::fread(fm, 1, std::min<uint32_t>(sz, 16), f);
                        uint16_t cc, bt; std::memcpy(&cc, fm + 2, 2); std::memcpy(&rate, fm + 4, 4); std::memcpy(&bt, fm + 14, 2);
                        ch = cc; bits = bt;
                        std::fseek(f, (long)(sz - got + (sz & 1)), SEEK_CUR);
                    } else if (!std::memcmp(c, "data", 4)) {
                        if (ch >= 1 && rate > 0) s = (float)((double)sz / (ch * (bits == 8 ? 1 : 2)) / rate);
                        break;
                    } else std::fseek(f, (long)(sz + (sz & 1)), SEEK_CUR);
                }
            }
            std::fclose(f);
        }
        return lenCache[path] = s;
    }
    return lenCache[path] = (float)p->frames() / p->rate;
}

// lee un frame (L,R) de una voz; false si termino
static bool nextFrame(Voice& v, float& l, float& r) {
    if (v.pending) { l = r = 0; return true; }   // esperando al cargador
    if (v.ir >= 0 && !v.streaming) { if (v.pcm) v.pos = v.ir * v.pcm->rate; v.ir = -1; }
    if (v.ir >= 0) {   // salto en un ogg: se tira lo preparado y un hilo reabre en la nueva posicion
        if (v.dec) { l = r = 0; return true; }
        v.buf.clear(); v.bufPos = 0; v.nstate = 0; v.nend = false; v.frac = 0;
        pedirDecodificar(v); l = r = 0; return true;
    }
    if (!v.streaming) {
        if (!v.pcm) return false;
        const Pcm& p = *v.pcm; size_t n = p.frames();
        if (n == 0) return false;
        if (v.pos >= n) { if (!v.loop) return false; v.pos = std::fmod(v.pos, (double)n); }
        size_t i = (size_t)v.pos;
        if (p.ch == 1) { l = r = p.data[i] / 32768.f; } else { l = p.data[i * 2] / 32768.f; r = p.data[i * 2 + 1] / 32768.f; }
        v.pos += (double)p.rate / kRate * v.pitch;
        return true;
    }
    // ogg: buffer decodificado + avance fraccional
    while (v.bufPos + v.oggCh > v.buf.size()) {
        if (v.nstate == 2) {
            v.buf.swap(v.nbuf); v.bufPos = 0; v.nstate = 0;
            if (v.buf.empty()) { if (v.nend) return false; continue; }
        }
        if (v.nstate == 0) {
            if (v.nend) return false;
            pedirDecodificar(v);   // el siguiente trozo, mientras suena este
        }
        if (v.nstate != 2) { l = r = 0; return true; }   // aun no esta: silencio solo en esta voz
    }
    if (v.nstate == 0 && !v.nend && v.bufPos * 2 >= v.buf.size()) pedirDecodificar(v);   // pasada la mitad: pedir ya el siguiente
    if (v.oggCh == 1) { l = r = v.buf[v.bufPos] / 32768.f; } else { l = v.buf[v.bufPos] / 32768.f; r = v.buf[v.bufPos + 1] / 32768.f; }
    v.t = v.t + v.pitch / kRate; v.frac += (double)v.oggRate / kRate * v.pitch;
    while (v.frac >= 1.0) { v.frac -= 1.0; v.bufPos += v.oggCh; if (v.bufPos + v.oggCh > v.buf.size()) break; }
    return true;
}

void mix(int16_t* out, int frames) {
    static std::vector<float> acc; acc.assign(frames * 2, 0.f);
    // El candado solo se toma un momento para copiar la lista de voces y al final para limpiar. Antes se mezclaba
    // (y se decodificaba el ogg) con el candado tomado: cada play()/playing()/setGain del hilo principal esperaba a
    // que terminara la mezcla; con muchas voces eran 22-35 ms por llamada (visto en la Vita).
    // Seguro porque solo este hilo borra voces, y las que estan pending/opening (las toca el cargador) no se mezclan.
    static std::vector<Voice*> snap;
    {
        vs::SysLock lk(gMx);
        snap.clear();
        for (auto& vp : gVoices) if (!vp->done && !vp->pending && !vp->paused) snap.push_back(vp.get());
    }
#ifdef __vita__
    // Recorte: descomprimir 14-19 ogg a la vez no daba tiempo y todo el sonido se entrecortaba (registro del 08-12). De los ogg en bucle
    // solo se descomprimen los que se oyen: los mas fuertes, 2 del mismo sonido y 6 en total. El resto espera callado donde estaba.
    {
        static std::vector<Voice*> bucles; bucles.clear();
        size_t k = 0;
        for (Voice* v : snap) if (v->ogg && v->loop) bucles.push_back(v); else snap[k++] = v;
        snap.resize(k);
        std::sort(bucles.begin(), bucles.end(), [](const Voice* a, const Voice* b) { const float x = std::max(a->gain, a->target), y = std::max(b->gain, b->target); return x != y ? x > y : a->id > b->id; });
        int total = 0;
        for (size_t i = 0; i < bucles.size() && total < 6; i++) {
            Voice* v = bucles[i];
            if (v->gain <= 0 && v->target <= 0) break;
            int iguales = 0; for (size_t j = k; j < snap.size(); j++) iguales += snap[j]->tag == v->tag;
            if (iguales < 2) { snap.push_back(v); total++; }
        }
        // red de seguridad: 8 ogg en total. De los que no se repiten sobran los mas flojos y nuevos (la musica, mas antigua, se queda)
        bucles.clear(); size_t m = 0;
        for (size_t i = 0; i < k; i++) if (snap[i]->ogg) bucles.push_back(snap[i]); else snap[m++] = snap[i];
        for (size_t i = k; i < snap.size(); i++) snap[m++] = snap[i];
        snap.resize(m);
        std::sort(bucles.begin(), bucles.end(), [](const Voice* a, const Voice* b) { const float x = std::max(a->gain, a->target), y = std::max(b->gain, b->target); return x != y ? x > y : a->id < b->id; });
        for (size_t i = 0; i < bucles.size(); i++) if ((int)i < 8 - total) snap.push_back(bucles[i]); else bucles[i]->done = true;
    }
#endif
    { int n = 0; for (Voice* v : snap) n += v->ogg; gOggMezcla = n; }
    for (Voice* vp : snap) {
        Voice& v = *vp;
        for (int i = 0; i < frames; i++) {
            if (v.done) break;   // stop() desde el hilo principal
            float l, r;
            if (!nextFrame(v, l, r)) { v.done = true; break; }
            if (v.gainStep != 0) { v.gain += v.gainStep; if ((v.gainStep > 0 && v.gain >= v.target) || (v.gainStep < 0 && v.gain <= v.target)) { v.gain = v.target; v.gainStep = 0; } }
            acc[i * 2] += l * v.gain; acc[i * 2 + 1] += r * v.gain;
        }
    }
    static std::vector<std::unique_ptr<Voice>> fin;   // voces terminadas: se sacan con el candado y el ogg se cierra sin el (cerrar el archivo
    {                                                   // en la tarjeta bloqueaba audio_is_playing en el hilo principal: tirones de 40-60 ms)
        vs::SysLock lk(gMx);
        for (auto it = gVoices.begin(); it != gVoices.end();) {
            if ((*it)->done && !(*it)->opening && !(*it)->dec) { fin.push_back(std::move(*it)); it = gVoices.erase(it); } else ++it;
        }
    }
    for (auto& v : fin) if (v->ogg) ov_clear(&v->vf);
    fin.clear();
    for (int i = 0; i < frames * 2; i++) {
        float s = acc[i] * gMaster;
        s = std::max(-1.f, std::min(1.f, s));
        out[i] = (int16_t)(s * 32767);
    }
}

// diagnostico (Vita: save/oga_prueba): decodifica cada .oga de la carpeta como lo hace el cargador y lo anota en el registro
void probarOga(const std::string& dir) {
    DIR* dd = opendir(dir.c_str()); if (!dd) { vs::logf("[oga] no hay carpeta %s%c", dir.c_str(), 10); return; }
    int n = 0, mal = 0; double total = 0, peor = 0; size_t bytes = 0; std::string peorN;
    while (dirent* e = readdir(dd)) {
        const std::string nom = e->d_name; if (!esOga(nom)) continue;
        const auto t0 = std::chrono::steady_clock::now(); Pcm* p = readOga(dir + "/" + nom);
        const double ms = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0).count();
        if (!p || !p->samples) { mal++; vs::logf("[oga] FALLO %s%c", nom.c_str(), 10); delete p; continue; }
        n++; total += ms; bytes += p->bytes(); if (ms > peor) { peor = ms; peorN = nom; } delete p;
    }
    closedir(dd);
    vs::logf("[oga] %d efectos descomprimidos (%.1f MB de pcm), %d fallos | %.1f ms en total, %.1f ms de media, el peor %.1f ms (%s)%c", n, bytes / 1048576.0, mal, total, n ? total / n : 0.0, peor, peorN.c_str(), 10);
}

} // namespace audio
