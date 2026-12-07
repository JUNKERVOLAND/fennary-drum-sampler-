#include "PluginProcessor.h"
#include "PluginEditor.h"

using namespace fennary;

namespace
{
using APF  = juce::AudioParameterFloat;
using Attr = juce::AudioParameterFloatAttributes;

juce::String dbText (float v)       { return v <= -59.5f ? juce::String ("-inf") : juce::String (v, 1) + " dB"; }
juce::String percentText (float v)  { return juce::String (juce::roundToInt (v * 100.f)) + "%"; }
juce::String hzText (float v)       { return v >= 1000.f ? juce::String (v / 1000.f, 1) + " kHz" : juce::String (juce::roundToInt (v)) + " Hz"; }

std::unique_ptr<APF> makeFloat (const juce::String& id, const juce::String& name, juce::NormalisableRange<float> range,
                                float def, std::function<juce::String (float, int)> text)
{
    return std::make_unique<APF> (juce::ParameterID { id, 1 }, name, range, def,
                                  Attr().withStringFromValueFunction (std::move (text)));
}
} // namespace

juce::AudioProcessorValueTreeState::ParameterLayout FennaryProcessor::createLayout()
{
    juce::AudioProcessorValueTreeState::ParameterLayout layout;

    for (int p = 0; p < numPads; ++p)
    {
        const auto n = "Pad " + juce::String (p + 1) + " ";
        layout.add (makeFloat (padId (p, "pitch"), n + "Pitch", { -24.f, 24.f, 0.01f }, 0.f,
                               [] (float v, int) { return (v > 0.f ? "+" : "") + juce::String (v, 1) + " st"; }));
        layout.add (makeFloat (padId (p, "decay"), n + "Decay", { 0.f, 1.f, 0.001f }, 1.f,
                               [] (float v, int) { return v >= 0.995f ? juce::String ("FULL") : percentText (v); }));
        layout.add (makeFloat (padId (p, "filter"), n + "Filter", { 20.f, 20000.f, 0.f, 0.3f }, 20000.f,
                               [] (float v, int) { return hzText (v); }));
        layout.add (makeFloat (padId (p, "reso"), n + "Resonance", { 0.f, 1.f, 0.001f }, 0.f,
                               [] (float v, int) { return percentText (v); }));
        layout.add (makeFloat (padId (p, "send"), n + "Reverb Send", { 0.f, 1.f, 0.001f }, 0.f,
                               [] (float v, int) { return percentText (v); }));
        layout.add (makeFloat (padId (p, "pan"), n + "Pan", { -1.f, 1.f, 0.001f }, 0.f,
                               [] (float v, int)
                               {
                                   if (std::abs (v) < 0.01f) return juce::String ("C");
                                   return (v < 0.f ? "L" : "R") + juce::String (juce::roundToInt (std::abs (v) * 100.f));
                               }));
        layout.add (makeFloat (padId (p, "vol"), n + "Volume", { -60.f, 6.f, 0.1f }, 0.f,
                               [] (float v, int) { return dbText (v); }));
        layout.add (std::make_unique<juce::AudioParameterChoice> (juce::ParameterID { padId (p, "choke"), 1 }, n + "Choke Group",
                                                                  juce::StringArray { "Off", "1", "2", "3", "4" }, 0));
    }

    layout.add (makeFloat ("rv_size", "Reverb Size", { 0.f, 1.f, 0.001f }, 0.5f, [] (float v, int) { return percentText (v); }));
    layout.add (makeFloat ("rv_damp", "Reverb Damping", { 0.f, 1.f, 0.001f }, 0.5f, [] (float v, int) { return percentText (v); }));
    layout.add (makeFloat ("rv_level", "Reverb Level", { 0.f, 1.f, 0.001f }, 0.6f, [] (float v, int) { return percentText (v); }));
    layout.add (makeFloat ("cp_thresh", "Comp Threshold", { -40.f, 0.f, 0.1f }, 0.f,
                           [] (float v, int) { return v > -0.05f ? juce::String ("OFF") : juce::String (v, 1) + " dB"; }));
    layout.add (makeFloat ("cp_ratio", "Comp Ratio", { 1.f, 20.f, 0.1f, 0.5f }, 4.f,
                           [] (float v, int) { return juce::String (v, 1) + ":1"; }));
    layout.add (makeFloat ("cp_makeup", "Comp Makeup", { 0.f, 18.f, 0.1f }, 0.f,
                           [] (float v, int) { return "+" + juce::String (v, 1) + " dB"; }));
    layout.add (makeFloat ("master", "Master", { -60.f, 6.f, 0.1f }, 0.f, [] (float v, int) { return dbText (v); }));
    return layout;
}

