#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_dsp/juce_dsp.h>
#include "Engine.h"

class SweepLabXLProcessor : public juce::AudioProcessor
{
public:
    SweepLabXLProcessor();
    ~SweepLabXLProcessor() override = default;

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout&) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    using AudioProcessor::processBlock;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return "SweepLabXL"; }
    bool acceptsMidi() const override { return true; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 2.0; }
    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram (int) override {}
    const juce::String getProgramName (int) override { return {}; }
    void changeProgramName (int, const juce::String&) override {}

    void getStateInformation (juce::MemoryBlock&) override;
    void setStateInformation (const void*, int) override;
    std::unique_ptr<juce::XmlElement> stateToXml();
    bool stateFromXml (const juce::XmlElement&);   // also reads SweepLab (.sweeplab) states into lanes 1

    juce::AudioProcessorValueTreeState apvts;

    //== macro assignments: each assignable parameter belongs to at most one macro, with a start/end range (0..1 of its travel)
    struct Assign
    {
        std::atomic<int> macro { -1 };
        std::atomic<float> lo { 0.0f }, hi { 1.0f };
    };
    std::vector<juce::RangedAudioParameter*> modParams;
    std::unique_ptr<Assign[]> assigns;
    std::unique_ptr<std::atomic<float>[]> effNorm;
    int modIndexOf (const juce::String& paramId) const;
    void assignToMacro (int modIndex, int macro);
    juce::String modDisplayName (int modIndex) const;
    void refreshDisplayValues();

    std::array<sl::MacroState, sl::numMacros> macros;
    void reverseFall();
    void fallTogether();

    //== copy / paste a lane (source + its filter + their LFOs). The clipboard is shared by every SweepLabXL in the session.
    void copyLane (int lane);
    bool canPaste (int lane) const;
    void pasteLane (int lane, bool withMacros);

    //== factory presets (Presets.cpp)
    struct FactoryPreset { const char* category; const char* name; };
    static const std::vector<FactoryPreset>& factoryPresets();
    void loadFactoryPreset (int index);

    //== display
    std::atomic<float> masterEffective { 0.0f };
    std::atomic<int> autoState { 0 };
    std::array<std::atomic<float>, sl::numModules> lfoPhase {}, lfoValue {};
    std::array<std::atomic<float>, sl::numLanes> lanePeak {};
    std::atomic<int> osNow { 0 };
    std::atomic<double> lastBpm { 120.0 };
    int editorWidth = 0;

    // used by the presets
    void setParam (const juce::String& id, float realValue);
    void resetToDefaults();
    void assignReal (const juce::String& id, int macro, float loReal, float hiReal);
    void setMacro (int k, const juce::String& name, float riseBeats, float fallBeats, float startAt = 0.0f);

private:
    static constexpr int chunk = 32;

    bool applyOversampling();
    void prepareEngines();
    void handleMidi (const juce::MidiMessage&);
    void startSweep();
    void releaseSweep();

    std::atomic<float>* raw (const juce::String& id) const { return apvts.getRawParameterValue (id); }

    struct ModIdx
    {
        std::vector<int> p, lfo;
        std::atomic<float>* on = nullptr; std::atomic<float>* shape = nullptr; std::atomic<float>* mode = nullptr;
        std::atomic<float>* t1 = nullptr; std::atomic<float>* t2 = nullptr;
        std::atomic<float>* a = nullptr; std::atomic<float>* b = nullptr; std::atomic<float>* c = nullptr;   // filter type/mode/slope or noise channels/colour
    };
    std::array<ModIdx, sl::numModules> mi;
    sl::LfoCtl lfoCtlFor (int module) const;
    float E (int module, int p) const { return eff[(size_t) mi[(size_t) module].p[(size_t) p]]; }
    sl::FilterControls filterControls (int module, float lv) const;

    struct Cached
    {
        std::atomic<float>* master; std::atomic<float>* autoRun; std::atomic<float>* autoLen; std::atomic<float>* autoEnd;
        std::atomic<float>* volume; std::atomic<float>* osLive; std::atomic<float>* osRender;
        std::array<std::atomic<float>*, sl::numMacros> macro;
    } pc {};

    double baseRate = 48000.0;
    int maxBlock = 512, osIndex = -1;
    std::array<std::unique_ptr<juce::dsp::Oversampling<float>>, 3> osMain;
    std::array<std::array<std::unique_ptr<juce::dsp::Oversampling<float>>, 3>, 2> osNoise;
    juce::AudioBuffer<float> laneBuf;                       // one oscillator lane at the oversampled rate
    std::array<juce::AudioBuffer<float>, 2> noiseBuf;
    std::array<std::vector<sl::FilterControls>, 2> noiseFilterChunks;

    std::array<sl::OscLane, 2> osc;
    std::array<sl::NoiseLane, 2> noise;
    std::array<sl::FilterLane, sl::numLanes> filters;      // per lane
    std::array<sl::Lfo, sl::numModules> lfos;
    sl::Cascade cascade;
    std::vector<float> eff, glided;        // glided: filter knobs on their way to a new value
    std::vector<char> filterKnob;
    float glideK = 1.0f;
    bool gliding = false;

    std::array<bool, 128> keyDown {};
    int heldCount = 0;
    int sweepState = 0;
    float sweepVal = 0.0f, masterAtStart = 0.0f;
    double sweepLenSamples = 48000.0;
    juce::LinearSmoothedValue<float> outGain;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (SweepLabXLProcessor)
};
