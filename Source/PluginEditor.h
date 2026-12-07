#pragma once

#include "PluginProcessor.h"

//==============================================================================
class FennaryLookAndFeel : public juce::LookAndFeel_V4
{
public:
    FennaryLookAndFeel();

    void drawRotarySlider (juce::Graphics&, int x, int y, int w, int h, float pos,
                           float startAngle, float endAngle, juce::Slider&) override;
    void drawLinearSlider (juce::Graphics&, int x, int y, int w, int h, float sliderPos,
                           float minPos, float maxPos, juce::Slider::SliderStyle, juce::Slider&) override;
    void drawButtonBackground (juce::Graphics&, juce::Button&, const juce::Colour&, bool highlighted, bool down) override;

    static juce::Colour accent() { return juce::Colour (0xff35d6e6); }
};

//==============================================================================
class FennaryEditor : public juce::AudioProcessorEditor,
                      private juce::Timer
{
public:
    explicit FennaryEditor (FennaryProcessor&);
    ~FennaryEditor() override;

    void paint (juce::Graphics&) override;
    void resized() override;

private:
    class PadButton;
    class WaveformView;
    class MeterView;

    void timerCallback() override;
    void selectPad (int index);
    void chooseSamples (int firstPad);
    void chooseFolder (int firstPad);
    void auditionPad (int pad);
    void cyclePreset (int direction);
    void showPresetMenu();
    void promptSavePreset();
    void refreshAfterStateChange();
    void buildBackground();
    void setupKnob (juce::Slider&);
    float s (float v) const { return v * scale; }
    juce::Rectangle<int> S (float x, float y, float w, float h) const;

    FennaryProcessor& proc;
    FennaryLookAndFeel laf;
    juce::ComponentBoundsConstrainer dummyConstrainer;

    // pads / displays
    std::array<std::unique_ptr<PadButton>, fennary::numPads> pads;
    std::array<float, fennary::numPads> uiFlash {};
    std::unique_ptr<WaveformView> wave;
    std::unique_ptr<MeterView> meter;

    // per-pad controls (re-attached when the selected pad changes)
    static constexpr int numPadKnobs = 7;
    juce::Slider padKnob[numPadKnobs];
    std::unique_ptr<juce::SliderParameterAttachment> padAtt[numPadKnobs];
    juce::RangedAudioParameter* padParam[numPadKnobs] {};
    juce::ComboBox chokeBox;
    std::unique_ptr<juce::ComboBoxParameterAttachment> chokeAtt;

    // global controls
    juce::Slider rvSize, rvDamp, rvLevel, cpThresh, cpRatio, cpMakeup, master;
    using SliderAtt = juce::AudioProcessorValueTreeState::SliderAttachment;
    std::unique_ptr<SliderAtt> rvSizeAtt, rvDampAtt, rvLevelAtt, cpThreshAtt, cpRatioAtt, cpMakeupAtt, masterAtt;

    // header
    juce::TextButton prevBtn { "<" }, nextBtn { ">" }, saveBtn { "+" }, stopBtn { "STOP" }, presetBtn { "PRESET" };
    std::unique_ptr<juce::FileChooser> fileChooser;

    juce::Image logo, bgImage;
    float scale = 1.f;
    int lastSelected = -1;
    uint32_t lastRevision = 0xffffffffu;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (FennaryEditor)
};
