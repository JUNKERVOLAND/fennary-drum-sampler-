#include "PluginEditor.h"
#include "BinaryData.h"

using namespace fennary;

namespace
{
constexpr float designW = 1376.f, designH = 768.f;

juce::Font F (float h, bool bold = true)
{
    return juce::Font (juce::FontOptions (h, bold ? juce::Font::bold : juce::Font::plain));
}

const char* const padKnobIds[]   = { "pitch", "decay", "filter", "reso", "send", "pan", "vol" };
const char* const padKnobNames[] = { "PITCH", "DECAY", "FILTER", "RESO", "SEND", "PAN", "VOL" };

constexpr float padKnobY = 404.f, padKnobD = 68.f;
float padKnobX (int k) { return 760.5f + 91.f * (float) k; }

struct GlobalKnob { const char* name; float cx, cy, d; };
const GlobalKnob rvKnobs[] = { { "SIZE", 751.7f, 600.f, 62.f }, { "DAMP", 825.f, 600.f, 62.f }, { "LEVEL", 898.3f, 600.f, 62.f } };
const GlobalKnob cpKnobs[] = { { "THRESH", 1005.f, 600.f, 70.f }, { "RATIO", 1095.f, 600.f, 70.f }, { "MAKEUP", 1185.f, 600.f, 70.f } };

bool isAudioOrFolder (const juce::String& path)
{
    juce::File f (path);
    return f.isDirectory() || FennaryProcessor::isAudioFile (f);
}
} // namespace

//==============================================================================
FennaryLookAndFeel::FennaryLookAndFeel()
{
    setColour (juce::ComboBox::backgroundColourId, juce::Colour (0xff1c1f23));
    setColour (juce::ComboBox::outlineColourId, juce::Colour (0xff3d4349));
    setColour (juce::ComboBox::textColourId, juce::Colour (0xffd6dde0));
    setColour (juce::ComboBox::arrowColourId, accent());
    setColour (juce::PopupMenu::backgroundColourId, juce::Colour (0xff17191c));
    setColour (juce::PopupMenu::textColourId, juce::Colour (0xffd6dde0));
    setColour (juce::PopupMenu::highlightedBackgroundColourId, juce::Colour (0xff1e5c66));
    setColour (juce::PopupMenu::highlightedTextColourId, juce::Colours::white);
    setColour (juce::TextButton::textColourOffId, juce::Colour (0xffd6dde0));
    setColour (juce::TextButton::textColourOnId, juce::Colours::white);
    setColour (juce::AlertWindow::backgroundColourId, juce::Colour (0xff17191c));
    setColour (juce::AlertWindow::textColourId, juce::Colour (0xffd6dde0));
    setColour (juce::AlertWindow::outlineColourId, accent());
}