//==============================================================================
FennaryProcessor::FennaryProcessor()
    : AudioProcessor (BusesProperties().withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "Fennary", createLayout())
{
    formatManager.registerBasicFormats();
    for (auto& f : padFlash) f.store (0.f);

    for (int p = 0; p < numPads; ++p)
    {
        auto get = [this, p] (const char* id) { return apvts.getRawParameterValue (padId (p, id)); };
        padPtrs[(size_t) p] = { get ("pitch"), get ("decay"), get ("filter"), get ("reso"),
                                get ("send"), get ("pan"), get ("vol"), get ("choke") };
    }
    rvSize = apvts.getRawParameterValue ("rv_size");
    rvDamp = apvts.getRawParameterValue ("rv_damp");
    rvLevel = apvts.getRawParameterValue ("rv_level");
    cpThresh = apvts.getRawParameterValue ("cp_thresh");
    cpRatio = apvts.getRawParameterValue ("cp_ratio");
    cpMakeup = apvts.getRawParameterValue ("cp_makeup");
    masterVol = apvts.getRawParameterValue ("master");

    lastSampleDir = juce::File::getSpecialLocation (juce::File::userMusicDirectory).getFullPathName();
}

FennaryProcessor::~FennaryProcessor() {}

bool FennaryProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    return layouts.getMainOutputChannelSet() == juce::AudioChannelSet::stereo();
}

void FennaryProcessor::prepareToPlay (double sampleRate, int samplesPerBlock)
{
    currentSampleRate = sampleRate;
    reverb.setSampleRate (sampleRate);
    reverb.reset();
    juce::dsp::ProcessSpec spec { sampleRate, (juce::uint32) juce::jmax (1, samplesPerBlock), 2 };
    compressor.prepare (spec);
    compressor.setAttack (3.f);
    compressor.setRelease (120.f);
    compressor.reset();
    sendBuffer.setSize (2, juce::jmax (1, samplesPerBlock));
    lastOutGain = -1.f;
    lastCompThresh = 1.f;
    lastCompRatio = 0.f;
}

//==============================================================================
FennaryProcessor::PadParams FennaryProcessor::readPad (int pad) const
{
    const auto& q = padPtrs[(size_t) pad];
    PadParams p;
    p.pitch  = q.pitch->load();
    p.decay  = q.decay->load();
    p.cutoff = q.filter->load();
    p.reso   = q.reso->load();
    p.send   = q.send->load();
    const float volDb = q.vol->load();
    p.vol    = volDb <= -59.5f ? 0.f : juce::Decibels::decibelsToGain (volDb);
    const float ang = (q.pan->load() + 1.f) * juce::MathConstants<float>::pi * 0.25f;
    p.panL   = std::cos (ang) * juce::MathConstants<float>::sqrt2;
    p.panR   = std::sin (ang) * juce::MathConstants<float>::sqrt2;
    p.choke  = (int) q.choke->load();
    return p;
}

void FennaryProcessor::triggerPad (int pad, float velocity)
{
    SampleData::Ptr d;
    {
        juce::SpinLock::ScopedTryLockType l (sampleLock);
        if (! l.isLocked()) return;
        d = samples[(size_t) pad];
    }
    if (d == nullptr || d->audio.getNumSamples() < 2) return;

    auto& ps = pads[(size_t) pad];
    if (ps.v[0].active)   // let the previous hit fade out quickly instead of clicking
    {
        ps.v[1] = ps.v[0];
        ps.v[1].fade = 1.f;
        ps.v[1].fadeStep = 1.f / juce::jmax (1.f, 0.004f * (float) currentSampleRate);
    }

    Voice nv;
    nv.data = d;
    nv.active = true;
    nv.velGain = velocity;
    ps.v[0] = nv;

    const int cg = (int) padPtrs[(size_t) pad].choke->load();
    if (cg > 0)
        for (int other = 0; other < numPads; ++other)
            if (other != pad && (int) padPtrs[(size_t) other].choke->load() == cg)
                for (auto& v : pads[(size_t) other].v)
                    if (v.active && v.fadeStep <= 0.f)
                    {
                        v.fade = 1.f;
                        v.fadeStep = 1.f / juce::jmax (1.f, 0.005f * (float) currentSampleRate);
                    }

    padFlash[(size_t) pad].store (1.f);
}

