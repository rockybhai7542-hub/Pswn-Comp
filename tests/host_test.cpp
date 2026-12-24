// Loads the built VST3 through JUCE's plugin host, as a DAW would, and checks its audio.
#include <juce_audio_processors/juce_audio_processors.h>
#include <cstdio>

int main (int argc, char** argv)
{
    juce::ScopedJuceInitialiser_GUI init;
    if (argc < 2) { std::puts ("usage: host_test <plugin.vst3>"); return 2; }

    int failures = 0;
    auto check = [&failures] (bool ok, const juce::String& what)
    {
        std::printf ("%s  %s\n", ok ? "PASS" : "FAIL", what.toRawUTF8());
        if (! ok) ++failures;
    };

    juce::VST3PluginFormat format;
    juce::OwnedArray<juce::PluginDescription> found;
    format.findAllTypesForFile (found, argv[1]);
    check (found.size() == 1, "plugin is discovered");
    if (found.isEmpty()) return 1;

    juce::String error;
    auto plugin = format.createInstanceFromDescription (*found[0], 48000.0, 512, error);
    check (plugin != nullptr, "plugin instantiates " + error);
    if (plugin == nullptr) return 1;

    auto set = [&plugin] (const juce::String& name, float normalised)
    {
        for (auto* p : plugin->getParameters())
            if (p->getName (64) == name) { p->setValue (normalised); return; }
        std::printf ("missing parameter %s\n", name.toRawUTF8());
    };

    juce::MidiBuffer midi;
    auto render = [&] (int blockSize)
    {
        juce::AudioBuffer<float> buffer (juce::jmax (plugin->getTotalNumInputChannels(),
                                                     plugin->getTotalNumOutputChannels()), blockSize);
        float peak = 0, phase = 0;
        bool finite = true;
        for (int block = 0; block < 200; ++block)
        {
            buffer.clear();
            for (int i = 0; i < blockSize; ++i)
            {
                const float x = 0.9f * std::sin (phase);
                phase += juce::MathConstants<float>::twoPi * 1000.0f / 48000.0f;
                buffer.setSample (0, i, x);
                buffer.setSample (1, i, x);
            }
            plugin->processBlock (buffer, midi);
            for (int i = 0; i < blockSize; ++i)
            {
                finite = finite && std::isfinite (buffer.getSample (0, i));
                if (block > 150) peak = juce::jmax (peak, std::abs (buffer.getSample (0, i)));
            }
        }
        check (finite, "output is finite");
        return juce::Decibels::gainToDecibels (peak);
    };

    for (int os = 0; os < 3; ++os)
    {
        plugin->releaseResources();
        plugin->prepareToPlay (48000.0, 512);
        set ("Oversampling", float (os) * 0.5f);
        set ("Bypass", 0.0f);
        const float compressed = render (512);
        check (compressed < -9.0f && compressed > -20.0f,
               "oversampling " + juce::String (os) + " compresses, peak " + juce::String (compressed, 2) + " dB");
        set ("Bypass", 1.0f);
        const float bypassed = render (480);
        check (std::abs (bypassed - juce::Decibels::gainToDecibels (0.9f)) < 0.3f,
               "bypass restores level, peak " + juce::String (bypassed, 2) + " dB");
    }

    juce::MemoryBlock saved;
    set ("Bypass", 0.0f);
    set ("Threshold", 0.25f);
    render (512);
    plugin->getStateInformation (saved);
    set ("Threshold", 0.75f);
    render (512);
    plugin->setStateInformation (saved.getData(), int (saved.getSize()));
    render (512);
    float restored = -1;
    for (auto* p : plugin->getParameters())
        if (p->getName (64) == "Threshold") restored = p->getValue();
    check (std::abs (restored - 0.25f) < 0.01f, "state save and restore");

    std::printf ("%d failure(s)\n", failures);
    return failures == 0 ? 0 : 1;
}
