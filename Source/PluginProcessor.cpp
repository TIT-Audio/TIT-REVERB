#include "PluginProcessor.h"
#include "PluginEditor.h"

using namespace titrev;

const std::vector<ParamLabel>& controlsForMode (int mode)
{
    static const std::vector<ParamLabel> t[kNumModes] = {
        /* 80s     */ { { "mix", "MIX" }, { "predelay", "PRE-DELAY" }, { "decay", "DECAY" }, { "gate", "GATE" }, { "attack", "ATTACK" }, { "modDepth", "CHORUS" }, { "width", "WIDTH" }, { "lowCut", "LOW CUT" }, { "highCut", "HIGH CUT" } },
        /* Air     */ { { "mix", "MIX" }, { "predelay", "PRE-DELAY" }, { "decay", "DECAY" }, { "bass", "LOW DECAY" }, { "damp", "HIGH DAMP" } },
        /* Plate   */ { { "mix", "MIX" }, { "predelay", "PRE-DELAY" }, { "decay", "DECAY" }, { "tBass", "BASS" }, { "tTreble", "TREBLE" }, { "lowCut", "LOW CUT" } },
        /* Chamber */ { { "mix", "MIX" }, { "chamber", "CHAMBER" }, { "mic", "MIC" }, { "position", "POSITION" }, { "predelay", "PRE-DELAY" }, { "decay", "DECAY" }, { "lowCut", "FILTER" }, { "tBass", "BASS" }, { "tMid", "MID" }, { "tTreble", "TREBLE" } },
        /* Hall    */ { { "mix", "MIX" }, { "predelay", "PRE-DELAY" }, { "decay", "DECAY" }, { "shape", "SHAPE" }, { "damp", "DAMPING" }, { "lowCut", "LOW CUT" } },
        /* Room    */ { { "mix", "MIX" }, { "predelay", "PRE-DELAY" }, { "decay", "DECAY" }, { "size", "SIZE" }, { "diffusion", "DIFFUSION" }, { "lowCut", "LOW CUT" }, { "highCut", "HIGH CUT" }, { "modDepth", "MOD" } },
        /* Shim    */ { { "mix", "MIX" }, { "shift", "SHIFT" }, { "feedback", "FEEDBACK" }, { "diffusion", "DIFFUSION" }, { "shimSize", "SIZE" }, { "lowCut", "LOW CUT" }, { "highCut", "HIGH CUT" }, { "modRate", "MOD RATE" }, { "modDepth", "MOD DEPTH" }, { "shimStereo", "MODE" } } };
    return t[juce::jlimit (0, kNumModes - 1, mode)];
}

namespace
{
juce::String msText (float v, int) { return juce::String (v, v < 10.f ? 1 : 0) + " ms"; }
juce::String secText (float v, int) { return juce::String (v, v < 10.f ? 2 : 1) + " s"; }
juce::String multText (float v, int) { return "x" + juce::String (v, 2); }
juce::String hzText (float v, int) { return v < 1000.f ? juce::String ((int) v) + " Hz" : juce::String (v / 1000.f, 1) + " kHz"; }
juce::String dbText (float v, int) { return (v > 0.f ? "+" : "") + juce::String (v, 1) + " dB"; }
juce::String pctText (float v, int) { return juce::String ((int) std::round (v * 100.f)) + " %"; }
juce::String stText (float v, int) { return (v > 0.f ? "+" : "") + juce::String (v, 2) + " st"; }
float num (const juce::String& t) { return (float) t.replace (",", ".").retainCharacters ("0123456789.-+").getDoubleValue(); }
}

