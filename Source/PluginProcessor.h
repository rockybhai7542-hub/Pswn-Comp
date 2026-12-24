#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_dsp/juce_dsp.h>
#include "CompressorEngine.h"

struct MeterPoint { float inPeak = 0, outPeak = 0, reductionDb = 0; };

class PswnCompProcessor : public juce::AudioProcessor, private juce::Timer
{
public:
    PswnCompProcessor();
    ~PswnCompProcessor() override { stopTimer(); }

    void prepareToPlay (double sampleRate, int blockSize) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout&) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    using juce::AudioProcessor::processBlock;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }
    const juce::String getName() const override { return JucePlugin_Name; }
    bool acceptsMidi() const override { return false; }
    bool producesMidi() const override { return false; }
    double getTailLengthSeconds() const override { return 0.0; }
    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram (int) override {}
    const juce::String getProgramName (int) override { return {}; }
    void changeProgramName (int, const juce::String&) override {}
    void getStateInformation (juce::MemoryBlock&) override;
    void setStateInformation (const void*, int) override;
    juce::AudioProcessorParameter* getBypassParameter() const override { return state.getParameter ("bypass"); }

    /** Called by the editor to drain the history. Returns the number of points written. */
    int readMeters (MeterPoint* dest, int maxPoints);

    juce::AudioProcessorValueTreeState state;

private:
    static juce::AudioProcessorValueTreeState::ParameterLayout createLayout();
    float value (const char* id) const { return state.getRawParameterValue (id)->load(); }
    pswn::Settings readSettings() const;
    int oversamplingIndex() const { return juce::jlimit (0, 2, juce::roundToInt (value ("oversampling"))); }
    void configure (bool force);
    void pushMeter (const MeterPoint&);
    void timerCallback() override;

    pswn::CompressorEngine engine;
    std::array<std::unique_ptr<juce::dsp::Oversampling<float>>, 2> oversamplers; // 2x, 4x
    juce::AudioBuffer<float> work; // main L/R + detector L/R
    double baseRate = 44100.0;
    int maxBlock = 0, currentOs = -1, currentLookahead = -1;
    std::atomic<int> latency { 0 };

    static constexpr int fifoSize = 1024;
    juce::AbstractFifo fifo { fifoSize };
    std::array<MeterPoint, fifoSize> points;
    MeterPoint pending;
    int pendingCount = 0;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (PswnCompProcessor)
};
