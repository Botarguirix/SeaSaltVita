// Sonidos de data.win y audiogroupN.dat -> snd/<id>.wav (muy cortos), .oga (efectos: Ogg que el motor descomprime UNA vez al cargarlos) o .ogg
// (largos: musica y ambientes, en streaming). Los del grupo N llevan el numero N * 10000 + id.
// vsaudio <carpeta del juego> <carpeta snd> [calidad efectos: 0.1] [calidad largos: -0.1] [KB desde los que se comprime un efecto: 12]
// vsaudio --reogg <entrada.ogg> <salida.ogg> [calidad: -0.1]   (vuelve a comprimir un ogg; la musica suelta de la carpeta del juego)
#include <vorbis/vorbisenc.h>
#include <vorbis/vorbisfile.h>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <thread>
#include <atomic>
#include <mutex>
#include <vector>
static bool ogg(const std::string& out, const int16_t* d, size_t fr, int ch, int rate, float q) {
    FILE* f = std::fopen(out.c_str(), "wb"); if (!f) return false;
    vorbis_info vi; vorbis_info_init(&vi); if (vorbis_encode_init_vbr(&vi, ch, rate, q)) { std::fclose(f); return false; }
    vorbis_comment vc; vorbis_comment_init(&vc); vorbis_dsp_state v; vorbis_analysis_init(&v, &vi); vorbis_block vb; vorbis_block_init(&v, &vb);
    ogg_stream_state os; ogg_stream_init(&os, 1); ogg_packet a, b, c; vorbis_analysis_headerout(&v, &vc, &a, &b, &c); ogg_stream_packetin(&os, &a); ogg_stream_packetin(&os, &b); ogg_stream_packetin(&os, &c);
    ogg_page og; auto sal = [&] { std::fwrite(og.header, 1, og.header_len, f); std::fwrite(og.body, 1, og.body_len, f); };
    while (ogg_stream_flush(&os, &og)) sal();
    for (size_t p = 0;; ) {
        size_t n = std::min<size_t>(4096, fr - p); float** bf = vorbis_analysis_buffer(&v, 4096);
        for (size_t k = 0; k < n; k++) for (int h = 0; h < ch; h++) bf[h][k] = d[(p + k) * ch + h] / 32768.f;
        vorbis_analysis_wrote(&v, (int)n); p += n;
        while (vorbis_analysis_blockout(&v, &vb) == 1) { vorbis_analysis(&vb, nullptr); vorbis_bitrate_addblock(&vb); ogg_packet op; while (vorbis_bitrate_flushpacket(&v, &op)) { ogg_stream_packetin(&os, &op); while (ogg_stream_pageout(&os, &og)) sal(); } }
        if (!n) break;
    }
    while (ogg_stream_flush(&os, &og)) sal();
    ogg_stream_clear(&os); vorbis_block_clear(&vb); vorbis_dsp_clear(&v); vorbis_comment_clear(&vc); vorbis_info_clear(&vi); return std::fclose(f) == 0;
}
// ogg -> ogg a otra calidad (la musica suelta de la carpeta del juego, que se copia a game/)
static bool reogg(const std::string& in, const std::string& out, float q) {
    OggVorbis_File vf; if (ov_fopen(in.c_str(), &vf) != 0) return false;
    vorbis_info* vi = ov_info(&vf, -1); const int ch = vi->channels; const long rate = vi->rate; if (ch < 1 || ch > 2) { ov_clear(&vf); return false; }
    std::vector<int16_t> pcm; char buf[8192]; int bs; long got;
    while ((got = ov_read(&vf, buf, sizeof buf, 0, 2, 1, &bs)) > 0) pcm.insert(pcm.end(), (int16_t*)buf, (int16_t*)(buf + got));
    ov_clear(&vf);
    return !pcm.empty() && ogg(out, pcm.data(), pcm.size() / ch, ch, (int)rate, q);
}
int main(int argc, char** argv) {
    if (argc >= 4 && !std::strcmp(argv[1], "--reogg")) return reogg(argv[2], argv[3], argc > 4 ? (float)std::atof(argv[4]) : -0.1f) ? 0 : 1;
    if (argc < 3) { std::printf("uso: vsaudio <juego> <snd> [calidad efectos] [calidad largos] [KB minimo]  |  vsaudio --reogg <in.ogg> <out.ogg> [calidad]\n"); return 1; }
    const std::string in = argv[1], out = argv[2];
    const float qEf = argc > 3 ? (float)std::atof(argv[3]) : 0.1f, qLargo = argc > 4 ? (float)std::atof(argv[4]) : -0.1f; const size_t kMin = (argc > 5 ? std::atoi(argv[5]) : 12) * 1024u;
    std::atomic<long> nw{0}, noga{0}, no{0}, mal{0};
    for (int g = 0; g < 100; g++) {
        FILE* f = std::fopen((in + (g ? "/audiogroup" + std::to_string(g) + ".dat" : std::string("/data.win"))).c_str(), "rb"); if (!f) { if (g) break; std::printf("no hay data.win\n"); return 1; }
        std::vector<uint8_t> b; _fseeki64(f, 0, SEEK_END); b.resize((size_t)_ftelli64(f)); _fseeki64(f, 0, SEEK_SET); size_t got = std::fread(b.data(), 1, b.size(), f); std::fclose(f); if (got != b.size()) { mal++; continue; }
        auto u = [&](size_t o) { uint32_t v = 0; if (o + 4 <= b.size()) std::memcpy(&v, &b[o], 4); return v; };
        size_t o = 8; while (o + 8 < b.size() && std::memcmp(&b[o], "AUDO", 4)) o += 8 + u(o + 4);
        uint32_t n = u(o + 8); std::atomic<uint32_t> sig{0}; std::vector<std::thread> th;
        for (int t = 0; t < 8; t++) th.emplace_back([&] {
            for (uint32_t k; (k = sig++) < n;) {
                size_t p = u(o + 12 + 4 * k), len = u(p); const uint8_t* w = &b[p + 4]; std::string base = out + "/" + std::to_string(g * 10000 + k);
                if (len < 44 || p + 4 + len > b.size() || std::memcmp(w, "RIFF", 4)) continue;
                int ch = 0, rate = 0, bits = 0; const uint8_t* d = nullptr; size_t dl = 0;
                for (size_t c = 12; c + 8 <= len;) { uint32_t sz; std::memcpy(&sz, w + c + 4, 4); if (!std::memcmp(w + c, "fmt ", 4)) { uint16_t x; std::memcpy(&x, w + c + 10, 2); ch = x; std::memcpy(&rate, w + c + 12, 4); std::memcpy(&x, w + c + 22, 2); bits = x; } else if (!std::memcmp(w + c, "data", 4)) { d = w + c + 8; dl = std::min<size_t>(sz, len - c - 8); break; } c += 8 + sz + (sz & 1); }
                auto quita = [&](const char* a, const char* c2) { std::remove((base + a).c_str()); std::remove((base + c2).c_str()); };   // un solo formato por sonido
                if (d && bits == 16 && ch >= 1 && ch <= 2 && rate > 0 && len > kMin) {
                    const size_t fr0 = dl / 2 / ch; const double dur = (double)fr0 / rate;
                    if (dur <= 14) {   // efecto: ogg que el motor descomprime al cargarlo; de 1 a 14 s a media frecuencia
                        const int paso = rate >= 32000 && dur >= 1 ? 2 : 1; const int16_t* m = (const int16_t*)d; const size_t fr = fr0 / paso;
                        std::vector<int16_t> r(fr * ch);
                        for (size_t i = 0; i < fr; i++) for (int h = 0; h < ch; h++) { int x = 0; for (int j = 0; j < paso; j++) x += m[(i * paso + j) * ch + h]; r[i * ch + h] = (int16_t)(x / paso); }
                        if (ogg(base + ".oga", r.data(), fr, ch, rate / paso, qEf)) { quita(".wav", ".ogg"); noga++; } else mal++;
                        continue;
                    }
                    if (ogg(base + ".ogg", (const int16_t*)d, fr0, ch, rate, qLargo)) { quita(".wav", ".oga"); no++; } else mal++;   // largo: musica y ambientes en streaming
                    continue;
                }
                FILE* s = std::fopen((base + ".wav").c_str(), "wb"); if (!s || std::fwrite(w, 1, len, s) != len) mal++; if (s) std::fclose(s); quita(".ogg", ".oga"); nw++;   // muy corto o raro: tal cual
            }
        });
        for (auto& t : th) t.join();
    }
    std::printf("wav %ld, oga %ld, ogg %ld, fallos %ld\n", nw.load(), noga.load(), no.load(), mal.load()); return mal ? 1 : 0;
}