void FennaryLookAndFeel::drawRotarySlider (juce::Graphics& g, int x, int y, int w, int h, float pos,
                                           float a0, float a1, juce::Slider& sl)
{
    auto b = juce::Rectangle<float> ((float) x, (float) y, (float) w, (float) h).reduced (2.f);
    const auto c = b.getCentre();
    const float r = juce::jmin (b.getWidth(), b.getHeight()) * 0.5f;
    const float arcR = r - 2.5f;
    const float angle = a0 + pos * (a1 - a0);
    const float thick = juce::jmax (2.f, r * 0.09f);
    const bool on = sl.isEnabled();

    juce::Path track;
    track.addCentredArc (c.x, c.y, arcR, arcR, 0.f, a0, a1, true);
    g.setColour (juce::Colour (0xff08090a));
    g.strokePath (track, juce::PathStrokeType (thick + 1.5f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));

    juce::Path val;
    val.addCentredArc (c.x, c.y, arcR, arcR, 0.f, a0, angle, true);
    g.setColour (accent().withAlpha (on ? 0.22f : 0.05f));
    g.strokePath (val, juce::PathStrokeType (thick * 2.6f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    g.setColour (on ? accent() : juce::Colour (0xff3a4a4d));
    g.strokePath (val, juce::PathStrokeType (thick, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));

    const float br = r - thick - 5.f;
    g.setColour (juce::Colours::black.withAlpha (0.55f));
    g.fillEllipse (c.x - br - 1.f, c.y - br + 2.f, br * 2.f + 2.f, br * 2.f + 2.f);
    juce::ColourGradient body (juce::Colour (0xff474d54), c.x - br * 0.6f, c.y - br * 0.9f,
                               juce::Colour (0xff121417), c.x + br * 0.5f, c.y + br, false);
    g.setGradientFill (body);
    g.fillEllipse (c.x - br, c.y - br, br * 2.f, br * 2.f);
    g.setColour (juce::Colour (0xff050607));
    g.drawEllipse (c.x - br, c.y - br, br * 2.f, br * 2.f, 1.4f);
    g.setColour (juce::Colours::white.withAlpha (0.07f));
    g.drawEllipse (c.x - br + 3.f, c.y - br + 3.f, br * 2.f - 6.f, br * 2.f - 6.f, 1.f);

    juce::Path p;
    p.addRoundedRectangle (-1.8f, -br + 2.5f, 3.6f, br * 0.5f, 1.6f);
    g.setColour (on ? juce::Colours::white : juce::Colour (0xff7d8589));
    g.fillPath (p, juce::AffineTransform::rotation (angle).translated (c.x, c.y));
}

void FennaryLookAndFeel::drawLinearSlider (juce::Graphics& g, int x, int y, int w, int h, float sliderPos,
                                           float, float, juce::Slider::SliderStyle style, juce::Slider&)
{
    if (style != juce::Slider::LinearVertical) return;
    const float cx = (float) x + (float) w * 0.5f;
    const float top = (float) y + 9.f, bottom = (float) (y + h) - 9.f;

    g.setColour (juce::Colour (0xff08090a));
    g.fillRoundedRectangle (cx - 3.f, top, 6.f, bottom - top, 3.f);
    g.setColour (accent().withAlpha (0.9f));
    g.fillRoundedRectangle (cx - 1.5f, sliderPos, 3.f, bottom - sliderPos, 1.5f);

    g.setColour (juce::Colours::white.withAlpha (0.25f));
    for (int i = 0; i <= 10; ++i)
    {
        const float ty = top + (bottom - top) * (float) i / 10.f;
        const float len = (i % 5 == 0) ? 9.f : 5.f;
        g.drawLine (cx - 11.f - len, ty, cx - 11.f, ty, 1.f);
        g.drawLine (cx + 11.f, ty, cx + 11.f + len, ty, 1.f);
    }

    juce::Rectangle<float> cap (cx - 17.f, sliderPos - 9.f, 34.f, 18.f);
    g.setColour (juce::Colours::black.withAlpha (0.5f));
    g.fillRoundedRectangle (cap.translated (0.f, 2.f), 3.f);
    juce::ColourGradient gr (juce::Colour (0xff50575e), cap.getX(), cap.getY(), juce::Colour (0xff1a1d20), cap.getX(), cap.getBottom(), false);
    g.setGradientFill (gr);
    g.fillRoundedRectangle (cap, 3.f);
    g.setColour (juce::Colour (0xff050607));
    g.drawRoundedRectangle (cap, 3.f, 1.2f);
    g.setColour (accent());
    g.fillRect (cap.getX() + 4.f, cap.getCentreY() - 1.f, cap.getWidth() - 8.f, 2.f);
}

void FennaryLookAndFeel::drawButtonBackground (juce::Graphics& g, juce::Button& b, const juce::Colour&, bool hi, bool down)
{
    auto r = b.getLocalBounds().toFloat().reduced (0.5f);
    g.setColour (down ? juce::Colour (0xff1e5c66) : hi ? juce::Colour (0xff2b3035) : juce::Colour (0xff1c1f23));
    g.fillRoundedRectangle (r, 5.f);
    g.setColour (hi || down ? accent() : juce::Colour (0xff3d4349));
    g.drawRoundedRectangle (r, 5.f, 1.2f);
}

//==============================================================================
// One of the 16 pads
class FennaryEditor::PadButton : public juce::Component, public juce::FileDragAndDropTarget
{
public:
    PadButton (FennaryEditor& e, int i) : owner (e), index (i) {}

    void paint (juce::Graphics& g) override
    {
        auto b = getLocalBounds().toFloat().reduced (juce::jmax (3.f, (float) getWidth() * 0.03f));
        const float corner = b.getWidth() * 0.075f;
        const auto sample = owner.proc.getSample (index);
        const bool loaded = sample != nullptr;
        const bool selected = owner.proc.selectedPad.load() == index;
        const float flash = owner.uiFlash[(size_t) index];
        const auto acc = FennaryLookAndFeel::accent();
        const auto glowCol = selected ? juce::Colours::white : acc;

        if (loaded || selected || dragOver)
            for (int k = 5; k >= 1; --k)
            {
                g.setColour (glowCol.withAlpha (juce::jmin (1.f, 0.045f * (float) (6 - k) * (0.7f + flash * 1.6f))));
                g.drawRoundedRectangle (b.expanded ((float) k * 1.6f), corner + (float) k * 1.2f, 2.2f);
            }

        juce::ColourGradient body (juce::Colour (0xff2d3136), b.getX(), b.getY(), juce::Colour (0xff15171a), b.getX(), b.getBottom(), false);
        g.setGradientFill (body);
        g.fillRoundedRectangle (b, corner);
        if (flash > 0.01f)
        {
            g.setColour (acc.withAlpha (0.38f * flash));
            g.fillRoundedRectangle (b, corner);
        }
        g.setColour (dragOver ? juce::Colours::white : selected ? juce::Colours::white.withAlpha (0.95f)
                             : loaded ? acc : juce::Colour (0xff3a3e44));
        g.drawRoundedRectangle (b.reduced (1.f), corner, selected ? 3.2f : 2.4f);

        g.setColour (loaded ? juce::Colour (0xffdfe6e8) : juce::Colour (0xff5b6167));
        g.setFont (F (b.getHeight() * 0.14f));
        g.drawFittedText (loaded ? sample->name.toUpperCase() : juce::String ("EMPTY"),
                          b.reduced (b.getWidth() * 0.1f).toNearestInt(), juce::Justification::centred, 2, 0.8f);

        g.setColour (juce::Colour (0xff7d878c));
        g.setFont (F (b.getHeight() * 0.1f, false));
        g.drawText (juce::MidiMessage::getMidiNoteName (firstNote + index, true, true, 3),
                    b.reduced (b.getWidth() * 0.08f, b.getHeight() * 0.06f), juce::Justification::topLeft);
    }

    void mouseDown (const juce::MouseEvent& e) override
    {
        owner.selectPad (index);
        if (e.mods.isPopupMenu()) { showMenu(); return; }
        owner.proc.keyboardState.noteOn (1, firstNote + index, 0.9f);
    }

    void mouseUp (const juce::MouseEvent& e) override
    {
        if (! e.mods.isPopupMenu())
            owner.proc.keyboardState.noteOff (1, firstNote + index, 0.f);
    }

    bool isInterestedInFileDrag (const juce::StringArray& files) override
    {
        for (auto& f : files) if (isAudioOrFolder (f)) return true;
        return false;
    }
    void fileDragEnter (const juce::StringArray&, int, int) override { dragOver = true; repaint(); }
    void fileDragExit (const juce::StringArray&) override { dragOver = false; repaint(); }

    void filesDropped (const juce::StringArray& files, int, int) override
    {
        dragOver = false;
        int pad = index;
        for (auto& path : files)
        {
            if (pad >= numPads) break;
            juce::File f (path);
            if (f.isDirectory())      pad += owner.proc.fillPadsFromFolder (pad, f);
            else if (owner.proc.loadSampleToPad (pad, f)) ++pad;
        }
        owner.selectPad (index);
        owner.auditionPad (index);
        owner.repaint();
    }

private:
    void showMenu()
    {
        const bool loaded = owner.proc.getSample (index) != nullptr;
        juce::PopupMenu m;
        m.addItem (1, "Cargar sample...");
        m.addItem (2, "Cargar carpeta desde este pad...");
        m.addSeparator();
        m.addItem (3, "Vaciar pad", loaded);
        juce::Component::SafePointer<PadButton> safe (this);
        m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (this), [safe] (int r)
        {
            if (safe == nullptr) return;
            auto& o = safe->owner;
            if (r == 1) o.chooseSamples (safe->index);
            else if (r == 2) o.chooseFolder (safe->index);
            else if (r == 3) { o.proc.clearPad (safe->index); o.repaint(); }
        });
    }

    FennaryEditor& owner;
    int index;
    bool dragOver = false;
};

//==============================================================================
// Waveform screen of the selected pad (shows the decay envelope too)
class FennaryEditor::WaveformView : public juce::Component
{
public:
    explicit WaveformView (FennaryProcessor& p) : proc (p) { setInterceptsMouseClicks (false, false); }

    void refresh()
    {
        const int pad = proc.selectedPad.load();
        const auto rev = proc.sampleRevision.load();
        const float pitch = proc.apvts.getRawParameterValue (padId (pad, "pitch"))->load();
        const float decay = proc.apvts.getRawParameterValue (padId (pad, "decay"))->load();
        bool changed = false;
        if (pad != lastPad || rev != lastRev) { rebuild (pad); lastPad = pad; lastRev = rev; changed = true; }
        if (pitch != lastPitch || decay != lastDecay) { lastPitch = pitch; lastDecay = decay; changed = true; }
        if (changed) repaint();
    }

    void paint (juce::Graphics& g) override
    {
        auto b = getLocalBounds().toFloat();
        const auto acc = FennaryLookAndFeel::accent();
        juce::ColourGradient bg (juce::Colour (0xff0d2229), 0.f, 0.f, juce::Colour (0xff06131a), 0.f, b.getHeight(), false);
        g.setGradientFill (bg);
        g.fillRoundedRectangle (b, 7.f);

        g.setColour (acc.withAlpha (0.10f));
        for (int i = 1; i < 8; ++i) g.drawVerticalLine ((int) (b.getWidth() * (float) i / 8.f), 4.f, b.getHeight() - 4.f);
        g.drawHorizontalLine ((int) (b.getHeight() * 0.5f), 4.f, b.getWidth() - 4.f);

        const float midY = b.getCentreY();
        const float amp = b.getHeight() * 0.40f;

        if (! peaks.empty())
        {
            const int cols = (int) peaks.size();
            const double ratio = std::pow (2.0, (double) lastPitch / 12.0);
            const float tauMs = 15.f * std::pow (400.f, lastDecay);
            const bool useEnv = lastDecay < 0.995f;

            juce::Path ghost, shaped;
            for (int pass = 0; pass < 2; ++pass)
            {
                juce::Path& path = pass == 0 ? ghost : shaped;
                std::vector<float> env ((size_t) cols);
                for (int c = 0; c < cols; ++c)
                {
                    const float t = (float) ((double) c / cols * seconds / ratio);
                    env[(size_t) c] = (pass == 0 || ! useEnv) ? 1.f : std::exp (-t * 1000.f / tauMs);
                }
                path.startNewSubPath (0.f, midY);
                for (int c = 0; c < cols; ++c)
                    path.lineTo (b.getWidth() * (float) c / (float) cols, midY - peaks[(size_t) c] * env[(size_t) c] * amp);
                path.lineTo (b.getWidth(), midY);
                for (int c = cols - 1; c >= 0; --c)
                    path.lineTo (b.getWidth() * (float) c / (float) cols, midY + peaks[(size_t) c] * env[(size_t) c] * amp);
                path.closeSubPath();
            }
            if (useEnv)
            {
                g.setColour (juce::Colours::white.withAlpha (0.10f));
                g.fillPath (ghost);
            }
            g.setColour (acc.withAlpha (0.28f));
            g.strokePath (shaped, juce::PathStrokeType (3.f));
            g.setColour (acc);
            g.fillPath (shaped);
        }
        else
        {
            g.setColour (juce::Colour (0xff4c7279));
            g.setFont (F (16.f));
            g.drawText ("ARRASTRA UN SAMPLE A UN PAD", getLocalBounds(), juce::Justification::centred);
        }

        g.setColour (acc.withAlpha (0.35f));
        g.drawRoundedRectangle (b.reduced (0.7f), 7.f, 1.4f);

        g.setFont (F (11.f));
        g.setColour (acc.withAlpha (0.9f));
        g.drawText (title, b.reduced (10.f, 6.f), juce::Justification::topLeft);
        g.setColour (juce::Colour (0xff8fb3b9));
        g.drawText (info, b.reduced (10.f, 6.f), juce::Justification::bottomRight);
    }

private:
    void rebuild (int pad)
    {
        peaks.clear();
        title = "PAD " + juce::String (pad + 1) + "  -  EMPTY";
        info = {};
        seconds = 0.0;
        auto s = proc.getSample (pad);
        if (s == nullptr) return;

        const int cols = 640, len = s->audio.getNumSamples(), nch = s->audio.getNumChannels();
        peaks.assign ((size_t) cols, 0.f);
        float maxPeak = 1.0e-6f;
        for (int c = 0; c < cols; ++c)
        {
            const int i0 = (int) ((juce::int64) c * len / cols), i1 = juce::jmax (i0 + 1, (int) ((juce::int64) (c + 1) * len / cols));
            float m = 0.f;
            for (int ch = 0; ch < nch; ++ch)
            {
                const float* d = s->audio.getReadPointer (ch);
                for (int i = i0; i < i1 && i < len; ++i) m = juce::jmax (m, std::abs (d[i]));
            }
            peaks[(size_t) c] = m;
            maxPeak = juce::jmax (maxPeak, m);
        }
        for (auto& p : peaks) p = juce::jmin (1.f, p / maxPeak);
        seconds = s->seconds();
        title = "PAD " + juce::String (pad + 1) + "  -  " + s->name.toUpperCase();
        info = juce::String (seconds, 2) + " s   " + juce::String ((int) (s->sampleRate / 1000.0 * 10.0) / 10.0, 1) + " kHz   "
               + (nch > 1 ? "STEREO" : "MONO");
    }

    FennaryProcessor& proc;
    std::vector<float> peaks;
    juce::String title, info;
    double seconds = 0.0;
    int lastPad = -1;
    uint32_t lastRev = 0xffffffffu;
    float lastPitch = -999.f, lastDecay = -999.f;
};

//==============================================================================
class FennaryEditor::MeterView : public juce::Component
{
public:
    explicit MeterView (FennaryProcessor& p) : proc (p) { setInterceptsMouseClicks (false, false); }

    void tick()
    {
        lv[0] = juce::jmax (proc.meterL.load(), lv[0] * 0.86f);
        lv[1] = juce::jmax (proc.meterR.load(), lv[1] * 0.86f);
        repaint();
    }

    void paint (juce::Graphics& g) override
    {
        auto b = getLocalBounds().toFloat();
        const float labelW = b.getWidth() * 0.36f;
        const float top = 6.f, bottom = b.getHeight() - 6.f;
        const auto acc = FennaryLookAndFeel::accent();

        g.setFont (F (b.getHeight() * 0.065f, false));
        for (float db : { 0.f, -3.f, -6.f, -9.f, -12.f, -18.f, -24.f, -28.f, -38.f })
        {
            const float y = juce::jmap (db, 0.f, -38.f, top, bottom);
            g.setColour (juce::Colour (0xff8a959a));
            g.drawText (juce::String ((int) db), juce::Rectangle<float> (0.f, y - 7.f, labelW - 3.f, 14.f), juce::Justification::centredRight);
        }

        const int segs = 30;
        const float barsX = labelW + 4.f;
        const float barW = (b.getWidth() - barsX - 4.f - 6.f) * 0.5f;
        for (int ch = 0; ch < 2; ++ch)
        {
            const float x = barsX + (float) ch * (barW + 6.f);
            const float db = juce::Decibels::gainToDecibels (lv[ch], -60.f);
            g.setColour (juce::Colour (0xff070809));
            g.fillRoundedRectangle (x - 2.f, top - 3.f, barW + 4.f, bottom - top + 6.f, 3.f);
            const float segH = (bottom - top) / (float) segs;
            for (int i = 0; i < segs; ++i)
            {
                const float segDb = juce::jmap ((float) i, 0.f, (float) segs - 1.f, -38.f, 0.f);
                const float y = bottom - segH * (float) (i + 1);
                const bool lit = db >= segDb;
                juce::Colour c = segDb > -3.f ? juce::Colour (0xffff5a4d) : segDb > -9.f ? juce::Colour (0xffffc247) : acc;
                g.setColour (lit ? c : c.withAlpha (0.10f));
                g.fillRect (x, y + 1.f, barW, juce::jmax (1.f, segH - 2.f));
            }
        }
    }

private:
    FennaryProcessor& proc;
    float lv[2] { 0.f, 0.f };
};

//==============================================================================
FennaryEditor::FennaryEditor (FennaryProcessor& p)
    : juce::AudioProcessorEditor (&p), proc (p)
{
    setLookAndFeel (&laf);
    logo = juce::ImageCache::getFromMemory (BinaryData::logo_png, BinaryData::logo_pngSize);

    for (int i = 0; i < numPads; ++i)
    {
        pads[(size_t) i] = std::make_unique<PadButton> (*this, i);
        addAndMakeVisible (*pads[(size_t) i]);
    }
    wave = std::make_unique<WaveformView> (proc);
    meter = std::make_unique<MeterView> (proc);
    addAndMakeVisible (*wave);
    addAndMakeVisible (*meter);

    for (auto& k : padKnob) setupKnob (k);
    for (auto* k : { &rvSize, &rvDamp, &rvLevel, &cpThresh, &cpRatio, &cpMakeup }) setupKnob (*k);

    master.setSliderStyle (juce::Slider::LinearVertical);
    master.setTextBoxStyle (juce::Slider::NoTextBox, false, 0, 0);
    master.onValueChange = [this] { repaint(); };
    addAndMakeVisible (master);

    auto& vts = proc.apvts;
    rvSizeAtt   = std::make_unique<SliderAtt> (vts, "rv_size", rvSize);
    rvDampAtt   = std::make_unique<SliderAtt> (vts, "rv_damp", rvDamp);
    rvLevelAtt  = std::make_unique<SliderAtt> (vts, "rv_level", rvLevel);
    cpThreshAtt = std::make_unique<SliderAtt> (vts, "cp_thresh", cpThresh);
    cpRatioAtt  = std::make_unique<SliderAtt> (vts, "cp_ratio", cpRatio);
    cpMakeupAtt = std::make_unique<SliderAtt> (vts, "cp_makeup", cpMakeup);
    masterAtt   = std::make_unique<SliderAtt> (vts, "master", master);
    rvSize.setDoubleClickReturnValue (true, 0.5);   rvDamp.setDoubleClickReturnValue (true, 0.5);
    rvLevel.setDoubleClickReturnValue (true, 0.6);  cpThresh.setDoubleClickReturnValue (true, 0.0);
    cpRatio.setDoubleClickReturnValue (true, 4.0);  cpMakeup.setDoubleClickReturnValue (true, 0.0);
    master.setDoubleClickReturnValue (true, 0.0);

    chokeBox.addItemList ({ "Off", "1", "2", "3", "4" }, 1);
    chokeBox.setJustificationType (juce::Justification::centred);
    addAndMakeVisible (chokeBox);

    for (auto* b : { &prevBtn, &nextBtn, &saveBtn, &stopBtn, &presetBtn }) addAndMakeVisible (*b);
    prevBtn.onClick = [this] { cyclePreset (-1); };
    nextBtn.onClick = [this] { cyclePreset (1); };
    saveBtn.onClick = [this] { promptSavePreset(); };
    stopBtn.onClick = [this] { proc.stopAllVoices(); };
    presetBtn.onClick = [this] { showPresetMenu(); };
    presetBtn.setButtonText (proc.currentPresetName.isNotEmpty() ? proc.currentPresetName.toUpperCase() : juce::String ("PRESET"));

    setResizeLimits (688, 384, 2064, 1152);
    getConstrainer()->setFixedAspectRatio ((double) designW / (double) designH);
    setResizable (true, true);
    selectPad (proc.selectedPad.load());
    setSize (1100, 614);
    startTimerHz (30);
}

FennaryEditor::~FennaryEditor()
{
    stopTimer();
    setLookAndFeel (nullptr);
}

void FennaryEditor::setupKnob (juce::Slider& k)
{
    k.setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag);
    k.setTextBoxStyle (juce::Slider::NoTextBox, false, 0, 0);
    k.setRotaryParameters (juce::MathConstants<float>::pi * 1.25f, juce::MathConstants<float>::pi * 2.75f, true);
    k.setMouseDragSensitivity (220);
    k.onValueChange = [this] { repaint(); };
    addAndMakeVisible (k);
}

