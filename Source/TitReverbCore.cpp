#include <cstdlib>
#include "TitReverbCore.h"

namespace titrev
{
Voicing voicingFor (int mode)
{
    Voicing v {};
    v.width = 1.f; v.sizeScale = 1.f; v.baseDiffusion = 1.f; v.modDepth = 0.f; v.modRate = 0.5f; v.earlyLevel = 0.f; v.earlyScale = 1.f; v.outGainDb = 0.f;
    auto set = [&v] (const float* rtb, const float* curve, float early, float pre, float decay, float ss)
    { std::memcpy (v.rtBand, rtb, sizeof v.rtBand); std::memcpy (v.curveDb, curve, sizeof v.curveDb); v.earlyLevel = early; v.basePredelay = pre; v.baseDecay = decay; v.sizeScale = ss; };
    // valores medidos / ajustados contra las medidas de cada referencia (ver README)
    switch (mode)
    {
        case M80s: { const float r[4] = { 1.853f, 0.579f, 1.227f, 0.775f }, c[kCurve] = { -16.66f, -8.47f, 6.47f, -1.48f, 2.21f, 0.98f, -1.70f, 1.70f, -3.52f }; set (r, c, 0.1434f, 34.0f, 0.461f, 0.60f);  break; }
        case Air: { const float r[4] = { 0.977f, 1.068f, 1.124f, 0.396f }, c[kCurve] = { -3.84f, -4.38f, -3.76f, -4.10f, -3.89f, -3.66f, -3.43f, 0.99f, -18.88f }; set (r, c, 0.1277f, 40.7f, 2.910f, 1.00f);  v.outGainDb = 4.f; break; }
        case Plate: { const float r[4] = { 1.034f, 1.078f, 1.115f, 0.372f }, c[kCurve] = { 1.21f, 3.33f, 1.53f, -2.92f, 0.20f, -0.64f, -1.78f, -4.07f, -10.59f }; set (r, c, 0.0684f, 22.9f, 3.04f, 0.80f);  break; }
        case Chamber: { const float r[4] = { 0.767f, 1.062f, 3.756f, 0.223f }, c[kCurve] = { 0.66f, -3.15f, 7.72f, -3.27f, 0.91f, 1.27f, -1.96f, 0.24f, -19.96f }; set (r, c, 0.0607f, 5.0f, 2.930f, 1.00f);  break; }
        case Hall: { const float r[4] = { 1.110f, 0.914f, 1.584f, 0.374f }, c[kCurve] = { -23.04f, -12.41f, -7.88f, -5.70f, -4.11f, -3.68f, -4.17f, -4.99f, -5.73f }; set (r, c, 0.1000f, 8.3f, 2.000f, 1.40f);  break; }
        case Room: { const float r[4] = { 1.003f, 1.055f, 1.068f, 0.694f }, c[kCurve] = { -1.17f, -1.61f, 2.20f, -0.64f, 0.30f, 0.08f, -0.04f, -0.30f, 0.83f }; set (r, c, 0.2700f, 9.2f, 1.980f, 1.20f); v.outGainDb = -0.5f; break; }
        default: { const float r[4] = { 1.069f, 0.975f, 0.85f, 1.70f }, c[kCurve] = { -5.68f, -3.61f, -8.27f, -5.13f, -4.34f, -5.65f, -6.10f, -5.70f, -8.20f }; set (r, c, 0.4976f, 0.0f, 7.950f, 1.00f); v.modDepth = 0.3f; v.modRate = 0.59f; v.outGainDb = 3.5f; break; }
    }
    return v;
}

static const float kLineMs[kLines] = { 17.3f, 20.9f, 23.7f, 26.9f, 29.9f, 33.1f, 36.7f, 40.3f, 43.9f, 47.9f, 52.1f, 56.3f, 61.1f, 66.1f, 71.3f, 77.3f };
static const float kApA[4] = { 1.3f, 2.1f, 3.3f, 4.9f }, kApB[4] = { 1.5f, 2.5f, 3.7f, 5.3f };
static const float kEarlyA[8] = { 2.3f, 5.1f, 8.7f, 12.9f, 17.3f, 23.1f, 29.5f, 36.9f }, kEarlyB[8] = { 3.1f, 6.3f, 10.1f, 15.3f, 20.9f, 26.7f, 33.3f, 41.1f };
static const float kEarlyG[8] = { 1.f, -0.85f, 0.75f, -0.65f, 0.55f, -0.47f, 0.4f, -0.33f };

// realimentacion del Shim: la ganancia util es muy pequena (el bucle casi no tiene perdidas); se ajusto contra las colas medidas
static const float kShimMonoRatio = 22.f;

// Shim: relacion del tiempo de caida con el mando Size (medido: 0.07 -> 0.34, 0.5 -> 1, 0.71 -> 1.13)
static float shimSizeRatio (float s)
{
    static const float x[5] = { 0.f, 0.07f, 0.5f, 0.71f, 1.f }, y[5] = { 0.2f, 0.336f, 1.f, 1.127f, 1.3f };
    s = std::min (1.f, std::max (0.f, s));
    for (int i = 0; i < 4; ++i) if (s <= x[i + 1]) return y[i] + (y[i + 1] - y[i]) * (s - x[i]) / (x[i + 1] - x[i]);
    return y[4];
}

void Reverb::prepare (double sampleRate)
{
    fs = sampleRate;
    const int maxPre = (int) (0.6 * fs);
    preL.init (maxPre); preR.init (maxPre);
    for (int i = 0; i < 4; ++i) { apA[i].init ((int) (kApA[i] * 0.001 * fs)); apB[i].init ((int) (kApB[i] * 0.001 * fs)); }
    for (int i = 0; i < kLines; ++i) line[i].init ((int) (kLineMs[i] * 0.001 * fs * 4.0 * 2.0) + (int) (0.02 * fs));
    psL.init (fs); psR.init (fs); fbDelL.init ((int) (0.8 * fs)); fbDelR.init ((int) (0.8 * fs));
    const double c = 2.0 * 3.14159265358979 / fs;
    aLo = (float) (1.0 - std::exp (-c * 300.0)); aMid = (float) (1.0 - std::exp (-c * 1200.0)); aHi = (float) (1.0 - std::exp (-c * 4000.0));
    reset(); dirty = 1;
}

void Reverb::reset()
{
    preL.clear(); preR.clear();
    for (auto& a : apA) a.d.clear();
    for (auto& a : apB) a.d.clear();
    for (int i = 0; i < kLines; ++i) { line[i].clear(); f1[i] = f2[i] = f3[i] = OnePole(); lfoPh[i] = (float) i * 0.7853981f; }
    psL.clear(); psR.clear(); fbDelL.clear(); fbDelR.clear(); fbSig[0] = fbSig[1] = 0.f; for (auto& c : fbLp) for (auto& q : c) q.z1 = q.z2 = 0.f; for (auto& c : fbHp) for (auto& q : c) q.z1 = q.z2 = 0.f;
    for (int c = 0; c < 2; ++c) { for (auto& b : curve[c]) b.reset(); hp[c].reset(); lp[c].reset(); }
    gateOpen = false; gateTime = 0.f; gateGain = 0.f; attackGain = 0.f; envIn = 0.f; preSamples = -1.f;
}

void Reverb::setParams (const Params& p) { P = p; V = voicingFor (p.mode); dirty = 1; }

void Reverb::updateDerived()
{
    dirty = 0;
    float decay = std::max (0.05f, P.decay);
    if (P.mode == Hall)
    {   // en Hall el mando va en las mismas unidades que el Time de la referencia (medido: 0.95 -> RT 2.34 s, 2.0 -> 4.03, 2.28 -> 4.31, 9.6 -> 13.63)
        static const float tx[4] = { 0.95f, 2.0f, 2.28f, 9.6f }, ty[4] = { 2.34f, 4.03f, 4.31f, 13.63f };
        const float t = P.decay; float rtv;
        if (t <= tx[0]) rtv = ty[0] * (0.25f + 0.75f * std::max (0.f, t) / tx[0]);
        else { int k = 0; while (k < 2 && t > tx[k + 1]) ++k; rtv = ty[k] + (ty[k + 1] - ty[k]) * (t - tx[k]) / (tx[k + 1] - tx[k]); }
        decay = std::max (0.1f, rtv);
    }
    float size = std::max (0.2f, P.size) * V.sizeScale;
    if (P.mode == Shim) { decay = V.baseDecay * shimSizeRatio (P.size); size = (0.6f + 0.8f * P.size) * V.sizeScale; }
    float fbMul[4] = { 1.f, 1.f, 1.f, 1.f };
    float plateMul[4] = { 1.f, 1.f, 1.f, 1.f };
    if (P.mode == Plate)
    {   // en Plate el mando va en segundos de RT total, igual que la regleta Reverb Time de la referencia (medido en 7 posiciones: min, 1, 2, 3, 4, 4.5, 5);
        // cada banda (125, 500, 2k, 8k) crece distinto: los graves se alargan mucho y los agudos casi nada
        static const float tt[7] = { 1.24f, 1.37f, 2.21f, 3.04f, 3.56f, 3.87f, 4.10f };
        static const float bt[4][7] = { { 0.81f, 0.98f, 2.02f, 3.34f, 4.33f, 4.72f, 5.11f }, { 0.85f, 1.02f, 2.22f, 3.28f, 3.85f, 4.18f, 4.43f },
                                        { 1.32f, 1.52f, 2.33f, 2.72f, 2.82f, 2.86f, 2.88f }, { 1.14f, 1.23f, 1.54f, 1.58f, 1.58f, 1.58f, 1.58f } };
        const float t = std::max (0.1f, P.decay);
        decay = 3.18f;   // decay interno que da la marca 3 (RT 3.04)
        for (int b = 0; b < 4; ++b)
        {
            float v;
            if (t <= tt[0]) v = bt[b][0] * t / tt[0];
            else if (t >= tt[6]) v = bt[b][6] + (bt[b][6] - bt[b][4]) / (tt[6] - tt[4]) * (t - tt[6]);
            else { int k = 0; while (k < 5 && t > tt[k + 1]) ++k; v = bt[b][k] + (bt[b][k + 1] - bt[b][k]) * (t - tt[k]) / (tt[k + 1] - tt[k]); }
            plateMul[b] = std::max (0.05f, v) / bt[b][3];
        }
    }
    if (P.mode == Shim)
    {   // medido: con feedback la cola se alarga (por bandas) con poco aumento de nivel; se reproduce alargando el tiempo de caida
        static const float xs[5] = { 0.f, 0.25f, 0.5f, 0.76f, 0.95f };
        static const float tab[4][5] = { { 1.f, 1.15f, 1.55f, 1.45f, 1.45f }, { 1.f, 1.21f, 1.54f, 1.75f, 1.75f }, { 1.f, 1.20f, 1.44f, 1.88f, 1.88f }, { 1.f, 1.15f, 1.32f, 1.82f, 1.82f } };
        const float fq = std::min (0.95f, std::max (0.f, P.feedback)); int k = 0; while (k < 3 && fq > xs[k + 1]) ++k;
        const float u = (fq - xs[k]) / (xs[k + 1] - xs[k]);
        const float wsh = std::max (0.6f, std::pow (std::min (1.f, std::fabs (P.shift) / 12.f), 0.25f));   // el alargamiento medido es con +12; con menos desplazamiento y en mono es menor
        static const float monoW[4] = { 0.65f, 0.55f, 0.20f, 0.20f };   // en mono el alargamiento medido es menor y sobre todo en graves
        for (int b = 0; b < 4; ++b) fbMul[b] = 1.f + (tab[b][k] + (tab[b][k + 1] - tab[b][k]) * u - 1.f) * wsh * (P.stereoShim ? 1.f : monoW[b]);
    }
    const float bandMul[4] = { P.bass, 1.f, std::sqrt (std::max (0.05f, P.damp)), std::max (0.05f, P.damp) };
    for (int i = 0; i < kLines; ++i)
    {
        curLen[i] = std::floor (kLineMs[i] * 0.001f * (float) fs * size + 0.5f);   // longitud entera: sin interpolacion no se apagan los agudos
        const float d = curLen[i] / (float) fs;
        for (int k = 0; k < 4; ++k)
        {
            const float rt = std::max (0.02f, decay * V.rtBand[k] * bandMul[k] * fbMul[k] * plateMul[k]);
            g[i][k] = std::pow (10.f, -3.f * d / rt);
        }
    }
    // modulacion
    const float md = (P.mode == Shim || P.mode == Room) ? P.modDepth : (P.modDepth > 0.f ? P.modDepth : V.modDepth);
    // modulacion minima interna (~1 cent) en todos los modos salvo 80s y Shim: reparte los modos de la cola y evita el vibrato metalico
    const float mdEff = P.mode == Shim ? 0.25f * md * (0.7f + md) * std::pow (std::max (0.02f, P.modRate) / 0.59f, 0.28f) : (P.mode == M80s ? md : std::max (md, 0.06f));   // Shim: el mando Mod Depth del original es mucho mas sutil (medido con un tono de 1 kHz)
    modSamples = mdEff * 0.004f * (float) fs;
    lfoInc = 6.2831853f * P.modRate / (float) fs;
    // curva de color + cortes
    for (int c = 0; c < 2; ++c)
    {
        for (int k = 0; k < kCurve; ++k) curve[c][k].peaking (fs, kCurveHz[k], 1.1, V.curveDb[k] + P.curveDb[k]);
        hp[c].highpass (fs, std::min (std::max (P.lowCutHz, 10.f), 2000.f));
        lp[c].lowpass (fs, std::min (std::max (P.highCutHz, 500.f), 0.45f * (float) fs));
    }
    for (int c = 0; c < 2; ++c) for (int q = 0; q < 2; ++q) fbLp[c][q].lowpass (fs, std::min (std::max (P.mode == Shim && P.highCutHz >= 7900.f ? 20000.f : P.highCutHz, 1000.f), 0.45f * (float) fs));   // el desplazamiento sube una octava cada vuelta: el corte agudo evita que se acumule
    for (int c = 0; c < 2; ++c) for (int q = 0; q < 2; ++q) fbHp[c][q].highpass (fs, 150.0);   // las componentes muy graves se mapean sobre si mismas al desplazar y se acumularian
    wetGain = dbToLin (V.outGainDb);
}

void Reverb::process (float& l, float& r)
{
    if (dirty) updateDerived();
    const float dry0 = l, dry1 = r;
    // predelay (con suavizado para que no haya saltos al moverlo)
    const float target = P.predelayMs * 0.001f * (float) fs;
    if (preSamples < 0.f) preSamples = target; else preSamples += 0.002f * (target - preSamples);
    preL.push (l); preR.push (r);
    float xl = preSamples < 1.f ? l : preL.tapF (preSamples - 1.f), xr = preSamples < 1.f ? r : preR.tapF (preSamples - 1.f);

    // puerta del modo 80s: se dispara con la entrada ya retrasada
    float gateMul = 1.f;
    if (P.mode == M80s)
    {
        const float lvl = std::max (std::fabs (xl), std::fabs (xr));
        const float cutMs = 0.86f * std::max (0.05f, P.decay) * 1000.f;                 // corte propio de la cola, medido (~0.86 x TIME)
        const float gms = P.gateMs > 0.f ? std::min (P.gateMs, cutMs) : cutMs;
        if (lvl > 0.003f) { if (! gateOpen) { gateOpen = true; attackGain = 0.f; } gateTime = 0.f; }
        if (gateOpen) { gateTime += 1000.f / (float) fs; if (gateTime > gms) gateOpen = false; }
        const float step = 1.f / (0.002f * (float) fs);
        gateGain += gateOpen ? step : -step; gateGain = std::min (1.f, std::max (0.f, gateGain));
        if (gateOpen && P.attackMs > 0.5f) attackGain = std::min (1.f, attackGain + 1000.f / ((float) fs * P.attackMs)); else if (gateOpen) attackGain = 1.f;
        gateMul = gateGain * (P.attackMs > 0.5f ? attackGain : 1.f);
    }

    // difusion de entrada
    const float ag = 0.62f * P.diffusion;
    float ia = xl, ib = xr;
    for (int i = 0; i < 4; ++i) { ia = apA[i].process (ia, ag); ib = apB[i].process (ib, ag); }
    const float inGain = 0.318f;

    // lectura de las lineas (con modulacion)
    float y[kLines], sum = 0.f;
    for (int i = 0; i < kLines; ++i)
    {
        lfoPh[i] += lfoInc * (1.f + 0.07f * (float) i); if (lfoPh[i] > 6.2831853f) lfoPh[i] -= 6.2831853f;
        const float dl = std::max (2.f, curLen[i] + modSamples * std::sin (lfoPh[i]));
        const float x = line[i].tapF (dl - 1.f);
        const float lo = f1[i].lp (x, aLo), m1 = f2[i].lp (x, aMid), m2 = f3[i].lp (x, aHi);
        y[i] = g[i][0] * lo + g[i][1] * (m1 - lo) + g[i][2] * (m2 - m1) + g[i][3] * (x - m2);
        sum += y[i];
    }
    const float s2 = sum * (2.f / (float) kLines);
    for (int i = 0; i < kLines; ++i)
    {
        const float in = (i & 1 ? ib : ia) * inGain + (i & 1 ? fbSig[1] : fbSig[0]);
        line[i].push (y[i] - s2 + in);
    }

    // salida estereo: dos filas ortogonales de Hadamard
    static float ra[kLines], rb[kLines]; static bool rowsInit = false;
    if (! rowsInit) { for (int i = 0; i < kLines; ++i) { ra[i] = (i & 1) ? -1.f : 1.f; rb[i] = (i & 2) ? -1.f : 1.f; } rowsInit = true; }
    float oa = 0.f, ob = 0.f;
    for (int i = 0; i < kLines; ++i) { oa += ra[i] * y[i]; ob += rb[i] * y[i]; }
    const float sc = 0.3536f;
    float wl = oa * sc, wr = (ob * V.width + oa * (1.f - V.width)) * sc;
    if (P.mode == Shim && ! P.stereoShim) { const float c = 0.21f; wr = c * wl + std::sqrt (1.f - c * c) * wr; }   // Shim mono: canales mas parecidos

    // realimentacion con cambio de tono (Shim)
    if (P.mode == Shim)
    {
        const float ratio = std::pow (2.f, P.shift / 12.f);
        float a, b;
        if (P.stereoShim) { a = psL.process (wl, ratio); b = psR.process (wr, ratio); }
        else { a = b = psL.process (0.5f * (wl + wr), ratio); }
        const float fq = std::min (0.95f, std::max (0.f, P.feedback));
        static const float xs[5] = { 0.f, 0.25f, 0.5f, 0.76f, 0.95f }, ys[5] = { 0.f, 0.022f, 0.080f, 0.092f, 0.098f };
        const float mr = 1.5f;   // en mono el original realimenta mas fuerte que en estereo (medido)
        int k = 0; while (k < 3 && fq > xs[k + 1]) ++k;
        const float fb = (ys[k] + (ys[k + 1] - ys[k]) * (fq - xs[k]) / (xs[k + 1] - xs[k])) * (P.stereoShim ? 1.f : mr)
                          * std::min (1.f, std::max (0.25f, std::pow (std::fabs (P.shift) / 12.f, 1.5f)));
        { const float latMs = 250.f; /* retardo del bucle: el shimmer del original tarda en aparecer (medido) */ fbDelL.push (a); fbDelR.push (b); const float d = std::max (1.f, latMs * 0.001f * (float) fs); a = fbDelL.tapF (d); b = fbDelR.tapF (d); }
        a = fbHp[0][1].process (fbHp[0][0].process (fbLp[0][1].process (fbLp[0][0].process (a)))); b = fbHp[1][1].process (fbHp[1][0].process (fbLp[1][1].process (fbLp[1][0].process (b))));
        auto clip = [] (float v) { return v > 2.f ? 2.f : v < -2.f ? -2.f : v; };
        fbSig[0] = clip (a * fb); fbSig[1] = clip (b * fb);
    }

    if (V.earlyLevel > 0.f)
    {   // primeras reflexiones: dan el comienzo rapido de la respuesta (ataque) antes de que llegue la cola
        float ea = 0.f, eb = 0.f; const float es = std::max (0.3f, P.size) * V.earlyScale;
        for (int t = 0; t < 8; ++t)
        {
            ea += kEarlyG[t] * preL.tapF (std::max (0.f, preSamples + kEarlyA[t] * es * 0.001f * (float) fs - 1.f));
            eb += kEarlyG[t] * preR.tapF (std::max (0.f, preSamples + kEarlyB[t] * es * 0.001f * (float) fs - 1.f));
        }
        wl += ea * V.earlyLevel * P.earlyMul; wr += eb * V.earlyLevel * P.earlyMul;
    }
    if (P.width != 1.f) { const float m = 0.5f * (wl + wr), sd = 0.5f * (wl - wr) * P.width; wl = m + sd; wr = m - sd; }
    wl *= gateMul * wetGain; wr *= gateMul * wetGain;
    for (int k = 0; k < kCurve; ++k) { if (std::fabs (V.curveDb[k] + P.curveDb[k]) > 0.02f) { wl = curve[0][k].process (wl); wr = curve[1][k].process (wr); } }
    if (P.lowCutHz > 21.f) { wl = hp[0].process (wl); wr = hp[1].process (wr); }
    if (P.highCutHz < (P.mode == Shim ? 7900.f : 19500.f)) { wl = lp[0].process (wl); wr = lp[1].process (wr); }   // Shim: la curva de color ya lleva el High Cut de fabrica (8 kHz) del original; solo filtra de mas por debajo
    l = dry0 * (1.f - P.mix) + wl * P.mix;
    r = dry1 * (1.f - P.mix) + wr * P.mix;
}
}
