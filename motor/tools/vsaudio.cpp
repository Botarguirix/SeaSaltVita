// Sonidos de data.win y audiogroupN.dat -> snd/<id>.wav (cortos) u .ogg (largos, Vorbis). Los del grupo N llevan el numero N * 10000 + id.
// vsaudio <carpeta del juego> <carpeta snd> [KB a partir de los que se comprime: 700] [calidad: 0.3]
#include <vorbis/vorbisenc.h>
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
int main(int argc, char** argv) {
    if (argc < 3) { std::printf("uso: vsaudio <juego> <snd> [KB] [calidad]\n"); return 1; }
    const std::string in = argv[1], out = argv[2]; const size_t lim = (argc > 3 ? std::atoi(argv[3]) : 700) * 1024u; const float q = argc > 4 ? (float)std::atof(argv[4]) : 0.3f;
    std::atomic<long> nw{0}, no{0}, mal{0};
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
                // efectos de hasta 14 s: wav a media frecuencia. Descomprimir muchos ogg a la vez cortaba el sonido en la Vita
                if (len > lim && d && bits == 16 && ch >= 1 && ch <= 2 && rate > 0 && dl / 2 / ch <= (size_t)rate * 14) {
                    const int paso = rate >= 32000 ? 2 : 1; const int16_t* m = (const int16_t*)d; const size_t fr = dl / 2 / ch / paso;
                    std::vector<int16_t> r(fr * ch);
                    for (size_t i = 0; i < fr; i++) for (int h = 0; h < ch; h++) { int x = 0; for (int j = 0; j < paso; j++) x += m[(i * paso + j) * ch + h]; r[i * ch + h] = (int16_t)(x / paso); }
                    const uint32_t bytes = (uint32_t)(r.size() * 2), hz = rate / paso, porSeg = hz * ch * 2, riff = bytes + 36, tam = 16;
                    const uint16_t pcm = 1, canales = (uint16_t)ch, bloque = (uint16_t)(ch * 2), prof = 16;
                    FILE* s = std::fopen((base + ".wav").c_str(), "wb"); if (!s) { mal++; continue; }
                    auto pon = [&](const void* p2, size_t n2) { std::fwrite(p2, 1, n2, s); };
                    pon("RIFF", 4); pon(&riff, 4); pon("WAVEfmt ", 8); pon(&tam, 4); pon(&pcm, 2); pon(&canales, 2); pon(&hz, 4); pon(&porSeg, 4); pon(&bloque, 2); pon(&prof, 2); pon("data", 4); pon(&bytes, 4);
                    if (std::fwrite(r.data(), 1, bytes, s) != bytes) mal++; std::fclose(s); std::remove((base + ".ogg").c_str()); nw++; continue;
                }
                if (len > lim && d && bits == 16 && ch) { if (ogg(base + ".ogg", (const int16_t*)d, dl / 2 / ch, ch, rate, q)) { std::remove((base + ".wav").c_str()); no++; } else mal++; continue; }
                FILE* s = std::fopen((base + ".wav").c_str(), "wb"); if (!s || std::fwrite(w, 1, len, s) != len) mal++; if (s) std::fclose(s); nw++;
            }
        });
        for (auto& t : th) t.join();
    }
    std::printf("wav %ld, ogg %ld, fallos %ld\n", nw.load(), no.load(), mal.load()); return mal ? 1 : 0;
}
