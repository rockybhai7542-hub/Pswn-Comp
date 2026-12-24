#include "PluginProcessor.h"
#include "PluginEditor.h"

using APVTS = juce::AudioProcessorValueTreeState;

PswnCompProcessor::PswnCompProcessor()
    : AudioProcessor (BusesProperties()
                          .withInput ("Input", juce::AudioChannelSet::stereo(), true)
                          .withOutput ("Output", juce::AudioChannelSet::stereo(), true)
                          .withInput ("Sidechain", juce::AudioChannelSet::stereo(), false)),
      state (*this, nullptr, "PswnComp", createLayout())
{
    startTimerHz (15);
}

APVTS::ParameterLayout PswnCompProcessor::createLayout()
{
    APVTS::ParameterLayout layout;

    auto addFloat = [&layout] (const char* id, const char* name, float lo, float hi, float def,
                               const char* unit, float centre = 0.0f)
    {
        juce::NormalisableRange<float> range (lo, hi);
        if (centre > 0.0f) range.setSkewForCentre (centre);

        auto toText = [unit = juce::String (unit)] (float v, int)
        {
            const int decimals = std::abs (v) >= 100.0f ? 0 : std::abs (v) >= 10.0f ? 1 : 2;
            return juce::String (v, decimals) + (unit.isEmpty() ? "" : " " + unit);
        };

        layout.add (std::make_unique<juce::AudioParameterFloat> (
            juce::ParameterID { id, 1 }, name, range, def,
            juce::AudioParameterFloatAttributes().withStringFromValueFunction (toText)));
    };

    juce::NormalisableRange<float> ratio (1.0f, 100.0f);
    ratio.setSkewForCentre (4.0f);
    layout.add (std::make_unique<juce::AudioParameterFloat> (
        juce::ParameterID { "ratio", 1 }, "Ratio", ratio, 4.0f,
        juce::AudioParameterFloatAttributes()
            .withStringFromValueFunction ([] (float v, int)
                { return v >= 99.5f ? juce::String ("inf:1") : juce::String (v, v < 10 ? 2 : 1) + ":1"; })
            .withValueFromStringFunction ([] (const juce::String& t)
                { return t.startsWithIgnoreCase ("inf") ? 100.0f : t.getFloatValue(); })));

    addFloat ("threshold", "Threshold", -60.0f, 0.0f, -18.0f, "dB");
    addFloat ("knee",      "Knee",        0.0f, 36.0f, 6.0f, "dB");
    addFloat ("range",     "Range",       0.0f, 60.0f, 60.0f, "dB");
    addFloat ("attack",    "Attack",    0.005f, 250.0f, 10.0f, "ms", 10.0f);
    addFloat ("release",   "Release",    10.0f, 2500.0f, 150.0f, "ms", 250.0f);
    addFloat ("lookahead", "Lookahead",   0.0f, 20.0f, 0.0f, "ms", 5.0f);
    addFloat ("hold",      "Hold",        0.0f, 500.0f, 0.0f, "ms", 50.0f);
    addFloat ("input",     "Input",     -30.0f, 30.0f, 0.0f, "dB");
    addFloat ("makeup",    "Makeup",    -12.0f, 30.0f, 0.0f, "dB");
    addFloat ("mix",       "Mix",         0.0f, 100.0f, 100.0f, "%");
    addFloat ("output",    "Output",    -30.0f, 30.0f, 0.0f, "dB");
    addFloat ("link",      "Stereo Link", 0.0f, 100.0f, 100.0f, "%");
    addFloat ("schp",      "SC High Pass", 20.0f, 2000.0f, 20.0f, "Hz", 200.0f);
    addFloat ("sclp",      "SC Low Pass", 200.0f, 20000.0f, 20000.0f, "Hz", 2000.0f);

    auto addChoice = [&layout] (const char* id, const char* name, const juce::StringArray& items)
    {
        layout.add (std::make_unique<juce::AudioParameterChoice> (juce::ParameterID { id, 1 }, name, items, 0));
    };
    addChoice ("style", "Style", { "Clean", "Classic", "Opto", "Vocal", "Mastering", "Bus", "Punch", "Pumping" });
    addChoice ("mode", "Channel Mode", { "Stereo", "Mid Only", "Side Only" });
    addChoice ("oversampling", "Oversampling", { "Off", "2x", "4x" });

    auto addBool = [&layout] (const char* id, const char* name)
    {
        layout.add (std::make_unique<juce::AudioParameterBool> (juce::ParameterID { id, 1 }, name, false));
    };
    addBool ("autorelease", "Auto Release");
    addBool ("autogain", "Auto Gain");
    addBool ("extsc", "External Sidechain");
    addBool ("sclisten", "Sidechain Listen");
    addBool ("bypass", "Bypass");

    return layout;
}