void FennaryEditor::selectPad (int index)
{
    index = juce::jlimit (0, numPads - 1, index);
    proc.selectedPad = index;
    lastSelected = index;

    for (int k = 0; k < numPadKnobs; ++k)
    {
        padAtt[k].reset();
        padParam[k] = proc.apvts.getParameter (padId (index, padKnobIds[k]));
        padAtt[k] = std::make_unique<juce::SliderParameterAttachment> (*padParam[k], padKnob[k], nullptr);
        padKnob[k].setDoubleClickReturnValue (true, (double) padParam[k]->convertFrom0to1 (padParam[k]->getDefaultValue()));
    }
    chokeAtt.reset();
    if (auto* cp = proc.apvts.getParameter (padId (index, "choke")))
        chokeAtt = std::make_unique<juce::ComboBoxParameterAttachment> (*cp, chokeBox, nullptr);

    for (auto& pb : pads) pb->repaint();
    wave->refresh();
    repaint();
}

void FennaryEditor::auditionPad (int pad)
{
    proc.keyboardState.noteOn (1, firstNote + pad, 0.9f);
    juce::Timer::callAfterDelay (120, [safe = juce::Component::SafePointer<FennaryEditor> (this), pad]
    {
        if (safe != nullptr) safe->proc.keyboardState.noteOff (1, firstNote + pad, 0.f);
    });
}

