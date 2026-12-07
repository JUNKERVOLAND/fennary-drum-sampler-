// Offline test: loads samples, plays MIDI through the processor, checks the audio, and renders a GUI snapshot.
#include "PluginProcessor.h"
#include <cmath>
#include <chrono>
#include <iostream>

using namespace juce;

static int failures = 0;
static void check (bool ok, const String& what, const String& detail = {})
{
    std::cout << (ok ? "[PASS] " : "[FAIL] ") << what << (detail.isNotEmpty() ? "  (" + detail + ")" : String()) << std::endl;
    if (! ok) ++failures;
}

static const double SR = 44100.0;

static void setParam (FennaryProcessor& p, const String& id, float v)
{
    auto* prm = p.apvts.getParameter (id);
    prm->setValueNotifyingHost (prm->convertTo0to1 (v));
}

struct Note { double time; int note; int vel = 110; };

static AudioBuffer<float> render (FennaryProcessor& p, double seconds, std::vector<Note> notes, int block = 512)
{
    const int total = (int) (seconds * SR);
    AudioBuffer<float> out (2, total);
    for (int pos = 0; pos < total; pos += block)
    {
        const int n = jmin (block, total - pos);
        AudioBuffer<float> b (2, n);
        MidiBuffer mb;
        for (auto& e : notes)
        {
            const int s = (int) (e.time * SR);
            if (s >= pos && s < pos + n) mb.addEvent (MidiMessage::noteOn (1, e.note, (uint8) e.vel), s - pos);
        }
        p.processBlock (b, mb);
        for (int ch = 0; ch < 2; ++ch) out.copyFrom (ch, pos, b, ch, 0, n);
    }
    return out;
}

static double rms (const AudioBuffer<float>& b, int ch, double t0, double t1)
{
    const int i0 = (int) (t0 * SR), i1 = jmin (b.getNumSamples(), (int) (t1 * SR));
    double s = 0; const float* d = b.getReadPointer (ch);
    for (int i = i0; i < i1; ++i) s += (double) d[i] * d[i];
    return std::sqrt (s / jmax (1, i1 - i0));
}
static double hfEnergy (const AudioBuffer<float>& b, int ch, double t0, double t1)
{
    const int i0 = (int) (t0 * SR), i1 = jmin (b.getNumSamples(), (int) (t1 * SR));
    double s = 0; const float* d = b.getReadPointer (ch);
    for (int i = i0 + 1; i < i1; ++i) { const double x = d[i] - d[i - 1]; s += x * x; }
    return s;
}
static double lastActiveTime (const AudioBuffer<float>& b, float thresh = 0.01f)
{
    int last = 0;
    for (int ch = 0; ch < 2; ++ch)
        for (int i = b.getNumSamples() - 1; i > last; --i)
            if (std::abs (b.getSample (ch, i)) > thresh) { last = i; break; }
    return last / SR;
}
static bool hasBadValues (const AudioBuffer<float>& b)
{
    for (int ch = 0; ch < b.getNumChannels(); ++ch)
        for (int i = 0; i < b.getNumSamples(); ++i)
        {
            const float v = b.getSample (ch, i);
            if (! std::isfinite (v) || std::abs (v) > 8.f) return true;
        }
    return false;
}

static std::unique_ptr<FennaryProcessor> makeProc()
{
    auto p = std::make_unique<FennaryProcessor>();
    p->setPlayConfigDetails (0, 2, SR, 512);
    p->prepareToPlay (SR, 512);
    return p;
}

