// Pasa la senal de medida (mono, 24 bits) por TIT REVERB y escribe un WAV estereo de 32 bits (float).
// Uso: render entrada.wav salida.wav mode=Air decay=2.9 ...
#include "../Source/TitReverbCore.h"
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <vector>
using namespace titrev;
int main (int argc, char** argv)
{
    if (argc < 3) return 1;
    FILE* f = std::fopen (argv[1], "rb"); if (! f) return 2;
    std::vector<unsigned char> raw; unsigned char buf[65536]; size_t n;
    while ((n = std::fread (buf, 1, sizeof buf, f)) > 0) raw.insert (raw.end(), buf, buf + n);
    std::fclose (f);
    const size_t N = (raw.size() - 44) / 3; std::vector<float> in (N);
    for (size_t i = 0; i < N; ++i) { int v = raw[44 + 3 * i] | (raw[45 + 3 * i] << 8) | (raw[46 + 3 * i] << 16); if (v & 0x800000) v -= 1 << 24; in[i] = (float) v / 8388607.f; }
    Voicing ov; bool hasOv = false; Params p; p.mix = 1.f; bool havePre = false, haveDecay = false, haveDiff = false;
    auto V0 = [&] (int m) { return voicingFor (m); };
    for (int a = 3; a < argc; ++a)
    {
        std::string s = argv[a]; const size_t e = s.find ('='); if (e == std::string::npos) continue;
        const std::string k = s.substr (0, e); const std::string v = s.substr (e + 1); const float x = (float) std::atof (v.c_str());
        if (k == "mode") { for (int m = 0; m < kNumModes; ++m) if (v == kModeNames[m]) p.mode = m; }
        else if (k == "pre") { p.predelayMs = x; havePre = true; } else if (k == "decay") { p.decay = x; haveDecay = true; } else if (k == "bass") p.bass = x; else if (k == "damp") p.damp = x;
        else if (k == "size") p.size = x; else if (k == "diff") { p.diffusion = x; haveDiff = true; } else if (k == "moddepth") p.modDepth = x; else if (k == "modrate") p.modRate = x;
        else if (k == "lowcut") p.lowCutHz = x; else if (k == "highcut") p.highCutHz = x; else if (k == "gate") p.gateMs = x; else if (k == "attack") p.attackMs = x;
        else if (k == "fb") p.feedback = x; else if (k == "shift") p.shift = x; else if (k == "stereo") p.stereoShim = x > 0.5f;
        else if (k == "early") { ov.earlyLevel = x; hasOv = true; } else if (k == "esc") { ov.earlyScale = x; hasOv = true; }
        else if (k == "outgain") { ov.outGainDb = x; hasOv = true; } else if (k == "width") { ov.width = x; hasOv = true; } else if (k == "ssc") { ov.sizeScale = x; hasOv = true; }
        else if (k == "rtb") { int i = 0; const char* c = v.c_str(); while (*c && i < 4) { ov.rtBand[i++] = (float) std::atof (c); while (*c && *c != ',') ++c; if (*c == ',') ++c; } hasOv = true; }
        else if (k == "vcurve") { int i = 0; const char* c = v.c_str(); while (*c && i < kCurve) { ov.curveDb[i++] = (float) std::atof (c); while (*c && *c != ',') ++c; if (*c == ',') ++c; } hasOv = true; }
        else if (k == "curve") { int i = 0; const char* c = v.c_str(); while (*c && i < kCurve) { p.curveDb[i++] = (float) std::atof (c); while (*c && *c != ',') ++c; if (*c == ',') ++c; } }
    }
    const Voicing v = V0 (p.mode);
    if (! havePre) p.predelayMs = v.basePredelay; if (! haveDecay) p.decay = v.baseDecay; if (! haveDiff) p.diffusion = v.baseDiffusion;
    if (p.mode == Shim && std::string (argv[argc - 1]).find ("size=") == std::string::npos) { bool hs = false; for (int a = 3; a < argc; ++a) if (! std::strncmp (argv[a], "size=", 5)) hs = true; if (! hs) p.size = 0.5f; }
    else if (p.mode != Shim) { bool hs = false; for (int a = 3; a < argc; ++a) if (! std::strncmp (argv[a], "size=", 5)) hs = true; if (! hs) p.size = 1.f; }
    Reverb rv; rv.prepare (48000.0); rv.setParams (p);
    if (hasOv) { Voicing w = voicingFor (p.mode);
        // solo se sustituyen los campos que se han dado (los demas se quedan como estan en el modo)
        for (int a = 3; a < argc; ++a) { std::string s = argv[a]; const size_t e = s.find ('='); if (e == std::string::npos) continue; const std::string k = s.substr (0, e);
            if (k == "early") w.earlyLevel = ov.earlyLevel; else if (k == "esc") w.earlyScale = ov.earlyScale; else if (k == "outgain") w.outGainDb = ov.outGainDb; else if (k == "width") w.width = ov.width; else if (k == "ssc") w.sizeScale = ov.sizeScale;
            else if (k == "rtb") std::memcpy (w.rtBand, ov.rtBand, sizeof w.rtBand); else if (k == "vcurve") std::memcpy (w.curveDb, ov.curveDb, sizeof w.curveDb); }
        rv.setVoicing (w); }
    std::vector<float> out (N * 2);
    for (size_t i = 0; i < N; ++i) { float l = in[i], r = in[i]; rv.process (l, r); out[2 * i] = l; out[2 * i + 1] = r; }
    FILE* o = std::fopen (argv[2], "wb"); if (! o) return 3;
    const unsigned dataBytes = (unsigned) (out.size() * 4), sr = 48000, br = sr * 8; const unsigned short fmt = 3, ch = 2, ba = 8, bits = 32; const unsigned fl = 16, riff = 36 + dataBytes;
    std::fwrite ("RIFF", 1, 4, o); std::fwrite (&riff, 4, 1, o); std::fwrite ("WAVEfmt ", 1, 8, o); std::fwrite (&fl, 4, 1, o); std::fwrite (&fmt, 2, 1, o); std::fwrite (&ch, 2, 1, o);
    std::fwrite (&sr, 4, 1, o); std::fwrite (&br, 4, 1, o); std::fwrite (&ba, 2, 1, o); std::fwrite (&bits, 2, 1, o); std::fwrite ("data", 1, 4, o); std::fwrite (&dataBytes, 4, 1, o);
    std::fwrite (out.data(), 4, out.size(), o); std::fclose (o); return 0;
}