void FennaryEditor::chooseSamples (int firstPad)
{
    fileChooser = std::make_unique<juce::FileChooser> ("Elige uno o varios samples", juce::File (proc.lastSampleDir),
                                                       "*.wav;*.aif;*.aiff;*.flac;*.ogg;*.mp3");
    juce::Component::SafePointer<FennaryEditor> safe (this);
    fileChooser->launchAsync (juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles
                                  | juce::FileBrowserComponent::canSelectMultipleItems,
                              [safe, firstPad] (const juce::FileChooser& fc)
    {
        if (safe == nullptr) return;
        int pad = firstPad;
        for (auto& f : fc.getResults())
            if (pad < numPads && safe->proc.loadSampleToPad (pad, f)) ++pad;
        if (pad > firstPad) { safe->selectPad (firstPad); safe->auditionPad (firstPad); }
        safe->repaint();
    });
}

void FennaryEditor::chooseFolder (int firstPad)
{
    fileChooser = std::make_unique<juce::FileChooser> ("Elige una carpeta con samples", juce::File (proc.lastSampleDir));
    juce::Component::SafePointer<FennaryEditor> safe (this);
    fileChooser->launchAsync (juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectDirectories,
                              [safe, firstPad] (const juce::FileChooser& fc)
    {
        if (safe == nullptr || ! fc.getResult().isDirectory()) return;
        safe->proc.lastSampleDir = fc.getResult().getFullPathName();
        if (safe->proc.fillPadsFromFolder (firstPad, fc.getResult()) > 0) { safe->selectPad (firstPad); safe->auditionPad (firstPad); }
        safe->repaint();
    });
}