void FennaryProcessor::handleMidi (const juce::MidiMessage& m)
{
    if (m.isNoteOn())
    {
        const int pad = m.getNoteNumber() - firstNote;
        if (pad >= 0 && pad < numPads)
            triggerPad (pad, m.getFloatVelocity());
    }
    else if (m.isAllNotesOff() || m.isAllSoundOff())
    {
        for (auto& ps : pads)
            for (auto& v : ps.v) v.active = false;
    }
}

void FennaryProcessor::renderVoice (Voice& v, const PadParams& pp, juce::AudioBuffer<float>& out, int start, int num)
{
    const auto& buf = v.data->audio;
    const int len = buf.getNumSamples();
    const float* d0 = buf.getReadPointer (0);
    const float* d1 = buf.getNumChannels() > 1 ? buf.getReadPointer (1) : d0;
    float* L  = out.getWritePointer (0) + start;
    float* R  = out.getWritePointer (1) + start;
    float* sL = sendBuffer.getWritePointer (0) + start;
    float* sR = sendBuffer.getWritePointer (1) + start;

    const double ratio = std::pow (2.0, (double) pp.pitch / 12.0) * v.data->sampleRate / currentSampleRate;
    const double endFadeLen = 64.0 * ratio;

    const bool useEnv = pp.decay < 0.995f;
    const float tauMs = 15.f * std::pow (400.f, pp.decay);
    const float envCoef = useEnv ? std::exp (-1.f / (tauMs * 0.001f * (float) currentSampleRate)) : 1.f;

    const bool useFilter = pp.cutoff < 19000.f;
    float a1 = 0.f, a2 = 0.f, a3 = 0.f;
    if (useFilter)
    {
        const float fc = juce::jmin (pp.cutoff, 0.45f * (float) currentSampleRate);
        const float g = std::tan (juce::MathConstants<float>::pi * fc / (float) currentSampleRate);
        const float k = 1.f / (0.707f + pp.reso * pp.reso * 10.f);
        a1 = 1.f / (1.f + g * (g + k));
        a2 = g * a1;
        a3 = g * a2;
    }
    auto lowpass = [&] (int c, float x)
    {
        const float v3 = x - v.ic2[c];
        const float v1 = a1 * v.ic1[c] + a2 * v3;
        const float v2 = v.ic2[c] + a2 * v.ic1[c] + a3 * v3;
        v.ic1[c] = 2.f * v1 - v.ic1[c];
        v.ic2[c] = 2.f * v2 - v.ic2[c];
        return v2;
    };

    const float tl = pp.vol * pp.panL * v.velGain;
    const float tr = pp.vol * pp.panR * v.velGain;
    if (! v.gainInit) { v.gl = tl; v.gr = tr; v.gainInit = true; }
    const float dl = (tl - v.gl) / (float) num;
    const float dr = (tr - v.gr) / (float) num;

    for (int i = 0; i < num; ++i)
    {
        const int idx = (int) v.pos;
        if (idx >= len - 1) { v.active = false; break; }
        const float fr = (float) (v.pos - (double) idx);
        float l = d0[idx] + fr * (d0[idx + 1] - d0[idx]);
        float r = d1[idx] + fr * (d1[idx + 1] - d1[idx]);

        const double remaining = (double) (len - 1) - v.pos;
        v.pos += ratio;
        if (remaining < endFadeLen)
        {
            const float f = (float) (remaining / endFadeLen);
            l *= f; r *= f;
        }
        if (useEnv)
        {
            v.env *= envCoef;
            l *= v.env; r *= v.env;
        }
        if (useFilter) { l = lowpass (0, l); r = lowpass (1, r); }
        if (v.fadeStep > 0.f)
        {
            v.fade -= v.fadeStep;
            if (v.fade <= 0.f) { v.active = false; break; }
            l *= v.fade; r *= v.fade;
        }

        v.gl += dl; v.gr += dr;
        const float ol = l * v.gl, orr = r * v.gr;
        L[i] += ol;  R[i] += orr;
        sL[i] += ol * pp.send;  sR[i] += orr * pp.send;

        if (useEnv && v.env < 0.0005f) { v.active = false; break; }
    }
}

void FennaryProcessor::renderRange (juce::AudioBuffer<float>& buffer, int start, int end)
{
    for (int pad = 0; pad < numPads; ++pad)
    {
        auto& ps = pads[(size_t) pad];
        if (! ps.v[0].active && ! ps.v[1].active) continue;
        const auto pp = readPad (pad);

        for (auto& v : ps.v)
            for (int s = start; v.active && s < end; s += 64)
                renderVoice (v, pp, buffer, s, juce::jmin (64, end - s));
    }
}

void FennaryProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midi)
{
    juce::ScopedNoDenormals noDenormals;
    const int n = buffer.getNumSamples();
    for (int ch = 0; ch < buffer.getNumChannels(); ++ch) buffer.clear (ch, 0, n);
    if (buffer.getNumChannels() < 2) return;

    if (panic.exchange (false))
        for (auto& ps : pads)
            for (auto& v : ps.v) v.active = false;

    keyboardState.processNextMidiBuffer (midi, 0, n, true);
    sendBuffer.setSize (2, n, false, false, true);
    sendBuffer.clear();

    int pos = 0;
    for (const auto meta : midi)
    {
        const int t = juce::jlimit (0, n, meta.samplePosition);
        if (t > pos) { renderRange (buffer, pos, t); pos = t; }
        handleMidi (meta.getMessage());
    }
    if (pos < n) renderRange (buffer, pos, n);

    // Reverb send bus
    juce::Reverb::Parameters rp;
    rp.roomSize = rvSize->load();
    rp.damping = rvDamp->load();
    rp.wetLevel = 0.33f;
    rp.dryLevel = 0.f;
    rp.width = 1.f;
    rp.freezeMode = 0.f;
    reverb.setParameters (rp);
    reverb.processStereo (sendBuffer.getWritePointer (0), sendBuffer.getWritePointer (1), n);
    const float rvLvl = rvLevel->load();
    buffer.addFrom (0, 0, sendBuffer, 0, 0, n, rvLvl);
    buffer.addFrom (1, 0, sendBuffer, 1, 0, n, rvLvl);

    // Compressor (off when the threshold is at 0 dB)
    const float th = cpThresh->load();
    const bool compOn = th < -0.05f;
    if (compOn)
    {
        const float ratio = cpRatio->load();
        if (th != lastCompThresh)  { compressor.setThreshold (th);  lastCompThresh = th; }
        if (ratio != lastCompRatio) { compressor.setRatio (ratio);  lastCompRatio = ratio; }
        juce::dsp::AudioBlock<float> block (buffer);
        auto stereo = block.getSubsetChannelBlock (0, 2);
        juce::dsp::ProcessContextReplacing<float> ctx (stereo);
        compressor.process (ctx);
    }

    // Master volume (+ makeup when the compressor is on)
    const float mDb = masterVol->load();
    float gain = mDb <= -59.5f ? 0.f : juce::Decibels::decibelsToGain (mDb);
    if (compOn) gain *= juce::Decibels::decibelsToGain (cpMakeup->load());
    if (lastOutGain < 0.f) lastOutGain = gain;
    buffer.applyGainRamp (0, n, lastOutGain, gain);
    lastOutGain = gain;

    meterL.store (buffer.getMagnitude (0, 0, n));
    meterR.store (buffer.getMagnitude (1, 0, n));
}

//==============================================================================
bool FennaryProcessor::isAudioFile (const juce::File& f)
{
    return f.hasFileExtension ("wav;aif;aiff;flac;ogg;mp3");
}

bool FennaryProcessor::loadSampleToPad (int pad, const juce::File& file)
{
    if (! juce::isPositiveAndBelow (pad, numPads) || ! file.existsAsFile()) return false;

    std::unique_ptr<juce::AudioFormatReader> reader (formatManager.createReaderFor (file));
    if (reader == nullptr || reader->lengthInSamples < 2 || reader->sampleRate <= 0.0) return false;

    const auto maxLen = (juce::int64) (reader->sampleRate * 60.0);
    const int len = (int) juce::jmin (reader->lengthInSamples, maxLen);
    const int chans = (int) juce::jmin ((unsigned int) 2, reader->numChannels);

    SampleData::Ptr d (new SampleData());
    d->audio.setSize (chans, len);
    if (! reader->read (&d->audio, 0, len, 0, true, chans > 1)) return false;
    d->sampleRate = reader->sampleRate;
    d->file = file;
    d->name = file.getFileNameWithoutExtension();

    {
        juce::SpinLock::ScopedLockType l (sampleLock);
        if (samples[(size_t) pad] != nullptr) graveyard.push_back (samples[(size_t) pad]);
        samples[(size_t) pad] = d;
        padPaths[(size_t) pad] = file.getFullPathName();
    }
    while (graveyard.size() > 32) graveyard.erase (graveyard.begin());

    lastSampleDir = file.getParentDirectory().getFullPathName();
    ++sampleRevision;
    return true;
}