bool PswnCompProcessor::isBusesLayoutSupported (const BusesLayout& layout) const
{
    const auto main = layout.getMainOutputChannelSet();
    if (main != layout.getMainInputChannelSet()) return false;
    if (main != juce::AudioChannelSet::mono() && main != juce::AudioChannelSet::stereo()) return false;

    const auto sc = layout.getChannelSet (true, 1);
    return sc.isDisabled() || sc == juce::AudioChannelSet::mono() || sc == juce::AudioChannelSet::stereo();
}

pswn::Settings PswnCompProcessor::readSettings() const
{
    pswn::Settings s;
    s.inputDb = value ("input");        s.thresholdDb = value ("threshold");
    s.ratio = value ("ratio");          s.kneeDb = value ("knee");
    s.rangeDb = value ("range");        s.attackMs = value ("attack");
    s.releaseMs = value ("release");    s.holdMs = value ("hold");
    s.makeupDb = value ("makeup");      s.outputDb = value ("output");
    s.mix = value ("mix") * 0.01f;      s.link = value ("link") * 0.01f;
    s.scHighPassHz = value ("schp");    s.scLowPassHz = value ("sclp");
    s.autoRelease = value ("autorelease") > 0.5f;
    s.autoGain = value ("autogain") > 0.5f;
    s.scListen = value ("sclisten") > 0.5f;
    s.bypass = value ("bypass") > 0.5f;
    s.style = pswn::Style (juce::roundToInt (value ("style")));
    s.mode = pswn::ChannelMode (juce::roundToInt (value ("mode")));
    return s;
}

// Real-time safe: every buffer is allocated in prepareToPlay.
void PswnCompProcessor::configure (bool force)
{
    const int os = oversamplingIndex();
    const int lookahead = juce::roundToInt (value ("lookahead") * 0.001 * baseRate);

    if (force || os != currentOs)
    {
        engine.prepare (baseRate * (1 << os));
        for (auto& o : oversamplers) o->reset();
    }

    if (force || os != currentOs || lookahead != currentLookahead)
    {
        engine.setLookaheadSamples (lookahead << os);
        const int osLatency = os > 0 ? juce::roundToInt (oversamplers[size_t (os - 1)]->getLatencyInSamples()) : 0;
        latency = lookahead + osLatency;
    }

    currentOs = os;
    currentLookahead = lookahead;
}

void PswnCompProcessor::timerCallback()
{
    if (latency.load() != getLatencySamples())
        setLatencySamples (latency.load());
}

void PswnCompProcessor::prepareToPlay (double sampleRate, int samplesPerBlock)
{
    baseRate = sampleRate;
    maxBlock = juce::jmax (1, samplesPerBlock);
    work.setSize (4, maxBlock);

    for (size_t i = 0; i < oversamplers.size(); ++i)
    {
        oversamplers[i] = std::make_unique<juce::dsp::Oversampling<float>> (
            4, i + 1, juce::dsp::Oversampling<float>::filterHalfBandFIREquiripple, true, true);
        oversamplers[i]->initProcessing (size_t (maxBlock));
    }

    configure (true);
    setLatencySamples (latency.load());
    fifo.reset();
    pending = {};
    pendingCount = 0;
}

void PswnCompProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
{
    juce::ScopedNoDenormals noDenormals;

    auto main = getBusBuffer (buffer, false, 0);
    const int numMain = juce::jmin (2, main.getNumChannels());
    if (numMain == 0 || maxBlock == 0) return;

    juce::AudioBuffer<float> sidechain;
    if (getBusCount (true) > 1 && getBus (true, 1)->isEnabled())
        sidechain = getBusBuffer (buffer, true, 1);

    const bool external = value ("extsc") > 0.5f && sidechain.getNumChannels() > 0;
    configure (false);
    engine.setSettings (readSettings());

    // Hosts may send blocks larger than announced, so process in chunks.
    for (int start = 0; start < buffer.getNumSamples(); start += maxBlock)
    {
        const int n = juce::jmin (maxBlock, buffer.getNumSamples() - start);
        work.clear();

        for (int c = 0; c < numMain; ++c)
        {
            work.copyFrom (c, 0, main, c, start, n);
            if (external)
                work.copyFrom (c + 2, 0, sidechain, juce::jmin (c, sidechain.getNumChannels() - 1), start, n);
            else
                work.copyFrom (c + 2, 0, main, c, start, n);
        }

        auto block = juce::dsp::AudioBlock<float> (work).getSubBlock (0, size_t (n));
        auto processBlockAtRate = currentOs > 0 ? oversamplers[size_t (currentOs - 1)]->processSamplesUp (block) : block;

        const int factor = 1 << currentOs;
        const int samplesPerPoint = juce::jmax (1, int (baseRate / 200.0)) * factor;

        for (size_t i = 0; i < processBlockAtRate.getNumSamples(); ++i)
        {
            float io[2] = {}, sc[2] = {};
            for (int c = 0; c < numMain; ++c)
            {
                io[c] = processBlockAtRate.getSample (c, int (i));
                sc[c] = processBlockAtRate.getSample (c + 2, int (i));
                pending.inPeak = juce::jmax (pending.inPeak, std::abs (io[c]));
            }

            const float gr = engine.processFrame (io, sc, numMain, external);
            pending.reductionDb = juce::jmax (pending.reductionDb, gr);

            for (int c = 0; c < numMain; ++c)
            {
                processBlockAtRate.setSample (c, int (i), io[c]);
                pending.outPeak = juce::jmax (pending.outPeak, std::abs (io[c]));
            }

            if (++pendingCount >= samplesPerPoint)
            {
                pushMeter (pending);
                pending = {};
                pendingCount = 0;
            }
        }

        if (currentOs > 0)
            oversamplers[size_t (currentOs - 1)]->processSamplesDown (block);

        for (int c = 0; c < numMain; ++c)
            main.copyFrom (c, start, work, c, 0, n);
    }
}

void PswnCompProcessor::pushMeter (const MeterPoint& p)
{
    const auto scope = fifo.write (1); // dropped when the editor is closed and the FIFO is full
    if (scope.blockSize1 > 0) points[size_t (scope.startIndex1)] = p;
}

int PswnCompProcessor::readMeters (MeterPoint* dest, int maxPoints)
{
    const auto scope = fifo.read (juce::jmin (maxPoints, fifo.getNumReady()));
    int n = 0;
    scope.forEach ([&] (int index) { dest[n++] = points[size_t (index)]; });
    return n;
}

void PswnCompProcessor::getStateInformation (juce::MemoryBlock& dest)
{
    if (auto xml = state.copyState().createXml())
        copyXmlToBinary (*xml, dest);
}

void PswnCompProcessor::setStateInformation (const void* data, int size)
{
    if (auto xml = getXmlFromBinary (data, size))
        if (xml->hasTagName (state.state.getType()))
            state.replaceState (juce::ValueTree::fromXml (*xml));
}

juce::AudioProcessorEditor* PswnCompProcessor::createEditor() { return new PswnCompEditor (*this); }

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new PswnCompProcessor(); }