void FennaryEditor::refreshAfterStateChange()
{
    selectPad (proc.selectedPad.load());
    presetBtn.setButtonText (proc.currentPresetName.isNotEmpty() ? proc.currentPresetName.toUpperCase() : juce::String ("PRESET"));
    repaint();
}

void FennaryEditor::cyclePreset (int dir)
{
    auto list = proc.listPresets();
    if (list.isEmpty()) return;
    int idx = -1;
    for (int i = 0; i < list.size(); ++i)
        if (list[i].getFileNameWithoutExtension() == proc.currentPresetName) idx = i;
    idx = idx < 0 ? (dir > 0 ? 0 : list.size() - 1) : (idx + dir + list.size()) % list.size();
    if (proc.loadPreset (list[idx])) refreshAfterStateChange();
}

void FennaryEditor::showPresetMenu()
{
    auto list = proc.listPresets();
    juce::PopupMenu m;
    if (list.isEmpty()) m.addItem (1000, "(no hay presets guardados - usa +)", false);
    for (int i = 0; i < list.size(); ++i)
        m.addItem (i + 1, list[i].getFileNameWithoutExtension(), true, list[i].getFileNameWithoutExtension() == proc.currentPresetName);
    juce::Component::SafePointer<FennaryEditor> safe (this);
    m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (&presetBtn), [safe, list] (int r)
    {
        if (safe == nullptr || r < 1 || r > list.size()) return;
        if (safe->proc.loadPreset (list[r - 1])) safe->refreshAfterStateChange();
    });
}