juce::AudioProcessorValueTreeState::ParameterLayout TitReverbProcessor::layout()
{
    using namespace juce;
    using A = AudioParameterFloat;
    std::vector<std::unique_ptr<RangedAudioParameter>> p;
    auto f = [&] (const char* id, const char* name, NormalisableRange<float> r, float def, String (*txt) (float, int), float (*fromTxt) (const String&) = nullptr)
    {
        auto at = AudioParameterFloatAttributes().withStringFromValueFunction (txt);
        if (fromTxt) at = at.withValueFromStringFunction ([fromTxt] (const String& s) { return fromTxt (s); });
        p.push_back (std::make_unique<A> (ParameterID { id, 1 }, name, r, def, at));
    };
    StringArray modes; for (int i = 0; i < kNumModes; ++i) modes.add (kModeNames[i]);
    p.push_back (std::make_unique<AudioParameterChoice> (ParameterID { "mode", 1 }, "Mode", modes, (int) Hall));
    f ("mix", "Mix", { 0.f, 1.f, 0.001f }, 0.35f, pctText, [] (const String& s) { return jlimit (0.f, 1.f, num (s) / 100.f); });
    f ("predelay", "Pre-delay", { 0.f, 250.f, 0.1f, 0.6f }, 40.f, msText, [] (const String& s) { return num (s); });
    f ("decay", "Decay", { 0.1f, 15.f, 0.01f, 0.45f }, 2.91f, secText, [] (const String& s) { return num (s); });
    f ("bass", "Low decay", { 0.5f, 2.f, 0.01f }, 1.f, multText, [] (const String& s) { return num (s); });
    f ("damp", "High damp", { 0.25f, 2.f, 0.01f }, 1.f, multText, [] (const String& s) { return num (s); });
    f ("size", "Size", { 0.5f, 2.f, 0.01f }, 1.f, multText, [] (const String& s) { return num (s); });
    f ("shimSize", "Shim size", { 0.f, 1.f, 0.01f }, 0.5f, [] (float v, int) { return String (v, 2); }, [] (const String& s) { return num (s); });
    f ("diffusion", "Diffusion", { 0.f, 1.f, 0.001f }, 1.f, [] (float v, int) { return String (v, 2); }, [] (const String& s) { return num (s); });
    f ("modDepth", "Mod depth", { 0.f, 1.f, 0.001f }, 0.f, [] (float v, int) { return String (v, 2); }, [] (const String& s) { return num (s); });
    f ("modRate", "Mod rate", { 0.05f, 4.f, 0.01f, 0.5f }, 0.59f, [] (float v, int) { return String (v, 2) + " Hz"; }, [] (const String& s) { return num (s); });
    f ("lowCut", "Low cut", { 20.f, 1000.f, 1.f, 0.4f }, 20.f, hzText, [] (const String& s) { const float v = num (s); return s.containsIgnoreCase ("k") ? v * 1000.f : v; });
    f ("highCut", "High cut", { 1000.f, 20000.f, 1.f, 0.4f }, 20000.f, hzText, [] (const String& s) { const float v = num (s); return s.containsIgnoreCase ("k") ? v * 1000.f : v; });
    f ("gate", "Gate", { 0.f, 1500.f, 1.f, 0.5f }, 0.f, [] (float v, int) { return v < 1.f ? String ("auto") : String ((int) v) + " ms"; }, [] (const String& s) { return num (s); });
    f ("attack", "Attack", { 0.f, 100.f, 0.1f }, 0.f, msText, [] (const String& s) { return num (s); });
    f ("width", "Width", { 0.5f, 2.f, 0.01f }, 1.f, pctText, [] (const String& s) { return jlimit (0.5f, 2.f, num (s) / 100.f); });
    f ("shape", "Shape", { 0.f, 2.f, 0.01f }, 1.f, pctText, [] (const String& s) { return jlimit (0.f, 2.f, num (s) / 100.f); });
    f ("feedback", "Feedback", { 0.f, 0.95f, 0.001f }, 0.f, [] (float v, int) { return String (v, 3); }, [] (const String& s) { return num (s); });
    f ("shift", "Shift", { -12.f, 12.f, 0.01f }, 12.f, stText, [] (const String& s) { return num (s); });
    f ("tBass", "Bass", { -10.f, 10.f, 0.1f }, 0.f, dbText, [] (const String& s) { return num (s); });
    f ("tMid", "Mid", { -10.f, 10.f, 0.1f }, 0.f, dbText, [] (const String& s) { return num (s); });
    f ("tTreble", "Treble", { -10.f, 10.f, 0.1f }, 0.f, dbText, [] (const String& s) { return num (s); });
    f ("position", "Position", { 0.f, 1.f, 0.001f }, 1.f, [] (float v, int) { return v < 0.005f ? String ("MIN") : v > 0.995f ? String ("MAX") : String ((int) std::round (v * 100.f)) + " %"; },
       [] (const String& s) { return s.containsIgnoreCase ("min") ? 0.f : s.containsIgnoreCase ("max") ? 1.f : jlimit (0.f, 1.f, num (s) / 100.f); });
    p.push_back (std::make_unique<AudioParameterBool> (ParameterID { "wetOnly", 1 }, "Wet only", false));
    p.push_back (std::make_unique<AudioParameterChoice> (ParameterID { "shimStereo", 1 }, "Shim mode", StringArray { "Mono", "Stereo" }, 0));
    p.push_back (std::make_unique<AudioParameterChoice> (ParameterID { "chamber", 1 }, "Chamber", StringArray { "2", "4", "6", "7" }, 1));
    p.push_back (std::make_unique<AudioParameterChoice> (ParameterID { "mic", 1 }, "Mic", StringArray { "1", "2", "3", "4" }, 2));
    return { p.begin(), p.end() };
}

