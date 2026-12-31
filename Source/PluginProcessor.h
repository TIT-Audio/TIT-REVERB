#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include "TitReverbCore.h"

// controles que se ven en cada modo (los demas desaparecen de la interfaz)
struct ParamLabel { const char* id; const char* label; };
const std::vector<ParamLabel>& controlsForMode (int mode);

class TitReverbProcessor : public juce::AudioProcessor
{
public:
    TitReverbProcessor();
    void prepareToPlay (double sr, int) override { rev[0].prepare (sr); rev[1].prepare (sr); fs = sr; lastKey.fill (-1e9f); }
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout& l) const override
    { return l.getMainOutputChannelSet() == l.getMainInputChannelSet() && (l.getMainOutputChannelSet() == juce::AudioChannelSet::stereo() || l.getMainOutputChannelSet() == juce::AudioChannelSet::mono()); }
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }
    const juce::String getName() const override { return "TIT REVERB"; }
    bool acceptsMidi() const override { return false; }
    bool producesMidi() const override { return false; }
    double getTailLengthSeconds() const override { return 15.0; }
    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram (int) override {}
    const juce::String getProgramName (int) override { return {}; }
    void changeProgramName (int, const juce::String&) override {}
    void getStateInformation (juce::MemoryBlock&) override;
    void setStateInformation (const void*, int) override;

    juce::AudioProcessorValueTreeState apvts;
    static juce::AudioProcessorValueTreeState::ParameterLayout layout();

    // ---- presets ----
    void applyModeDefaults (int mode);                 // deja los mandos del modo en sus valores de fabrica
    juce::StringArray factoryPresetNames() const;
    juce::StringArray userPresetNames() const;
    bool loadPreset (const juce::String& name);        // de fabrica o de usuario
    bool savePreset (const juce::String& name);        // guarda en la carpeta de usuario
    bool deleteUserPreset (const juce::String& name);
    juce::String currentPresetName() const { return apvts.state.getProperty ("preset").toString(); }
    juce::String startupPresetName() const;
    void setStartupPreset (const juce::String& name);  // "" = arrancar con los valores de fabrica del modo Air
    static juce::File presetFolder();

private:
    void setParam (const char* id, float v);
    titrev::Params currentParams() const;
    titrev::Reverb rev[2];
    double fs = 48000.0; int lastMode = -1; std::array<float, 40> lastKey {};
    juce::File settingsFile() const { return presetFolder().getParentDirectory().getChildFile ("startup.txt"); }
};