void FennaryEditor::promptSavePreset()
{
    auto name = std::make_shared<juce::String> (proc.currentPresetName);
    auto* aw = new juce::AlertWindow ("Guardar kit", "Nombre del preset:", juce::MessageBoxIconType::NoIcon);
    aw->addTextEditor ("name", *name);
    if (auto* te = aw->getTextEditor ("name"))
        te->onTextChange = [name, te] { *name = te->getText(); };
    aw->addButton ("Guardar", 1, juce::KeyPress (juce::KeyPress::returnKey));
    aw->addButton ("Cancelar", 0, juce::KeyPress (juce::KeyPress::escapeKey));
    juce::Component::SafePointer<FennaryEditor> safe (this);
    aw->enterModalState (true, juce::ModalCallbackFunction::create ([safe, name] (int r)
    {
        if (r == 1 && safe != nullptr && safe->proc.savePreset (*name)) safe->refreshAfterStateChange();
    }), true);
}

void FennaryEditor::timerCallback()
{
    bool anyFlash = false;
    for (int i = 0; i < numPads; ++i)
    {
        auto& f = uiFlash[(size_t) i];
        const float trig = proc.padFlash[(size_t) i].exchange (0.f);
        const float old = f;
        f = trig > 0.f ? 1.f : f * 0.80f;
        if (f < 0.01f) f = 0.f;
        if (f != old) { pads[(size_t) i]->repaint(); anyFlash = true; }
    }
    (void) anyFlash;

    const auto rev = proc.sampleRevision.load();
    if (rev != lastRevision)
    {
        lastRevision = rev;
        for (auto& pb : pads) pb->repaint();
    }
    if (proc.selectedPad.load() != lastSelected) selectPad (proc.selectedPad.load());
    wave->refresh();
    meter->tick();
}

//==============================================================================
juce::Rectangle<int> FennaryEditor::S (float x, float y, float w, float h) const
{
    return juce::Rectangle<float> (x * scale, y * scale, w * scale, h * scale).toNearestInt();
}

void FennaryEditor::resized()
{
    scale = (float) getWidth() / designW;

    for (int i = 0; i < numPads; ++i)
    {
        const int col = i % 4, row = 3 - i / 4;      // pad 1 = bottom-left, like Ableton's Drum Rack
        pads[(size_t) i]->setBounds (S (56.f + 152.f * (float) col, 172.f + 144.f * (float) row, 143.f, 143.f));
    }

    wave->setBounds (S (715.f, 172.f, 540.f, 148.f));
    meter->setBounds (S (1268.f, 166.f, 80.f, 160.f));

    for (int k = 0; k < numPadKnobs; ++k)
        padKnob[k].setBounds (S (padKnobX (k) - padKnobD / 2, padKnobY - padKnobD / 2, padKnobD, padKnobD));
    chokeBox.setBounds (S (1175.f, 326.f, 80.f, 22.f));

    juce::Slider* rv[] = { &rvSize, &rvDamp, &rvLevel };
    juce::Slider* cp[] = { &cpThresh, &cpRatio, &cpMakeup };
    for (int i = 0; i < 3; ++i)
    {
        rv[i]->setBounds (S (rvKnobs[i].cx - rvKnobs[i].d / 2, rvKnobs[i].cy - rvKnobs[i].d / 2, rvKnobs[i].d, rvKnobs[i].d));
        cp[i]->setBounds (S (cpKnobs[i].cx - cpKnobs[i].d / 2, cpKnobs[i].cy - cpKnobs[i].d / 2, cpKnobs[i].d, cpKnobs[i].d));
    }
    master.setBounds (S (1263.f, 534.f, 74.f, 170.f));

    prevBtn.setBounds (S (55.f, 60.f, 28.f, 30.f));
    presetBtn.setBounds (S (85.f, 60.f, 263.f, 30.f));
    nextBtn.setBounds (S (350.f, 60.f, 28.f, 30.f));
    saveBtn.setBounds (S (388.f, 60.f, 28.f, 30.f));
    stopBtn.setBounds (S (426.f, 60.f, 62.f, 30.f));
    for (auto* b : { &prevBtn, &nextBtn, &saveBtn, &stopBtn, &presetBtn })
        b->setLookAndFeel (&laf);

    buildBackground();
}