TitReverbProcessor::TitReverbProcessor()
    : AudioProcessor (BusesProperties().withInput ("Input", juce::AudioChannelSet::stereo(), true).withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "TITREVERB", layout())
{
    lastKey.fill (-1e9f);
    const auto s = startupPresetName();
    if (s.isNotEmpty()) loadPreset (s); else applyModeDefaults ((int) Hall);   // sin preset de arranque: empieza en Hall con sus valores
}

void TitReverbProcessor::setParam (const char* id, float v)
{
    if (auto* pr = apvts.getParameter (id)) { pr->beginChangeGesture(); pr->setValueNotifyingHost (pr->convertTo0to1 (v)); pr->endChangeGesture(); }
}

void TitReverbProcessor::applyModeDefaults (int mode)
{
    const auto v = voicingFor (mode);
    setParam ("mode", (float) mode);
    setParam ("predelay", v.basePredelay); setParam ("decay", v.baseDecay); setParam ("bass", 1.f); setParam ("damp", 1.f); setParam ("size", 1.f); setParam ("shimSize", 0.5f);
    setParam ("diffusion", mode == Shim ? 0.91f : v.baseDiffusion); setParam ("modDepth", mode == Shim ? 0.3f : 0.f); setParam ("modRate", mode == Shim ? 0.59f : 0.5f);
    setParam ("lowCut", 20.f); setParam ("highCut", mode == Shim || mode == Room ? 8000.f : 20000.f);
    setParam ("gate", 0.f); setParam ("attack", 0.f); setParam ("width", 1.f); setParam ("shape", 1.f); setParam ("feedback", 0.f); setParam ("shift", 12.f);
    setParam ("tBass", 0.f); setParam ("tMid", 0.f); setParam ("tTreble", 0.f); setParam ("shimStereo", 0.f); setParam ("chamber", 1.f); setParam ("mic", 2.f); setParam ("position", 1.f);
}