int main (int argc, char** argv)
{
    ScopedJuceInitialiser_GUI init;
    File dir (argc > 1 ? argv[1] : "testdata");
    File outDir (argc > 2 ? argv[2] : ".");

    auto pp = makeProc();
    auto& p = *pp;

    // --- loading
    check (p.loadSampleToPad (0, dir.getChildFile ("kick.wav")), "load kick.wav (mono 44.1k) into pad 1");
    check (p.loadSampleToPad (1, dir.getChildFile ("snare.wav")), "load snare.wav (stereo 48k) into pad 2");
    check (p.loadSampleToPad (2, dir.getChildFile ("hat.wav")), "load hat.wav into pad 3");
    check (! p.loadSampleToPad (3, dir.getChildFile ("nope.wav")), "missing file is rejected");

    // --- basic playback
    auto base = render (p, 2.0, { { 0.0, 36 } });
    check (rms (base, 0, 0.0, 0.2) > 0.05, "kick plays on note 36", "rms=" + String (rms (base, 0, 0.0, 0.2), 3));
    check (rms (base, 0, 1.2, 2.0) < 1e-4, "silence after the sample ends");
    check (! hasBadValues (base), "no NaN/inf/overload in output");
    check (std::abs (base.getMagnitude (0, 0, base.getNumSamples()) - 0.9f * 110.f / 127.f) < 0.12f, "velocity scales level",
           "peak=" + String (base.getMagnitude (0, 0, base.getNumSamples()), 3));
    auto none = render (p, 0.5, { { 0.0, 52 } });
    check (none.getMagnitude (0, 0, none.getNumSamples()) == 0.f, "notes outside C1..D#2 are ignored");
    auto padB = render (p, 0.5, { { 0.0, 37 } });
    check (padB.getMagnitude (0, 0, padB.getNumSamples()) > 0.05f, "note 37 triggers pad 2 (48 kHz sample resampled)");

    // --- pitch
    const double baseLen = lastActiveTime (render (p, 2.0, { { 0.0, 36 } }), 0.005f);
    setParam (p, "p1_pitch", 12.f);
    const double upLen = lastActiveTime (render (p, 2.0, { { 0.0, 36 } }), 0.005f);
    check (upLen < baseLen * 0.62, "pitch +12 st makes the sound shorter", String (baseLen, 2) + "s -> " + String (upLen, 2) + "s");
    setParam (p, "p1_pitch", -12.f);
    const double downLen = lastActiveTime (render (p, 3.0, { { 0.0, 36 } }), 0.005f);
    check (downLen > baseLen * 1.3, "pitch -12 st makes the sound longer", String (downLen, 2) + "s");
    setParam (p, "p1_pitch", 0.f);

    // --- decay
    setParam (p, "p1_decay", 0.25f);
    auto dec = render (p, 2.0, { { 0.0, 36 } });
    check (rms (dec, 0, 0.5, 0.7) < 0.2 * rms (base, 0, 0.5, 0.7), "decay shortens the tail", String (rms (dec, 0, 0.5, 0.7), 4) + " vs " + String (rms (base, 0, 0.5, 0.7), 4));
    setParam (p, "p1_decay", 1.f);

    // --- filter (on the noisy snare)
    auto snOpen = render (p, 0.5, { { 0.0, 37 } });
    setParam (p, "p2_filter", 400.f);
    auto snLP = render (p, 0.5, { { 0.0, 37 } });
    check (hfEnergy (snLP, 0, 0, 0.3) < 0.1 * hfEnergy (snOpen, 0, 0, 0.3), "low-pass filter removes highs");
    setParam (p, "p2_reso", 0.9f);
    auto snRes = render (p, 0.5, { { 0.0, 37 } });
    check (! hasBadValues (snRes), "high resonance stays stable");
    setParam (p, "p2_filter", 20000.f);
    setParam (p, "p2_reso", 0.f);

    // --- pan / volume
    setParam (p, "p1_pan", -1.f);
    auto pl = render (p, 1.0, { { 0.0, 36 } });
    check (rms (pl, 1, 0, 0.5) < 0.01 * rms (pl, 0, 0, 0.5), "pan hard left silences the right channel");
    setParam (p, "p1_pan", 0.f);
    setParam (p, "p1_vol", -60.f);
    auto mute = render (p, 0.5, { { 0.0, 36 } });
    check (mute.getMagnitude (0, 0, mute.getNumSamples()) == 0.f, "pad volume at minimum is silent");
    setParam (p, "p1_vol", 0.f);

    // --- reverb send (snare, default reverb settings)
    auto dry = render (p, 2.5, { { 0.0, 37 } });
    check (rms (dry, 0, 0.5, 2.0) < 1e-4, "no reverb without send");
    setParam (p, "p2_send", 1.f);
    auto wet = render (p, 2.5, { { 0.0, 37 } });
    const double tailRms = rms (wet, 0, 0.3, 0.8), bodyRms = rms (dry, 0, 0.0, 0.25);
    check (tailRms > 0.01 * bodyRms, "reverb send creates an audible tail",
           "tail " + String (Decibels::gainToDecibels (tailRms / bodyRms), 1) + " dB relative to the hit");
    setParam (p, "p2_send", 0.f);

    // --- choke
    setParam (p, "p1_choke", 1.f);
    setParam (p, "p2_choke", 1.f);
    auto choked = render (p, 1.0, { { 0.0, 36 }, { 0.2, 37 } });
    auto notChoked = render (p, 1.0, { { 0.0, 36 } });
    // after 0.2s the kick must be cut by the snare's choke (the snare is short and noisy, kick tail is 45Hz sine)
    check (rms (choked, 0, 0.45, 0.9) < 0.2 * rms (notChoked, 0, 0.45, 0.9), "choke group cuts the other pad");
    setParam (p, "p1_choke", 0.f);
    setParam (p, "p2_choke", 0.f);

    // --- retrigger shouldn't click: compare the max sample-to-sample jump around the retrigger
    auto retrig = render (p, 1.0, { { 0.0, 36 }, { 0.3, 36 } });
    float maxJump = 0.f;
    for (int i = (int) (0.29 * SR); i < (int) (0.31 * SR); ++i)
        maxJump = jmax (maxJump, std::abs (retrig.getSample (0, i + 1) - retrig.getSample (0, i)));
    check (maxJump < 0.12f, "retrigger is declicked", "max step=" + String (maxJump, 3));

    // --- compressor / master
    setParam (p, "master", -60.f);
    auto mast = render (p, 0.5, { { 0.0, 36 } });
    check (rms (mast, 0, 0.1, 0.5) == 0.0, "master at minimum is silent (after the fade)");
    setParam (p, "master", 0.f);
    auto uncomp = render (p, 0.6, { { 0.0, 36 }, { 0.0, 37 }, { 0.0, 38 } });
    setParam (p, "cp_thresh", -30.f);
    setParam (p, "cp_ratio", 20.f);
    auto comp = render (p, 0.6, { { 0.0, 36 }, { 0.0, 37 }, { 0.0, 38 } });
    check (comp.getMagnitude (0, (int) (0.3 * SR), (int) (0.2 * SR)) < 0.7f * uncomp.getMagnitude (0, (int) (0.3 * SR), (int) (0.2 * SR)),
           "compressor reduces level");
    setParam (p, "cp_thresh", 0.f);

    // --- state round trip
    setParam (p, "p1_pitch", 5.f);
    setParam (p, "rv_size", 0.8f);
    p.selectedPad = 3;
    MemoryBlock state;
    p.getStateInformation (state);
    auto p2 = makeProc();
    p2->setStateInformation (state.getData(), (int) state.getSize());
    check (p2->getSample (0) != nullptr && p2->getSample (1) != nullptr && p2->getSample (3) == nullptr, "samples restored from saved state");
    check (std::abs (p2->apvts.getRawParameterValue ("p1_pitch")->load() - 5.f) < 0.01f && std::abs (p2->apvts.getRawParameterValue ("rv_size")->load() - 0.8f) < 0.01f
               && p2->selectedPad.load() == 3, "parameters + selected pad restored");
    setParam (p, "p1_pitch", 0.f);

    // --- presets
    p.currentPresetName = {};
    check (p.savePreset ("TestKit"), "save preset");
    auto p3 = makeProc();
    check (p3->loadPreset (p.getPresetDirectory().getChildFile ("TestKit.fennary")) && p3->getSample (2) != nullptr, "load preset restores the kit");
    p.getPresetDirectory().getChildFile ("TestKit.fennary").deleteFile();

    // --- folder fill
    auto p4 = makeProc();
    check (p4->fillPadsFromFolder (4, dir) == 3 && p4->getSample (4) != nullptr && p4->getSample (6) != nullptr, "load folder fills consecutive pads");

    // --- performance: 16 pads, all with filter + reverb, retriggered every 100 ms for 10 s
    {
        auto p5 = makeProc();
        for (int i = 0; i < 16; ++i)
        {
            p5->loadSampleToPad (i, dir.getChildFile (i % 3 == 0 ? "kick.wav" : i % 3 == 1 ? "snare.wav" : "hat.wav"));
            setParam (*p5, "p" + String (i + 1) + "_filter", 3000.f);
            setParam (*p5, "p" + String (i + 1) + "_send", 0.4f);
        }
        setParam (*p5, "cp_thresh", -20.f);
        std::vector<Note> notes;
        for (double t = 0; t < 10.0; t += 0.1) for (int i = 0; i < 16; ++i) notes.push_back ({ t, 36 + i, 100 });
        const auto t0 = std::chrono::steady_clock::now();
        auto big = render (*p5, 10.0, notes);
        const double secs = std::chrono::duration<double> (std::chrono::steady_clock::now() - t0).count();
        check (! hasBadValues (big) && secs < 5.0, "stress test: 16 voices x 10 retriggers/s", "10 s of audio rendered in " + String (secs, 2) + " s (" + String (10.0 / secs, 1) + "x realtime)");
    }

    // --- GUI snapshot
    {
        p.loadSampleToPad (3, dir.getChildFile ("kick.wav"));
        p.loadSampleToPad (4, dir.getChildFile ("snare.wav"));
        p.loadSampleToPad (5, dir.getChildFile ("hat.wav"));
        p.loadSampleToPad (8, dir.getChildFile ("hat.wav"));
        p.loadSampleToPad (13, dir.getChildFile ("snare.wav"));
        setParam (p, "p1_decay", 0.62f);
        setParam (p, "p1_filter", 6000.f);
        setParam (p, "p1_send", 0.25f);
        setParam (p, "cp_thresh", -14.f);
        p.selectedPad = 0;
        render (p, 0.3, { { 0.0, 36 }, { 0.0, 37 } });     // fill the meters
        std::unique_ptr<AudioProcessorEditor> ed (p.createEditor());
        ed->setSize (1376, 768);
        auto img = ed->createComponentSnapshot (ed->getLocalBounds(), true, 1.0f);
        FileOutputStream fos (outDir.getChildFile ("ui_snapshot.png"));
        fos.setPosition (0); fos.truncate();
        PNGImageFormat png;
        check (fos.openedOk() && png.writeImageToStream (img, fos), "GUI renders to a snapshot PNG");
    }

    std::cout << (failures == 0 ? "\nALL TESTS PASSED" : "\nSOME TESTS FAILED: " + String (failures)) << std::endl;
    return failures == 0 ? 0 : 1;
}
