#pragma once
#include "PluginProcessor.h"

class PswnLookAndFeel : public juce::LookAndFeel_V4
{
public:
    PswnLookAndFeel();
    void drawRotarySlider (juce::Graphics&, int x, int y, int w, int h, float position,
                           float startAngle, float endAngle, juce::Slider&) override;
    void drawToggleButton (juce::Graphics&, juce::ToggleButton&, bool highlighted, bool down) override;
};

/** Scrolling level and gain reduction history. Drag vertically to move the threshold. */
class HistoryGraph : public juce::Component
{
public:
    explicit HistoryGraph (PswnCompProcessor&);
    void push (const MeterPoint&);
    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;

private:
    PswnCompProcessor& processor;
    juce::RangedAudioParameter& threshold;
    std::array<MeterPoint, 800> history {};
    int head = 0;
    float dragStart = 0;
};

class TransferCurve : public juce::Component
{
public:
    explicit TransferCurve (PswnCompProcessor& p) : processor (p) { setInterceptsMouseClicks (false, false); }
    void paint (juce::Graphics&) override;
    float inputDb = -100.0f;

private:
    PswnCompProcessor& processor;
};

class Meters : public juce::Component
{
public:
    void update (const MeterPoint& peak);
    void paint (juce::Graphics&) override;

private:
    float in = -100.0f, out = -100.0f, reduction = 0.0f, maxReduction = 0.0f, needle = 0.0f;
    int holdFrames = 0;
};

class Knob : public juce::Component
{
public:
    Knob (PswnCompProcessor&, const juce::String& id, const juce::String& title);
    void resized() override;

private:
    juce::Label label;
    juce::Slider slider;
    juce::AudioProcessorValueTreeState::SliderAttachment attachment;
};

class PswnCompEditor : public juce::AudioProcessorEditor, private juce::Timer
{
public:
    explicit PswnCompEditor (PswnCompProcessor&);
    ~PswnCompEditor() override;
    void paint (juce::Graphics&) override;
    void resized() override;
    void refresh();

private:
    void timerCallback() override { refresh(); }
    void drawFaceplate();

    juce::Image faceplate;

    PswnCompProcessor& processor;
    PswnLookAndFeel look;
    juce::Component content; // laid out at a fixed size, then scaled to the window
    HistoryGraph graph;
    TransferCurve curve;
    Meters meters;

    juce::OwnedArray<Knob> knobs;
    juce::OwnedArray<juce::ComboBox> combos;
    juce::OwnedArray<juce::ToggleButton> toggles;
    juce::OwnedArray<juce::AudioProcessorValueTreeState::ComboBoxAttachment> comboAttachments;
    juce::OwnedArray<juce::AudioProcessorValueTreeState::ButtonAttachment> buttonAttachments;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (PswnCompEditor)
};
