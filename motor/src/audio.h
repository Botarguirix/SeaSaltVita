// Mezclador software 44.1 kHz estereo s16. La plataforma llama a audio::mix desde su hilo de audio.
#pragma once
#include <cstdint>
#include <string>

namespace audio {

constexpr int kRate = 44100;

void init();
// devuelve id de voz (>0) o 0 si falla. stream=true -> OGG en streaming desde archivo
int play(const std::string& path, bool isOgg, bool loop, float gain, float pitch, int tag);
void stop(int voice);
void stopTag(int tag);          // todas las voces de un sonido
void stopAll();
bool playing(int voice);
bool playingTag(int tag);
void setGain(int voice, float gain, int fadeMs);
float gain(int voice);          // volumen actual (0 si ya no suena)
void setPitch(int voice, float pitch);
void seek(int voice, double seconds);
double position(int voice);
float lengthSeconds(const std::string& path, bool isOgg);
void mix(int16_t* out, int frames);
void setMasterGain(float g);
void pause(int voice, int tag, bool on);   // voice < 0: todas las del sonido
bool paused(int voice, int tag);
void setGainTag(int tag, float g, int ms);
void probarOga(const std::string& dir);   // diagnostico (save/oga_prueba): descomprime los .oga de una carpeta y anota tiempos y fallos
std::string resumen();   // voces vivas, para el registro
int oggMezclados();      // ogg descomprimidos en la ultima mezcla

} // namespace audio
