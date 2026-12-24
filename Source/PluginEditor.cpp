#include "PluginEditor.h"

namespace
{
    constexpr int baseWidth = 980, baseHeight = 600;
    constexpr float floorDb = -60.0f;

    const juce::Colour background (0xff17161c), panel (0xff201f27), outline (0xff34323e),
                       text (0xffe9e6df), dim (0xff8c8996), accent (0xff6fe3b4), reductionColour (0xffff6b6b),
                       amber (0xffffc457);

    float dbToY (float db, float height) { return juce::jlimit (0.0f, height, db / floorDb * height); }
}

PswnLookAndFeel::PswnLookAndFeel()
{
    setColour (juce::Slider::textBoxTextColourId, text);
    setColour (juce::Slider::textBoxOutlineColourId, juce::Colours::transparentBlack);
    setColour (juce::Label::textColourId, dim);
    setColour (juce::ComboBox::backgroundColourId, panel);
    setColour (juce::ComboBox::outlineColourId, outline);
    setColour (juce::ComboBox::textColourId, text);
    setColour (juce::ComboBox::arrowColourId, accent);
    setColour (juce::PopupMenu::backgroundColourId, panel);
    setColour (juce::PopupMenu::textColourId, text);
    setColour (juce::PopupMenu::highlightedBackgroundColourId, outline);
}