titrev::Params TitReverbProcessor::currentParams() const
{
    auto g = [this] (const char* id) { return apvts.getRawParameterValue (id)->load(); };
    Params p; p.mode = (int) g ("mode"); p.mix = g ("wetOnly") > 0.5f ? 1.f : g ("mix");   // WET ONLY: solo la reverb, sin senal seca
    p.predelayMs = g ("predelay"); p.decay = g ("decay"); p.bass = g ("bass"); p.damp = g ("damp");
    p.size = p.mode == Shim ? g ("shimSize") : g ("size"); p.diffusion = g ("diffusion"); p.modDepth = g ("modDepth"); p.modRate = g ("modRate");
    p.lowCutHz = g ("lowCut"); p.highCutHz = g ("highCut"); p.gateMs = g ("gate"); p.attackMs = g ("attack"); p.width = g ("width"); p.earlyMul = g ("shape");
    p.feedback = g ("feedback"); p.shift = g ("shift"); p.stereoShim = g ("shimStereo") > 0.5f;
    if (p.mode == Chamber)
    {   // Chamber: 2 / 4 / 6 / 7 (tiempo de caida medido) y micro 1..4 (color)
        // medido con una voz (audio seco VOX) en las 4 chambers: tiempo de caida, color de cada chamber y color de cada micro respecto al micro 3
        static const float cm[4] = { 0.896f, 0.882f, 1.061f, 1.344f };
        static const float base5[4][5] = { { -0.1f, 2.5f, 3.2f, 4.4f, 3.8f }, { 1.8f, 3.6f, 3.0f, 3.0f, 2.6f }, { 1.6f, 4.3f, 2.6f, 0.7f, -0.5f }, { -3.2f, -0.4f, -0.2f, 2.0f, 7.5f } };   // dB en 100-300, 300-1k, 1-3k, 3-8k, 8-16k
        static const float mic5[4][4][5] = {
            { { -0.6f, -1.2f, -0.9f, 0.8f, 2.2f }, { -3.3f, -0.7f, -0.8f, 0.1f, -3.5f }, { 0, 0, 0, 0, 0 }, { -3.2f, -1.6f, -1.8f, 0.5f, 2.8f } },
            { { -1.9f, 0.8f, 0.8f, 0.8f, 0.6f }, { -2.7f, 1.0f, 1.1f, 0.9f, -2.6f }, { 0, 0, 0, 0, 0 }, { -4.5f, -0.5f, -0.6f, 0.3f, 1.9f } },
            { { -0.3f, -0.6f, -0.3f, -0.5f, 0.f }, { -1.8f, 0.2f, 0.6f, 0.1f, -1.7f }, { 0, 0, 0, 0, 0 }, { -1.9f, -1.1f, -0.4f, 0.f, 5.3f } },
            { { 0.5f, 3.7f, 1.1f, -0.5f, -5.2f }, { 10.f, 5.4f, 2.1f, -1.3f, -5.8f }, { 0, 0, 0, 0, 0 }, { 0.7f, 3.3f, 0.9f, -0.7f, -3.2f } } };
        const int ch = juce::jlimit (0, 3, (int) g ("chamber")), mc = juce::jlimit (0, 3, (int) g ("mic"));
        p.decay *= cm[ch];
        float d5[5]; for (int k = 0; k < 5; ++k) d5[k] = base5[ch][k] + mic5[ch][mc][k];
        const float c9[kCurve] = { 0.5f * d5[0], d5[0], d5[0], d5[1], 0.5f * (d5[1] + d5[2]), d5[2], d5[3], d5[3], d5[4] };
        for (int k = 0; k < kCurve; ++k) p.curveDb[k] += 0.67f * c9[k];   // las bandas de octava se solapan: 0.67 da el cambio medido
        {   // POSITION (deslizador minimum..maximum): hacia MIN algo mas de directo y primeras reflexiones, inicio ~7 ms antes, algo mas de graves y agudos (medido con impulsos y con voz; con voz el efecto es pequeno)
            const float d = 1.f - juce::jlimit (0.f, 1.f, g ("position"));
            static const float pc[kCurve] = { 0.7f, 2.0f, 0.4f, 0.2f, 0.2f, 0.7f, 0.4f, 0.4f, 0.8f };   // con voz el efecto es mucho menor que con impulsos
            const float cd = std::pow (d, 2.1f);
            for (int k = 0; k < kCurve; ++k) p.curveDb[k] += pc[k] * cd;
            p.earlyMul *= std::pow (10.f, 4.f * std::pow (d, 2.2f) / 20.f);
            p.predelayMs = std::max (0.f, p.predelayMs - 7.f * d);
            p.decay *= 1.f - 0.05f * d * d * d * d;
        }
    }
    const float tb = g ("tBass"), tm = g ("tMid"), tt = g ("tTreble");
    static const float wb[kCurve] = { 1, 1, 0.6f, 0, 0, 0, 0, 0, 0 }, wm[kCurve] = { 0, 0, 0, 0.7f, 1, 0.7f, 0, 0, 0 }, wt[kCurve] = { 0, 0, 0, 0, 0, 0, 0.6f, 1, 1 };
    for (int k = 0; k < kCurve; ++k) p.curveDb[k] += tb * wb[k] + tm * wm[k] + tt * wt[k];
    return p;
}

void TitReverbProcessor::processBlock (juce::AudioBuffer<float>& b, juce::MidiBuffer&)
{
    juce::ScopedNoDenormals nd;
    const int n = b.getNumSamples(), nc = juce::jmin (2, b.getNumChannels()); if (nc < 1 || n < 1) return;
    const auto p = currentParams();
    std::array<float, 40> key {}; int i = 0;
    for (float v : { (float) p.mode, p.mix, p.predelayMs, p.decay, p.bass, p.damp, p.size, p.diffusion, p.modDepth, p.modRate, p.lowCutHz, p.highCutHz, p.gateMs, p.attackMs, p.width, p.earlyMul, p.feedback, p.shift, p.stereoShim ? 1.f : 0.f }) key[(size_t) i++] = v;
    for (int k = 0; k < kCurve; ++k) key[(size_t) i++] = p.curveDb[k];
    if (key != lastKey)
    {
        if (p.mode != lastMode) { rev[0].reset(); rev[1].reset(); lastMode = p.mode; }
        for (auto& r : rev) r.setParams (p);
        lastKey = key;
    }
    float* l = b.getWritePointer (0); float* r = nc > 1 ? b.getWritePointer (1) : nullptr;
    for (int s = 0; s < n; ++s)
    {
        float a = l[s], c = r != nullptr ? r[s] : l[s];
        rev[0].process (a, c); l[s] = a; if (r != nullptr) r[s] = c;
    }
}