void FennaryProcessor::clearPad (int pad)
{
    if (! juce::isPositiveAndBelow (pad, numPads)) return;
    {
        juce::SpinLock::ScopedLockType l (sampleLock);
        if (samples[(size_t) pad] != nullptr) graveyard.push_back (samples[(size_t) pad]);
        samples[(size_t) pad] = nullptr;
        padPaths[(size_t) pad] = {};
    }
    ++sampleRevision;
}

int FennaryProcessor::fillPadsFromFolder (int firstPad, const juce::File& folder)
{
    auto files = folder.findChildFiles (juce::File::findFiles, false);
    files.removeIf ([] (const juce::File& f) { return ! isAudioFile (f); });
    juce::Array<juce::File> sorted (files);
    std::sort (sorted.begin(), sorted.end(), [] (const juce::File& a, const juce::File& b)
               { return a.getFileName().compareNatural (b.getFileName()) < 0; });

    int loaded = 0;
    for (int i = 0; i < sorted.size() && firstPad + loaded < numPads; ++i)
        if (loadSampleToPad (firstPad + loaded, sorted[i])) ++loaded;
    return loaded;
}

SampleData::Ptr FennaryProcessor::getSample (int pad) const
{
    if (! juce::isPositiveAndBelow (pad, numPads)) return {};
    juce::SpinLock::ScopedLockType l (sampleLock);
    return samples[(size_t) pad];
}

//==============================================================================
std::unique_ptr<juce::XmlElement> FennaryProcessor::createStateXml()
{
    auto st = apvts.copyState();
    st.setProperty ("selectedPad", selectedPad.load(), nullptr);
    st.setProperty ("lastDir", lastSampleDir, nullptr);
    for (int i = 0; i < numPads; ++i)
        st.setProperty ("path" + juce::String (i + 1), padPaths[(size_t) i], nullptr);
    return st.createXml();
}

void FennaryProcessor::restoreFromXml (const juce::XmlElement& xml)
{
    if (! xml.hasTagName (apvts.state.getType())) return;
    auto vt = juce::ValueTree::fromXml (xml);
    if (! vt.isValid()) return;

    apvts.replaceState (vt);
    selectedPad = juce::jlimit (0, numPads - 1, (int) vt.getProperty ("selectedPad", 0));
    if (vt.hasProperty ("lastDir")) lastSampleDir = vt["lastDir"].toString();

    for (int i = 0; i < numPads; ++i)
    {
        const juce::File f (vt["path" + juce::String (i + 1)].toString());
        if (f.getFullPathName().isNotEmpty() && f.existsAsFile())
        {
            if (! loadSampleToPad (i, f)) clearPad (i);
        }
        else
            clearPad (i);
    }
}

void FennaryProcessor::getStateInformation (juce::MemoryBlock& dest)
{
    if (auto xml = createStateXml()) copyXmlToBinary (*xml, dest);
}

void FennaryProcessor::setStateInformation (const void* data, int size)
{
    if (auto xml = getXmlFromBinary (data, size)) restoreFromXml (*xml);
}

//==============================================================================
juce::File FennaryProcessor::getPresetDirectory() const
{
    auto d = juce::File::getSpecialLocation (juce::File::userDocumentsDirectory).getChildFile ("Fennary").getChildFile ("Presets");
    d.createDirectory();
    return d;
}

juce::Array<juce::File> FennaryProcessor::listPresets() const
{
    auto files = getPresetDirectory().findChildFiles (juce::File::findFiles, false, "*.fennary");
    juce::Array<juce::File> sorted (files);
    std::sort (sorted.begin(), sorted.end(), [] (const juce::File& a, const juce::File& b)
               { return a.getFileName().compareNatural (b.getFileName()) < 0; });
    return sorted;
}

bool FennaryProcessor::savePreset (const juce::String& name)
{
    const auto clean = juce::File::createLegalFileName (name.trim());
    if (clean.isEmpty()) return false;
    auto file = getPresetDirectory().getChildFile (clean + ".fennary");
    auto xml = createStateXml();
    if (xml == nullptr || ! xml->writeTo (file)) return false;
    currentPresetName = clean;
    return true;
}

bool FennaryProcessor::loadPreset (const juce::File& file)
{
    auto xml = juce::XmlDocument::parse (file);
    if (xml == nullptr || ! xml->hasTagName (apvts.state.getType())) return false;
    restoreFromXml (*xml);
    currentPresetName = file.getFileNameWithoutExtension();
    return true;
}

juce::AudioProcessorEditor* FennaryProcessor::createEditor()
{
    return new FennaryEditor (*this);
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new FennaryProcessor();
}
