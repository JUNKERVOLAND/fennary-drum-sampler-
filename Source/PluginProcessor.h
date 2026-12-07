#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_audio_formats/juce_audio_formats.h>
#include <juce_audio_utils/juce_audio_utils.h>
#include <juce_dsp/juce_dsp.h>
#include <array>
#include <atomic>

namespace fennary
{
constexpr int numPads   = 16;
constexpr int firstNote = 36;   // C1 (same layout as Ableton's Drum Rack)

// IDs of the per-pad parameters: "p1_pitch", "p1_decay", ...
inline juce::String padId (int pad, const char* name) { return "p" + juce::String (pad + 1) + "_" + name; }

struct SampleData : public juce::ReferenceCountedObject
{
    using Ptr = juce::ReferenceCountedObjectPtr<SampleData>;
    juce::AudioBuffer<float> audio;     // 1 or 2 channels
    double sampleRate = 44100.0;
    juce::File file;
    juce::String name;
    double seconds() const { return sampleRate > 0 ? audio.getNumSamples() / sampleRate : 0.0; }
};
} // namespace fennary

class FennaryProcessor : public juce::AudioProcessor
{
public:
    FennaryProcessor();
    ~FennaryProcessor() override;

    // --- AudioProcessor
    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout& layouts) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    using AudioProcessor::processBlock;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }
    const juce::String getName() const override { return "Fennary Drum Sampler"; }
    bool acceptsMidi() const override { return true; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 4.0; }
    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram (int) override {}
    const juce::String getProgramName (int) override { return {}; }
    void changeProgramName (int, const juce::String&) override {}
    void getStateInformation (juce::MemoryBlock&) override;
    void setStateInformation (const void*, int) override;

    // --- Samples
    bool loadSampleToPad (int pad, const juce::File& file);
    void clearPad (int pad);
    int  fillPadsFromFolder (int firstPad, const juce::File& folder);   // returns how many were loaded
    fennary::SampleData::Ptr getSample (int pad) const;
    static bool isAudioFile (const juce::File& f);
    void stopAllVoices() { panic.store (true); }

    // --- Kits / presets (a preset = parameters + sample paths)
    juce::File getPresetDirectory() const;
    juce::Array<juce::File> listPresets() const;
    bool savePreset (const juce::String& name);
    bool loadPreset (const juce::File& file);
    juce::String currentPresetName;

    // --- Shared with the editor
    juce::AudioProcessorValueTreeState apvts;
    juce::MidiKeyboardState keyboardState;
    std::array<std::atomic<float>, fennary::numPads> padFlash;
    std::atomic<float> meterL { 0.f }, meterR { 0.f };
    std::atomic<int> selectedPad { 0 };
    std::atomic<uint32_t> sampleRevision { 0 };
    juce::String lastSampleDir;

private:
    struct Voice
    {
        fennary::SampleData::Ptr data;
        double pos = 0.0;
        bool active = false;
        float velGain = 1.f, env = 1.f;
        float fade = 1.f, fadeStep = 0.f;          // used for retrigger / choke fades
        float ic1[2] { 0.f, 0.f }, ic2[2] { 0.f, 0.f };   // filter state
        float gl = 0.f, gr = 0.f;
        bool gainInit = false;
    };
    struct PadState { Voice v[2]; };

    struct PadParams
    {
        float pitch, decay, cutoff, reso, send, vol, panL, panR;
        int choke;
    };

    struct PadParamPtrs
    {
        std::atomic<float> *pitch, *decay, *filter, *reso, *send, *pan, *vol, *choke;
    };

    static juce::AudioProcessorValueTreeState::ParameterLayout createLayout();
    std::unique_ptr<juce::XmlElement> createStateXml();
    void restoreFromXml (const juce::XmlElement&);
    PadParams readPad (int pad) const;
    void triggerPad (int pad, float velocity);
    void handleMidi (const juce::MidiMessage&);
    void renderRange (juce::AudioBuffer<float>&, int start, int end);
    void renderVoice (Voice&, const PadParams&, juce::AudioBuffer<float>&, int start, int num);

    std::array<PadState, fennary::numPads> pads;
    std::array<PadParamPtrs, fennary::numPads> padPtrs;
    std::array<juce::String, fennary::numPads> padPaths;
    std::array<fennary::SampleData::Ptr, fennary::numPads> samples;
    mutable juce::SpinLock sampleLock;
    std::vector<fennary::SampleData::Ptr> graveyard;     // keeps replaced samples alive a while (frees on the UI thread)

    std::atomic<float> *rvSize, *rvDamp, *rvLevel, *cpThresh, *cpRatio, *cpMakeup, *masterVol;

    juce::AudioFormatManager formatManager;
    juce::Reverb reverb;
    juce::dsp::Compressor<float> compressor;
    juce::AudioBuffer<float> sendBuffer;
    double currentSampleRate = 44100.0;
    float lastOutGain = 1.f;
    float lastCompThresh = 1.f, lastCompRatio = 0.f;
    std::atomic<bool> panic { false };

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (FennaryProcessor)
};