// ---------------- presets ----------------
juce::File TitReverbProcessor::presetFolder()
{
    return juce::File::getSpecialLocation (juce::File::userApplicationDataDirectory).getChildFile ("TIT Audio").getChildFile ("TIT REVERB").getChildFile ("Presets");
}
juce::StringArray TitReverbProcessor::factoryPresetNames() const
{
    juce::StringArray s; for (int i = 0; i < kNumModes; ++i) s.add (juce::String (kModeNames[i]) + " (default)"); return s;
}
juce::StringArray TitReverbProcessor::userPresetNames() const
{
    juce::StringArray s; for (auto& f : presetFolder().findChildFiles (juce::File::findFiles, false, "*.titrev")) s.add (f.getFileNameWithoutExtension());
    s.sort (true); return s;
}
bool TitReverbProcessor::loadPreset (const juce::String& name)
{
    const auto fac = factoryPresetNames();
    const int fi = fac.indexOf (name);
    if (fi >= 0) { const float mix = apvts.getRawParameterValue ("mix")->load(); applyModeDefaults (fi); setParam ("mix", mix); apvts.state.setProperty ("preset", name, nullptr); return true; }
    auto f = presetFolder().getChildFile (name + ".titrev");
    if (! f.existsAsFile()) return false;
    if (auto x = juce::XmlDocument::parse (f))
    {
        auto vt = juce::ValueTree::fromXml (*x);
        for (int i = 0; i < vt.getNumChildren(); ++i)
        {
            auto c = vt.getChild (i); const auto id = c.getProperty ("id").toString();
            if (auto* pr = apvts.getParameter (id)) { pr->beginChangeGesture(); pr->setValueNotifyingHost (pr->convertTo0to1 ((float) c.getProperty ("value"))); pr->endChangeGesture(); }
        }
        apvts.state.setProperty ("preset", name, nullptr); return true;
    }
    return false;
}
bool TitReverbProcessor::savePreset (const juce::String& name0)
{
    const auto name = juce::File::createLegalFileName (name0.trim()); if (name.isEmpty()) return false;
    juce::ValueTree vt ("PRESET");
    for (auto* pr : getParameters())
        if (auto* rp = dynamic_cast<juce::RangedAudioParameter*> (pr))
        { juce::ValueTree c ("PARAM"); c.setProperty ("id", rp->paramID, nullptr); c.setProperty ("value", rp->convertFrom0to1 (rp->getValue()), nullptr); vt.appendChild (c, nullptr); }
    presetFolder().createDirectory();
    if (! presetFolder().getChildFile (name + ".titrev").replaceWithText (vt.toXmlString())) return false;
    apvts.state.setProperty ("preset", name, nullptr); return true;
}
bool TitReverbProcessor::deleteUserPreset (const juce::String& name) { return presetFolder().getChildFile (name + ".titrev").deleteFile(); }
juce::String TitReverbProcessor::startupPresetName() const { return settingsFile().existsAsFile() ? settingsFile().loadFileAsString().trim() : juce::String(); }
void TitReverbProcessor::setStartupPreset (const juce::String& name)
{
    if (name.isEmpty()) settingsFile().deleteFile();
    else { settingsFile().getParentDirectory().createDirectory(); settingsFile().replaceWithText (name); }
}

juce::AudioProcessorEditor* TitReverbProcessor::createEditor() { return new TitReverbEditor (*this); }
void TitReverbProcessor::getStateInformation (juce::MemoryBlock& d) { if (auto x = apvts.copyState().createXml()) copyXmlToBinary (*x, d); }
void TitReverbProcessor::setStateInformation (const void* d, int s) { if (auto x = getXmlFromBinary (d, s)) apvts.replaceState (juce::ValueTree::fromXml (*x)); }
juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new TitReverbProcessor(); }
