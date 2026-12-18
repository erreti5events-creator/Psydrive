#include "DriveProcessor.h"
#include "DriveEditor.h"

using namespace juce;

namespace
{
    std::unique_ptr<AudioParameterFloat> fl (const String& id, const String& name, float lo, float hi, float def,
                                             const String& unit, float skew = 1.0f, float step = 0.1f)
    {
        return std::make_unique<AudioParameterFloat> (ParameterID { id, 1 }, name, NormalisableRange<float> (lo, hi, step, skew), def,
                                                      AudioParameterFloatAttributes().withLabel (unit));
    }
    std::unique_ptr<AudioParameterBool> bl (const String& id, const String& name, bool def)
    {
        return std::make_unique<AudioParameterBool> (ParameterID { id, 1 }, name, def);
    }
    std::unique_ptr<AudioParameterChoice> ch (const String& id, const String& name, const StringArray& items, int def)
    {
        return std::make_unique<AudioParameterChoice> (ParameterID { id, 1 }, name, items, def);
    }
}

PsyDriveProcessor::PsyDriveProcessor()
    : AudioProcessor (BusesProperties()
                          .withInput  ("Input",  AudioChannelSet::stereo(), true)
                          .withOutput ("Output", AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "PARAMS", createLayout())
{
    for (auto& a : uiBand) a.store (0.0f);
}

AudioProcessorValueTreeState::ParameterLayout PsyDriveProcessor::createLayout()
{
    AudioProcessorValueTreeState::ParameterLayout l;

    l.add (fl ("inDb",  "Input",  -24.0f, 24.0f, 0.0f, "dB"));
    l.add (fl ("outDb", "Output", -24.0f, 24.0f, 0.0f, "dB"));
    l.add (fl ("mix",   "Mix",    0.0f, 100.0f, 100.0f, "%"));
    l.add (fl ("xo1", "Crossover 1", 20.0f, 500.0f, 110.0f, "Hz", 0.45f));
    l.add (fl ("xo2", "Crossover 2", 100.0f, 5000.0f, 500.0f, "Hz", 0.4f));
    l.add (fl ("xo3", "Crossover 3", 500.0f, 16000.0f, 3500.0f, "Hz", 0.4f));
    l.add (ch ("os", "Oversampling", StringArray { "Off", "2x", "4x" }, 1));
    l.add (bl ("safety", "Safety Clip", true));

    struct Def { int style; float drive, mix, level; };
    const Def defs[psydrive::kBands] = {
        { psydrive::StyleSmoothTape, 6.0f, 100.0f, 0.0f },
        { psydrive::StyleWarmTube,   12.0f, 100.0f, 0.0f },
        { psydrive::StyleHeavy,      10.0f, 100.0f, -2.0f },
        { psydrive::StyleCleanTube,  4.0f, 60.0f, 0.0f } };

    StringArray styles;
    for (int s = 0; s < psydrive::kNumStyles; ++s) styles.add (psydrive::styleName (s));

    for (int k = 0; k < psydrive::kBands; ++k)
    {
        const String p = "b" + String (k + 1);
        const String n = "Band " + String (k + 1) + " ";
        l.add (bl (p + "on", n + "On", true));
        l.add (bl (p + "mute", n + "Mute", false));
        l.add (bl (p + "solo", n + "Solo", false));
        l.add (ch (p + "style", n + "Style", styles, defs[k].style));
        l.add (fl (p + "drive", n + "Drive", 0.0f, 48.0f, defs[k].drive, "dB"));
        l.add (fl (p + "level", n + "Level", -24.0f, 12.0f, defs[k].level, "dB"));
        l.add (fl (p + "mix",   n + "Mix", 0.0f, 100.0f, defs[k].mix, "%"));
        l.add (fl (p + "bias",  n + "Bias", -100.0f, 100.0f, 0.0f, "%"));
        l.add (fl (p + "dyn",   n + "Dynamics", -100.0f, 100.0f, 0.0f, "%"));
        l.add (fl (p + "width", n + "Width", 0.0f, 200.0f, 100.0f, "%"));
    }
    return l;
}

psydrive::Params PsyDriveProcessor::readParams() const
{
    psydrive::Params p;
    p.inDb = get ("inDb"); p.outDb = get ("outDb"); p.mix = get ("mix") * 0.01f;
    p.xo[0] = get ("xo1"); p.xo[1] = get ("xo2"); p.xo[2] = get ("xo3");
    p.os = (int) get ("os");
    p.safety = get ("safety") > 0.5f;
    for (int k = 0; k < psydrive::kBands; ++k)
    {
        const String s = "b" + String (k + 1);
        auto& b = p.b[k];
        b.on = get (s + "on") > 0.5f; b.mute = get (s + "mute") > 0.5f; b.solo = get (s + "solo") > 0.5f;
        b.style = (int) get (s + "style");
        b.driveDb = get (s + "drive"); b.levelDb = get (s + "level"); b.mix = get (s + "mix") * 0.01f;
        b.bias = get (s + "bias") * 0.01f; b.dyn = get (s + "dyn") * 0.01f; b.width = get (s + "width") * 0.01f;
    }
    return p;
}

bool PsyDriveProcessor::isBusesLayoutSupported (const BusesLayout& l) const
{
    const auto o = l.getMainOutputChannelSet();
    return (o == AudioChannelSet::mono() || o == AudioChannelSet::stereo()) && o == l.getMainInputChannelSet();
}

void PsyDriveProcessor::prepareToPlay (double sampleRate, int samplesPerBlock)
{
    engine.prepare (sampleRate);
    scratch.assign ((size_t) jmax (1, samplesPerBlock) + 8, 0.0f);
    lastLatency = -1;
}

void PsyDriveProcessor::processBlock (AudioBuffer<float>& buffer, MidiBuffer&)
{
    ScopedNoDenormals noDenormals;
    const int n = buffer.getNumSamples(), numCh = buffer.getNumChannels();
    for (int c = getTotalNumInputChannels(); c < numCh; ++c) buffer.clear (c, 0, n);
    if (n < 1 || numCh < 1) return;

    const auto p = readParams();
    const int lat = psydrive::latencyFor (p.os);
    if (lat != lastLatency) { lastLatency = lat; setLatencySamples (lat); }

    if ((int) scratch.size() < n) scratch.assign ((size_t) n + 8, 0.0f);

    float* L = buffer.getWritePointer (0);
    if (numCh >= 2)
        engine.process (L, buffer.getWritePointer (1), n, p);
    else
    {
        std::copy (L, L + n, scratch.begin());
        engine.process (L, scratch.data(), n, p);
    }

    for (int k = 0; k < psydrive::kBands; ++k) uiBand[k].store (engine.bandPeak (k));
    uiOut.store (buffer.getMagnitude (0, n));
}

AudioProcessorEditor* PsyDriveProcessor::createEditor() { return new PsyDriveEditor (*this); }

void PsyDriveProcessor::getStateInformation (MemoryBlock& destData)
{
    auto state = apvts.copyState();
    if (auto xml = state.createXml()) copyXmlToBinary (*xml, destData);
}

void PsyDriveProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    if (auto xml = getXmlFromBinary (data, sizeInBytes))
        if (xml->hasTagName (apvts.state.getType()))
            apvts.replaceState (ValueTree::fromXml (*xml));
}

AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new PsyDriveProcessor(); }