void PswnLookAndFeel::drawRotarySlider (juce::Graphics& g, int x, int y, int w, int h, float position,
                                        float startAngle, float endAngle, juce::Slider& slider)
{
    const auto bounds = juce::Rectangle<int> (x, y, w, h).toFloat().reduced (4.0f);
    const float radius = juce::jmin (bounds.getWidth(), bounds.getHeight()) * 0.5f;
    const auto centre = bounds.getCentre();
    const float angle = startAngle + position * (endAngle - startAngle);

    auto arc = [&] (float from, float to, juce::Colour colour)
    {
        juce::Path p;
        p.addCentredArc (centre.x, centre.y, radius - 2.0f, radius - 2.0f, 0.0f, from, to, true);
        g.setColour (colour);
        g.strokePath (p, juce::PathStrokeType (3.5f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    };

    arc (startAngle, endAngle, outline);
    // Bipolar controls fill from their centre.
    const bool bipolar = slider.getMinimum() < 0 && slider.getMaximum() > 0 && juce::approximatelyEqual (slider.getMaximum(), -slider.getMinimum());
    arc (bipolar ? (startAngle + endAngle) * 0.5f : startAngle, angle, accent);

    g.setColour (panel.brighter (0.12f));
    g.fillEllipse (juce::Rectangle<float> (radius * 1.35f, radius * 1.35f).withCentre (centre));
    g.setColour (text);
    g.drawLine ({ centre.getPointOnCircumference (radius * 0.25f, angle),
                  centre.getPointOnCircumference (radius * 0.6f, angle) }, 2.5f);
}

void PswnLookAndFeel::drawToggleButton (juce::Graphics& g, juce::ToggleButton& b, bool highlighted, bool)
{
    const auto r = b.getLocalBounds().toFloat().reduced (1.0f);
    const bool on = b.getToggleState();
    const auto colour = b.getButtonText() == "Bypass" ? amber : accent;

    g.setColour (on ? colour : highlighted ? outline : panel);
    g.fillRoundedRectangle (r, 5.0f);
    g.setColour (on ? colour : outline);
    g.drawRoundedRectangle (r, 5.0f, 1.0f);
    g.setColour (on ? background : text);
    g.setFont (juce::FontOptions (13.0f));
    g.drawText (b.getButtonText(), b.getLocalBounds(), juce::Justification::centred);
}

HistoryGraph::HistoryGraph (PswnCompProcessor& p)
    : processor (p), threshold (*p.state.getParameter ("threshold"))
{
    setMouseCursor (juce::MouseCursor::UpDownResizeCursor);
}

void HistoryGraph::push (const MeterPoint& p)
{
    history[size_t (head)] = p;
    head = (head + 1) % int (history.size());
}

void HistoryGraph::paint (juce::Graphics& g)
{
    const auto w = float (getWidth()), h = float (getHeight());
    g.setColour (panel);
    g.fillRoundedRectangle (getLocalBounds().toFloat(), 8.0f);

    g.setFont (juce::FontOptions (11.0f));
    for (int db = -12; db > int (floorDb); db -= 12)
    {
        const float y = dbToY (float (db), h);
        g.setColour (outline);
        g.drawHorizontalLine (int (y), 0.0f, w);
        g.setColour (dim);
        g.drawText (juce::String (db), int (w) - 34, int (y) - 14, 30, 13, juce::Justification::right);
    }

    juce::Path input, output, reduction;
    const int n = int (history.size());
    input.startNewSubPath (0, h);
    reduction.startNewSubPath (0, 0);

    for (int i = 0; i < n; ++i)
    {
        const auto& p = history[size_t ((head + i) % n)];
        const float x = w * float (i) / float (n - 1);
        input.lineTo (x, dbToY (pswn::gainToDb (p.inPeak), h));
        const float oy = dbToY (pswn::gainToDb (p.outPeak), h);
        if (i == 0) output.startNewSubPath (x, oy); else output.lineTo (x, oy);
        reduction.lineTo (x, dbToY (-p.reductionDb, h));
    }
    input.lineTo (w, h);
    input.closeSubPath();

    g.setColour (juce::Colour (0xff4a4858).withAlpha (0.75f));
    g.fillPath (input);
    g.setColour (accent);
    g.strokePath (output, juce::PathStrokeType (1.4f));

    juce::Path fill (reduction);
    fill.lineTo (w, 0);
    fill.closeSubPath();
    g.setColour (reductionColour.withAlpha (0.2f));
    g.fillPath (fill);
    g.setColour (reductionColour);
    g.strokePath (reduction, juce::PathStrokeType (1.8f));

    const float db = processor.state.getRawParameterValue ("threshold")->load();
    const float ty = dbToY (db, h);
    g.setColour (amber);
    const float dashes[] = { 6.0f, 4.0f };
    g.drawDashedLine ({ 0.0f, ty, w, ty }, dashes, 2, 1.2f);
    g.drawText ("Threshold " + juce::String (db, 1) + " dB", int (w) - 180,
                juce::jlimit (0, int (h) - 14, int (ty) + 3), 140, 13, juce::Justification::right);
}

void HistoryGraph::mouseDown (const juce::MouseEvent&)
{
    dragStart = threshold.convertFrom0to1 (threshold.getValue());
    threshold.beginChangeGesture();
}

void HistoryGraph::mouseDrag (const juce::MouseEvent& e)
{
    const float db = dragStart + float (e.getDistanceFromDragStartY()) / float (getHeight()) * floorDb;
    threshold.setValueNotifyingHost (threshold.convertTo0to1 (juce::jlimit (floorDb, 0.0f, db)));
}

void HistoryGraph::mouseUp (const juce::MouseEvent&) { threshold.endChangeGesture(); }

void TransferCurve::paint (juce::Graphics& g)
{
    auto v = [this] (const char* id) { return processor.state.getRawParameterValue (id)->load(); };
    const auto ch = pswn::characterFor (pswn::Style (juce::roundToInt (v ("style"))));

    g.setColour (background.withAlpha (0.88f));
    g.fillRoundedRectangle (getLocalBounds().toFloat(), 6.0f);
    g.setColour (outline);
    g.drawRoundedRectangle (getLocalBounds().toFloat().reduced (0.5f), 6.0f, 1.0f);

    const auto area = getLocalBounds().toFloat().reduced (8.0f);
    g.drawLine ({ area.getBottomLeft(), area.getTopRight() }, 1.0f);

    auto point = [&] (float in)
    {
        const float out = in - pswn::gainReductionDb (in, v ("threshold"), v ("ratio"),
                                                      v ("knee") + ch.extraKneeDb, v ("range"), ch.slopeScale);
        return juce::Point<float> (area.getX() + (1.0f - in / floorDb) * area.getWidth(),
                                   area.getY() + juce::jlimit (0.0f, 1.0f, out / floorDb) * area.getHeight());
    };

    juce::Path p;
    p.startNewSubPath (point (floorDb));
    for (float in = floorDb + 0.5f; in <= 0.0f; in += 0.5f) p.lineTo (point (in));
    g.setColour (accent);
    g.strokePath (p, juce::PathStrokeType (2.0f));

    if (inputDb > floorDb)
    {
        g.setColour (amber);
        g.fillEllipse (juce::Rectangle<float> (7, 7).withCentre (point (juce::jmin (0.0f, inputDb))));
    }
}

void Meters::update (const MeterPoint& p)
{
    in = juce::jmax (pswn::gainToDb (p.inPeak), in - 1.2f);
    out = juce::jmax (pswn::gainToDb (p.outPeak), out - 1.2f);
    reduction = juce::jmax (p.reductionDb, reduction - 0.8f);

    if (reduction >= maxReduction || --holdFrames <= 0)
    {
        maxReduction = reduction;
        holdFrames = 45;
    }
    repaint();
}

void Meters::paint (juce::Graphics& g)
{
    const int columnWidth = getWidth() / 3;
    const char* names[] = { "IN", "GR", "OUT" };

    for (int i = 0; i < 3; ++i)
    {
        auto column = juce::Rectangle<int> (i * columnWidth, 0, columnWidth, getHeight()).reduced (4, 0);
        g.setFont (juce::FontOptions (11.0f));
        g.setColour (dim);
        g.drawText (names[i], column.removeFromTop (16), juce::Justification::centred);

        const float value = i == 0 ? in : i == 1 ? maxReduction : out;
        g.setColour (text);
        g.drawText (value <= -99.0f ? juce::String ("-inf") : juce::String (value, 1),
                    column.removeFromBottom (16), juce::Justification::centred);

        const auto bar = column.toFloat();
        g.setColour (panel);
        g.fillRoundedRectangle (bar, 3.0f);

        if (i == 1)
        {
            g.setColour (reductionColour);
            g.fillRect (bar.withHeight (dbToY (-reduction, bar.getHeight())));
        }
        else
        {
            const float level = i == 0 ? in : out;
            g.setColour (level > 0.0f ? reductionColour : accent);
            g.fillRect (bar.withTrimmedTop (dbToY (level, bar.getHeight())));
        }
    }
}

Knob::Knob (PswnCompProcessor& p, const juce::String& id, const juce::String& title)
    : attachment (p.state, id, slider)
{
    label.setText (title, juce::dontSendNotification);
    label.setJustificationType (juce::Justification::centred);
    label.setFont (juce::FontOptions (12.0f));
    slider.setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag);
    slider.setTextBoxStyle (juce::Slider::TextBoxBelow, false, 80, 16);
    slider.setTitle (title);
    addAndMakeVisible (label);
    addAndMakeVisible (slider);
}

void Knob::resized()
{
    auto r = getLocalBounds();
    label.setBounds (r.removeFromTop (15));
    slider.setBounds (r);
}

PswnCompEditor::PswnCompEditor (PswnCompProcessor& p)
    : AudioProcessorEditor (p), processor (p), graph (p), curve (p)
{
    setLookAndFeel (&look);
    addAndMakeVisible (content);
    content.addAndMakeVisible (graph);
    content.addAndMakeVisible (curve);
    content.addAndMakeVisible (meters);

    // Left rail (two columns), then the bottom strip.
    const std::pair<const char*, const char*> knobList[] = {
        { "threshold", "Threshold" }, { "ratio", "Ratio" },   { "attack", "Attack" },       { "release", "Release" },
        { "knee", "Knee" },           { "range", "Range" },   { "lookahead", "Lookahead" }, { "hold", "Hold" },
        { "input", "Input" },         { "makeup", "Makeup" }, { "mix", "Mix" },             { "output", "Output" },
        { "schp", "SC High Pass" },   { "sclp", "SC Low Pass" }, { "link", "Stereo Link" } };

    for (const auto& k : knobList)
        content.addAndMakeVisible (knobs.add (new Knob (p, k.first, k.second)));

    for (const char* id : { "style", "mode", "oversampling" })
    {
        auto* box = combos.add (new juce::ComboBox());
        auto* param = dynamic_cast<juce::AudioParameterChoice*> (p.state.getParameter (id));
        for (int i = 0; i < param->choices.size(); ++i)
            box->addItem (juce::String (id) == "oversampling" ? "OS " + param->choices[i] : param->choices[i], i + 1);
        box->setTitle (param->getName (64));
        comboAttachments.add (new juce::AudioProcessorValueTreeState::ComboBoxAttachment (p.state, id, *box));
        content.addAndMakeVisible (box);
    }

    const std::pair<const char*, const char*> toggleList[] = {
        { "autorelease", "Auto Release" }, { "autogain", "Auto Gain" }, { "extsc", "External SC" },
        { "sclisten", "SC Listen" }, { "bypass", "Bypass" } };

    for (const auto& t : toggleList)
    {
        auto* button = toggles.add (new juce::ToggleButton (t.second));
        button->setClickingTogglesState (true);
        buttonAttachments.add (new juce::AudioProcessorValueTreeState::ButtonAttachment (p.state, t.first, *button));
        content.addAndMakeVisible (button);
    }

    setResizable (true, true);
    setResizeLimits (baseWidth * 3 / 4, baseHeight * 3 / 4, baseWidth * 2, baseHeight * 2);
    getConstrainer()->setFixedAspectRatio (double (baseWidth) / baseHeight);
    setSize (baseWidth, baseHeight);
    startTimerHz (30);
}

PswnCompEditor::~PswnCompEditor() { setLookAndFeel (nullptr); }

void PswnCompEditor::refresh()
{
    MeterPoint batch[128], peak;
    int n;
    while ((n = processor.readMeters (batch, 128)) > 0)
        for (int i = 0; i < n; ++i)
        {
            graph.push (batch[i]);
            peak.inPeak = juce::jmax (peak.inPeak, batch[i].inPeak);
            peak.outPeak = juce::jmax (peak.outPeak, batch[i].outPeak);
            peak.reductionDb = juce::jmax (peak.reductionDb, batch[i].reductionDb);
        }

    meters.update (peak);
    curve.inputDb = pswn::gainToDb (peak.inPeak) + processor.state.getRawParameterValue ("input")->load();
    graph.repaint();
    curve.repaint();
}

void PswnCompEditor::paint (juce::Graphics& g)
{
    g.fillAll (background);
    g.addTransform (content.getTransform());
    g.setColour (text);
    g.setFont (juce::FontOptions (22.0f, juce::Font::bold));
    g.drawText ("PSWN", 16, 10, 70, 30, juce::Justification::left);
    g.setColour (accent);
    g.drawText ("COMP", 86, 10, 90, 30, juce::Justification::left);
}

void PswnCompEditor::resized()
{
    content.setBounds (0, 0, baseWidth, baseHeight);
    content.setTransform (juce::AffineTransform::scale (float (getWidth()) / baseWidth));

    // Header
    combos[0]->setBounds (200, 12, 150, 28);
    combos[1]->setBounds (360, 12, 120, 28);
    combos[2]->setBounds (490, 12, 90, 28);
    toggles[4]->setBounds (baseWidth - 100, 12, 86, 28);

    // Left rail: threshold to hold
    for (int i = 0; i < 8; ++i)
        knobs[i]->setBounds (10 + (i % 2) * 100, 52 + (i / 2) * 108, 96, 104);
    toggles[0]->setBounds (14, 490, 192, 28);
    toggles[1]->setBounds (14, 524, 192, 28);

    graph.setBounds (216, 52, 620, 420);
    curve.setBounds (226, 62, 150, 150);
    meters.setBounds (844, 52, 126, 420);

    // Bottom strip: gain staging, then detector
    for (int i = 8; i < 12; ++i)
        knobs[i]->setBounds (216 + (i - 8) * 92, 484, 88, 104);
    for (int i = 12; i < 15; ++i)
        knobs[i]->setBounds (600 + (i - 12) * 92, 484, 88, 104);
    toggles[2]->setBounds (878, 500, 92, 28);
    toggles[3]->setBounds (878, 536, 92, 28);
    repaint();
}