void FennaryEditor::buildBackground()
{
    const int w = juce::jmax (1, getWidth()), h = juce::jmax (1, getHeight());
    bgImage = juce::Image (juce::Image::ARGB, w, h, true);
    juce::Graphics g (bgImage);

    static juce::Image noise;
    if (noise.isNull())
    {
        noise = juce::Image (juce::Image::ARGB, 128, 128, true);
        juce::Random rng (1234);
        for (int y = 0; y < 128; ++y)
            for (int x = 0; x < 128; ++x)
            {
                const auto v = (juce::uint8) rng.nextInt (256);
                noise.setPixelAt (x, y, juce::Colour (v, v, v, (juce::uint8) 255));
            }
    }

    juce::ColourGradient bg (juce::Colour (0xff1d2024), 0.f, 0.f, juce::Colour (0xff0d0e10), 0.f, (float) h, false);
    g.setGradientFill (bg);
    g.fillAll();
    g.setTiledImageFill (noise, 0, 0, 0.045f);
    g.fillAll();

    g.addTransform (juce::AffineTransform::scale (scale));

    // header
    juce::ColourGradient head (juce::Colour (0xff23262b), 0.f, 0.f, juce::Colour (0xff131517), 0.f, 140.f, false);
    g.setGradientFill (head);
    g.fillRect (0.f, 0.f, designW, 140.f);
    g.setColour (juce::Colours::black.withAlpha (0.8f));
    g.fillRect (0.f, 138.f, designW, 3.f);
    g.setColour (juce::Colours::white.withAlpha (0.06f));
    g.fillRect (0.f, 0.f, designW, 1.f);

    // preset strip
    g.setColour (juce::Colour (0xff0b0c0e));
    g.fillRoundedRectangle (48.f, 54.f, 448.f, 42.f, 8.f);
    g.setColour (juce::Colour (0xff343a40));
    g.drawRoundedRectangle (48.f, 54.f, 448.f, 42.f, 8.f, 1.2f);

    // main frame
    g.setColour (juce::Colours::black.withAlpha (0.35f));
    g.fillRoundedRectangle (30.f, 148.f, 1316.f, 605.f, 10.f);
    g.setColour (juce::Colours::white.withAlpha (0.08f));
    g.drawRoundedRectangle (30.f, 148.f, 1316.f, 605.f, 10.f, 1.4f);
    g.setColour (juce::Colours::white.withAlpha (0.10f));
    g.fillRect (688.f, 168.f, 1.5f, 570.f);

    // sections
    auto section = [&g] (float x, float y, float w, float hh)
    {
        g.setColour (juce::Colours::black.withAlpha (0.30f));
        g.fillRoundedRectangle (x, y, w, hh, 8.f);
        g.setColour (juce::Colour (0xff353b41));
        g.drawRoundedRectangle (x, y, w, hh, 8.f, 1.2f);
        g.setColour (juce::Colour (0xff1b1e22));
        g.fillRoundedRectangle (x + 6.f, y + 6.f, w - 12.f, 24.f, 5.f);
        g.setColour (FennaryLookAndFeel::accent().withAlpha (0.5f));
        g.drawRoundedRectangle (x + 6.f, y + 6.f, w - 12.f, 24.f, 5.f, 1.f);
    };
    section (715.f, 495.f, 220.f, 245.f);
    section (960.f, 495.f, 270.f, 245.f);
    section (1255.f, 495.f, 90.f, 245.f);
    g.setColour (juce::Colours::black.withAlpha (0.25f));
    g.fillRoundedRectangle (705.f, 356.f, 640.f, 128.f, 8.f);

    // screws
    for (auto p : { juce::Point<float> (20.f, 20.f), { 1356.f, 20.f }, { 20.f, 748.f }, { 1356.f, 748.f } })
    {
        juce::ColourGradient sc (juce::Colour (0xff5a6066), p.x - 3.f, p.y - 3.f, juce::Colour (0xff1a1c1f), p.x + 5.f, p.y + 5.f, false);
        g.setGradientFill (sc);
        g.fillEllipse (p.x - 7.f, p.y - 7.f, 14.f, 14.f);
        g.setColour (juce::Colour (0xff0a0b0c));
        g.drawLine (p.x - 4.f, p.y + 1.f, p.x + 4.f, p.y - 1.f, 1.6f);
    }

    // spray paint splatter, fixed pattern
    juce::Random rng (77);
    auto splat = [&] (float cx, float cy, float spread, int n, float maxR)
    {
        g.setColour (juce::Colours::black.withAlpha (0.55f));
        g.fillEllipse (cx - maxR, cy - maxR, maxR * 2.f, maxR * 2.f);
        for (int i = 0; i < n; ++i)
        {
            const float a = rng.nextFloat() * juce::MathConstants<float>::twoPi;
            const float d = rng.nextFloat() * rng.nextFloat() * spread;
            const float r = 0.7f + rng.nextFloat() * maxR * 0.4f;
            g.fillEllipse (cx + std::cos (a) * d - r, cy + std::sin (a) * d - r, r * 2.f, r * 2.f);
        }
    };
    splat (52.f, 170.f, 55.f, 26, 9.f);
    splat (1330.f, 168.f, 40.f, 20, 7.f);
    splat (660.f, 330.f, 38.f, 18, 6.f);
    splat (680.f, 735.f, 45.f, 22, 8.f);
    splat (40.f, 735.f, 45.f, 16, 6.f);
    splat (1340.f, 470.f, 30.f, 14, 5.f);
}

