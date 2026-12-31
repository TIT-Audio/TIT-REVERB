// Prueba offline del motor: estabilidad, tiempos de caida frente a lo medido, retardo inicial, corte de la puerta 80s y estabilidad del shimmer.
#include <string>
#include <algorithm>
#include "../Source/TitReverbCore.h"
#include <cmath>
#include <cstdio>
#include <vector>
using namespace titrev;
static int fails = 0;
static void check (bool ok, const char* name, double v, double lo, double hi) { std::printf ("%-34s %9.3f  [%g..%g]  %s\n", name, v, lo, hi, ok ? "ok" : "FALLA"); if (! ok) ++fails; }
static void chk (const char* name, double v, double lo, double hi) { check (v >= lo && v <= hi, name, v, lo, hi); }

struct Res { std::vector<float> l, r; };
static Res run (Params p, double seconds, bool setDefaults = true)
{
    const Voicing v = voicingFor (p.mode);
    if (setDefaults) { p.decay = v.baseDecay; p.predelayMs = v.basePredelay; p.diffusion = v.baseDiffusion; p.size = p.mode == Shim ? 0.5f : 1.f; }
    p.mix = 1.f;
    Reverb rv; rv.prepare (48000.0); rv.setParams (p);
    const size_t N = (size_t) (seconds * 48000); Res o; o.l.resize (N); o.r.resize (N);
    for (size_t i = 0; i < N; ++i) { float l = i == 0 ? 1.f : 0.f, r = l; rv.process (l, r); o.l[i] = l; o.r[i] = r; }
    return o;
}
static double onsetMs (const Res& x)
{
    double pk = 0; for (float s : x.l) pk = std::max (pk, (double) std::fabs (s));
    for (size_t i = 0; i < x.l.size(); ++i) if (std::fabs (x.l[i]) > 0.1 * pk) return i / 48.0;
    return -1;
}
// tiempo de caida total (T20 extrapolado a 60 dB) por integracion de Schroeder
static double rt (const Res& x)
{
    std::vector<double> e (x.l.size()); double acc = 0;
    for (size_t i = x.l.size(); i-- > 0;) { acc += (double) x.l[i] * x.l[i] + (double) x.r[i] * x.r[i]; e[i] = acc; }
    auto t = [&] (double db) { for (size_t i = 0; i < e.size(); ++i) if (10 * std::log10 (e[i] / e[0] + 1e-30) < db) return i / 48000.0; return -1.0; };
    const double a = t (-5), b = t (-25); return (b - a) * 3.0;
}
int main()
{
    struct T { Mode m; const char* n; double rtLo, rtHi, onLo, onHi; } tests[] = {
        { Air, "Air", 2.0, 3.4, 40, 46 }, { Plate, "Plate", 2.4, 3.6, 22, 28 }, { Chamber, "Chamber", 2.4, 3.4, 5, 10 },
        { Hall, "Hall", 2.5, 4.2, 8, 13 }, { Room, "Room", 1.5, 2.3, 8, 14 }, { M80s, "80s", 0.2, 0.9, 32, 40 } };
    for (auto& t : tests)
    {
        Params p; p.mode = t.m; if (t.m == Room) p.highCutHz = 8000.f;
        const Res x = run (p, 12.0);
        bool fin = true; for (size_t i = 0; i < x.l.size(); ++i) if (! std::isfinite (x.l[i]) || ! std::isfinite (x.r[i])) { fin = false; break; }
        check (fin, (std::string (t.n) + " finito").c_str(), fin, 1, 1);
        chk ((std::string (t.n) + " RT (s)").c_str(), rt (x), t.rtLo, t.rtHi);
        chk ((std::string (t.n) + " retardo inicial (ms)").c_str(), onsetMs (x), t.onLo, t.onHi);
    }
    // 80s: corte duro de la cola (la energia tras 0.45 s debe ser casi nula)
    { Params p; p.mode = M80s; const Res x = run (p, 3.0); double e = 0, e0 = 0; for (size_t i = 0; i < x.l.size(); ++i) { const double s = (double) x.l[i] * x.l[i]; (i > 48000 * 0.55 ? e : e0) += s; }
      chk ("80s cola tras 0.55 s (dB)", 10 * std::log10 (e / e0 + 1e-30), -400, -40); }
    // Shim: estable con realimentacion alta en mono y estereo, y la cola crece con ella
    double rtFb[2] {};
    for (int s = 0; s < 2; ++s)
        for (float fb : { 0.0f, 0.5f, 0.95f, 1.0f })
        {
            Params p; p.mode = Shim; p.shift = 12.f; p.feedback = fb; p.stereoShim = s == 1; p.highCutHz = 8000.f;
            const Res x = run (p, 30.0); double pk = 0; bool fin = true;
            for (size_t i = 0; i < x.l.size(); ++i) { if (! std::isfinite (x.l[i])) fin = false; pk = std::max (pk, (double) std::fabs (x.l[i])); }
            char nm[64]; std::snprintf (nm, sizeof nm, "Shim %s fb %.2f pico", s ? "estereo" : "mono", fb);
            check (fin && pk < 1.0, nm, pk, 0, 1);
            double e = 0; for (size_t i = 15 * 48000; i < 20 * 48000; ++i) e += (double) x.l[i] * x.l[i] + (double) x.r[i] * x.r[i];
            if (s == 1 && fb == 0.0f) rtFb[0] = 10 * std::log10 (e + 1e-30); if (s == 1 && fb == 0.5f) rtFb[1] = 10 * std::log10 (e + 1e-30);
        }
    chk ("Shim: cola 15-20 s fb0.5 vs 0 (dB)", rtFb[1] - rtFb[0], 25, 200);
    std::printf (fails ? "\n%d FALLOS\n" : "\nTODO OK\n", fails);
    return fails ? 1 : 0;
}
