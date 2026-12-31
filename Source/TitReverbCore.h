#pragma once
// TIT REVERB: nucleo sin JUCE (se puede probar fuera del plugin).
// Siete modos sobre un mismo motor: red de retardos realimentados (FDN de 8 lineas) con decaimiento por bandas,
// difusion de entrada, modulacion, curva de color de salida, puerta (80s) y realimentacion con cambio de tono (Shim).
// Los valores de cada modo salen de medir las referencias (tiempo de caida por bandas, predelay, color, modulacion).
#include <vector>
#include <array>
#include <cmath>
#include <algorithm>
#include <cstring>

namespace titrev
{
constexpr int kLines = 16, kCurve = 9;
enum Mode { M80s = 0, Air, Plate, Chamber, Hall, Room, Shim, kNumModes };
static const char* const kModeNames[kNumModes] = { "80s", "Air", "Plate", "Chamber", "Hall", "Room", "Shim" };
static const float kCurveHz[kCurve] = { 63.f, 125.f, 250.f, 500.f, 1000.f, 2000.f, 4000.f, 8000.f, 12000.f };

struct Params
{
    int   mode = Air;
    float mix = 1.f;            // 0..1
    float predelayMs = 0.f;
    float decay = 2.9f;         // tiempo de caida a 500 Hz, en segundos (en Shim lo fija Size + Feedback)
    float bass = 1.f;           // multiplicador del tiempo de caida en graves
    float damp = 1.f;           // multiplicador del tiempo de caida en agudos
    float size = 1.f;           // 0.25..4: escala de los retardos
    float diffusion = 1.f;      // 0..1
    float modDepth = 0.f, modRate = 0.5f;   // 0..1, Hz
    float lowCutHz = 20.f, highCutHz = 20000.f;
    float gateMs = 0.f, attackMs = 0.f;     // solo 80s
    float feedback = 0.f, shift = 12.f;     // solo Shim (semitonos)
    bool  stereoShim = false;               // Shim: false = Mono, true = Stereo
    float earlyMul = 1.f;                   // nivel de las primeras reflexiones (Shape del Hall)
    float width = 1.f;                      // anchura estereo (1 = la del modo)
    float curveDb[kCurve] = {};             // ajuste extra de color (dB) por banda de octava
};

// ---- ajustes de fabrica de cada modo (medidos en las referencias) ----
struct Voicing
{
    float rtBand[4];       // tiempo de caida relativo a 500 Hz en 125 / 500 / 2k / 8k
    float sizeScale;       // escala base de los retardos
    float baseDecay, basePredelay, baseDiffusion;
    float curveDb[kCurve]; // color de salida (dB)
    float outGainDb;       // nivel de salida
    float width;           // 0 = L y R iguales, 1 = decorrelados del todo
    float modDepth, modRate;
    float earlyLevel, earlyScale;
};
Voicing voicingFor (int mode);

inline float dbToLin (float d) { return std::pow (10.f, d / 20.f); }

struct DelayLine
{
    std::vector<float> b; int mask = 0, w = 0;
    void init (int minLen) { int n = 16; while (n < minLen + 4) n <<= 1; b.assign ((size_t) n, 0.f); mask = n - 1; w = 0; }
    void clear() { std::fill (b.begin(), b.end(), 0.f); }
    inline void push (float x) { b[(size_t) w] = x; w = (w + 1) & mask; }
    inline float tap (int d) const { return b[(size_t) ((w - 1 - d) & mask)]; }                 // d muestras atras (0 = la ultima)
    inline float tapF (float d) const
    {   // interpolacion cubica (Hermite): casi no apaga los agudos, a diferencia de la lineal
        const int i = (int) d; const float f = d - (float) i;
        const float ym1 = tap (std::max (0, i - 1)), y0 = tap (i), y1 = tap (i + 1), y2 = tap (i + 2);
        const float c0 = y0, c1 = 0.5f * (y1 - ym1), c2 = ym1 - 2.5f * y0 + 2.f * y1 - 0.5f * y2, c3 = 0.5f * (y2 - ym1) + 1.5f * (y0 - y1);
        return ((c3 * f + c2) * f + c1) * f + c0;
    }
};

struct OnePole { float z = 0.f; inline float lp (float x, float a) { z += a * (x - z); return z; } };

struct Biquad
{
    float b0 = 1, b1 = 0, b2 = 0, a1 = 0, a2 = 0, z1 = 0, z2 = 0;
    inline float process (float x) { const float y = b0 * x + z1; z1 = b1 * x - a1 * y + z2; z2 = b2 * x - a2 * y; return y; }
    void set (float nb0, float nb1, float nb2, float na0, float na1, float na2) { b0 = nb0 / na0; b1 = nb1 / na0; b2 = nb2 / na0; a1 = na1 / na0; a2 = na2 / na0; }
    void peaking (double fs, double f, double q, double gDb)
    {
        const double A = std::pow (10.0, gDb / 40.0), w = 2.0 * 3.14159265358979 * f / fs, al = std::sin (w) / (2.0 * q), c = std::cos (w);
        set ((float) (1 + al * A), (float) (-2 * c), (float) (1 - al * A), (float) (1 + al / A), (float) (-2 * c), (float) (1 - al / A));
    }
    void highpass (double fs, double f, double q = 0.7071)
    {
        const double w = 2.0 * 3.14159265358979 * f / fs, al = std::sin (w) / (2.0 * q), c = std::cos (w);
        set ((float) ((1 + c) / 2), (float) (-(1 + c)), (float) ((1 + c) / 2), (float) (1 + al), (float) (-2 * c), (float) (1 - al));
    }
    void lowpass (double fs, double f, double q = 0.7071)
    {
        const double w = 2.0 * 3.14159265358979 * f / fs, al = std::sin (w) / (2.0 * q), c = std::cos (w);
        set ((float) ((1 - c) / 2), (float) (1 - c), (float) ((1 - c) / 2), (float) (1 + al), (float) (-2 * c), (float) (1 - al));
    }
    void reset() { z1 = z2 = 0.f; }
};

struct Allpass
{
    DelayLine d; int len = 1;
    void init (int n) { len = std::max (1, n); d.init (len); }
    inline float process (float x, float g) { const float y = d.tap (len - 1); const float v = x + g * y; d.push (v); return y - g * v; }
};

// cambio de tono por dos granos con ventana (para el shimmer)
struct PitchShifter
{
    DelayLine d; float ph = 0.f, W = 4000.f;
    void init (double fs) { W = (float) (fs * 0.09); d.init ((int) W + 8); ph = 0.f; }
    void clear() { d.clear(); ph = 0.f; }
    inline float process (float x, float ratio)
    {
        d.push (x);
        ph += (1.f - ratio) / W; ph -= std::floor (ph);
        float p2 = ph + 0.5f; p2 -= std::floor (p2);
        const float w1 = 0.5f - 0.5f * std::cos (6.2831853f * ph), w2 = 0.5f - 0.5f * std::cos (6.2831853f * p2);
        return d.tapF (ph * W + 1.f) * w1 + d.tapF (p2 * W + 1.f) * w2;
    }
};

class Reverb
{
public:
    void prepare (double sampleRate);
    void reset();
    void setParams (const Params& p);
    void setVoicing (const Voicing& v) { V = v; dirty = 1; }      // solo para ajuste / pruebas
    void process (float& l, float& r);           // un par de muestras
private:
    void updateDerived();
    double fs = 48000.0; Params P; Voicing V;
    // linea de predelay y deteccion para la puerta
    DelayLine preL, preR; float preSamples = 0.f;
    Allpass apA[4], apB[4];
    DelayLine line[kLines]; float baseLen[kLines] {}, curLen[kLines] {};
    OnePole f1[kLines], f2[kLines], f3[kLines];
    float g[kLines][4] {};
    float lfoPh[kLines] {}; float lfoInc = 0.f, modSamples = 0.f;
    float fbSig[2] {};
    PitchShifter psL, psR; DelayLine fbDelL, fbDelR;
    Biquad curve[2][kCurve], hp[2], lp[2], fbLp[2][2], fbHp[2][2];
    float sizeSm = 1.f;
    // puerta 80s
    bool gateOpen = false; float gateTime = 0.f, gateGain = 0.f, attackGain = 0.f; float envIn = 0.f;
    float wetGain = 1.f; int dirty = 1;
    float aLo = 0.f, aMid = 0.f, aHi = 0.f;
    unsigned noise = 1u;
};
}