//==============================================================================
void FennaryEditor::paint (juce::Graphics& g)
{
    g.drawImageAt (bgImage, 0, 0);
    g.addTransform (juce::AffineTransform::scale (scale));
    const auto acc = FennaryLookAndFeel::accent();

    // logo (the "marca registrada")
    if (logo.isValid())
        g.drawImage (logo, juce::Rectangle<float> (530.f, 6.f, 316.f, 132.f), juce::RectanglePlacement::centred);

    // header right
    g.setColour (juce::Colour (0xff0b0c0e));
    g.fillRoundedRectangle (948.f, 60.f, 72.f, 30.f, 5.f);
    g.setColour (juce::Colour (0xff3d4349));
    g.drawRoundedRectangle (948.f, 60.f, 72.f, 30.f, 5.f, 1.2f);
    g.setColour (juce::Colour (0xffd6dde0));
    g.setFont (F (15.f));
    g.drawText ("VST3", 948, 60, 72, 30, juce::Justification::centred);
    g.setColour (juce::Colour (0xffc7cfd2));
    g.setFont (F (23.f, false));
    g.drawText ("DRUM SAMPLER", 1050, 55, 260, 40, juce::Justification::centredLeft);

    // selected pad info line
    const int sel = proc.selectedPad.load();
    g.setColour (juce::Colour (0xffaeb9bd));
    g.setFont (F (13.f));
    g.drawText ("PAD " + juce::String (sel + 1) + "   -   NOTE " + juce::MidiMessage::getMidiNoteName (firstNote + sel, true, true, 3),
                715, 326, 300, 22, juce::Justification::centredLeft);
    g.setFont (F (11.f));
    g.setColour (juce::Colour (0xff8a959a));
    g.drawText ("CHOKE", 1100, 326, 70, 22, juce::Justification::centredRight);

    // pad knob labels + values
    for (int k = 0; k < numPadKnobs; ++k)
    {
        const float cx = padKnobX (k);
        g.setColour (juce::Colour (0xffc3ccd0));
        g.setFont (F (13.f));
        g.drawText (padKnobNames[k], (int) (cx - 45.f), (int) (padKnobY + padKnobD / 2 + 3.f), 90, 18, juce::Justification::centred);
        if (padParam[k] != nullptr)
        {
            g.setColour (acc.withAlpha (0.85f));
            g.setFont (F (11.5f, false));
            g.drawText (padParam[k]->getCurrentValueAsText(), (int) (cx - 45.f), (int) (padKnobY + padKnobD / 2 + 21.f), 90, 16, juce::Justification::centred);
        }
    }

    // section titles + knob labels
    g.setFont (F (14.f));
    g.setColour (juce::Colour (0xffe3eaec));
    g.drawText ("REVERB", 721, 501, 208, 24, juce::Justification::centred);
    g.drawText ("COMPRESSOR", 966, 501, 258, 24, juce::Justification::centred);
    g.drawText ("MASTER", 1261, 501, 78, 24, juce::Justification::centred);

    auto knobText = [&] (const GlobalKnob& k, const juce::String& id)
    {
        g.setColour (juce::Colour (0xffc3ccd0));
        g.setFont (F (13.f));
        g.drawText (k.name, (int) (k.cx - 40.f), (int) (k.cy + k.d / 2 + 4.f), 80, 18, juce::Justification::centred);
        if (auto* p = proc.apvts.getParameter (id))
        {
            g.setColour (acc.withAlpha (0.85f));
            g.setFont (F (11.5f, false));
            g.drawText (p->getCurrentValueAsText(), (int) (k.cx - 40.f), (int) (k.cy + k.d / 2 + 22.f), 80, 16, juce::Justification::centred);
        }
    };
    knobText (rvKnobs[0], "rv_size");   knobText (rvKnobs[1], "rv_damp");     knobText (rvKnobs[2], "rv_level");
    knobText (cpKnobs[0], "cp_thresh"); knobText (cpKnobs[1], "cp_ratio");    knobText (cpKnobs[2], "cp_makeup");
    if (auto* mp = proc.apvts.getParameter ("master"))
    {
        g.setColour (acc.withAlpha (0.85f));
        g.setFont (F (11.5f, false));
        g.drawText (mp->getCurrentValueAsText(), 1261, 712, 78, 16, juce::Justification::centred);
    }

    g.setColour (juce::Colour (0xff5f686d));
    g.setFont (F (11.f, false));
    g.drawText ("Arrastra samples o carpetas a los pads  -  clic derecho: cargar / vaciar  -  doble clic en una perilla: restablecer",
                56, 752, 640, 14, juce::Justification::centredLeft);
}
