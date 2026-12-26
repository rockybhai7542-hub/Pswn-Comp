#include "PluginEditor.h"

namespace
{
    constexpr int baseWidth = 980, baseHeight = 600;
    constexpr float floorDb = -60.0f;

    // Black and white hardware: brushed aluminium, black bakelite, smoked glass.
    const juce::Colour background (0xff070707), panel (0xff101010), outline (0xff2c2c2c),
                       text (0xffeeeeee), dim (0xff9a9a9a), accent (0xffd4d4d4), reductionColour (0xffffffff),
                       ink (0xff141414), dial (0xffefefea);

    float dbToY (float db, float height) { return juce::jlimit (0.0f, height, db / floorDb * height); }

    void glow (juce::Graphics& g, const juce::Path& p, juce::Colour c, float width)
    {
        for (auto layer : { std::pair<float, float> { 3.0f, 0.12f }, { 1.0f, 1.0f } })
        {
            g.setColour (c.withAlpha (layer.second));
            g.strokePath (p, juce::PathStrokeType (width * layer.first, juce::PathStrokeType::curved,
                                                   juce::PathStrokeType::rounded));
        }
    }

    juce::Rectangle<float> circle (juce::Point<float> c, float radius)
    {
        return juce::Rectangle<float> (radius * 2.0f, radius * 2.0f).withCentre (c);
    }

    // A window cut into the faceplate, with a metal bezel around smoked glass.
    void bezel (juce::Graphics& g, juce::Rectangle<float> r)
    {
        const auto frame = r.expanded (5.0f);
        g.setGradientFill ({ juce::Colour (0xff3a3a3a), 0, frame.getY(), juce::Colour (0xfff4f4f4), 0, frame.getBottom(), false });
        g.fillRoundedRectangle (frame, 7.0f);
        g.setColour (juce::Colour (0xff111111));
        g.fillRoundedRectangle (r.expanded (2.0f), 4.0f);
        g.setColour (panel);
        g.fillRoundedRectangle (r, 3.0f);
    }

    void screw (juce::Graphics& g, juce::Point<float> c, float slotAngle)
    {
        g.setColour (juce::Colours::black.withAlpha (0.35f));
        g.fillEllipse (circle (c.translated (0.0f, 1.5f), 8.0f));
        g.setGradientFill ({ juce::Colour (0xfff5f5f5), c.x - 5, c.y - 6, juce::Colour (0xff565656), c.x + 5, c.y + 6, false });
        g.fillEllipse (circle (c, 7.5f));
        g.setColour (ink);
        g.drawLine ({ c.getPointOnCircumference (5.0f, slotAngle),
                      c.getPointOnCircumference (5.0f, slotAngle + juce::MathConstants<float>::pi) }, 2.0f);
    }

} // namespace

PswnLookAndFeel::PswnLookAndFeel()
{
    setColour (juce::Slider::textBoxTextColourId, text);
    setColour (juce::Slider::textBoxOutlineColourId, juce::Colours::transparentBlack);
    setColour (juce::Slider::textBoxTextColourId, text);
    setColour (juce::Slider::textBoxBackgroundColourId, panel);
    setColour (juce::Label::textColourId, ink);
    setColour (juce::ComboBox::backgroundColourId, panel);
    setColour (juce::ComboBox::outlineColourId, outline);
    setColour (juce::ComboBox::textColourId, text);
    setColour (juce::ComboBox::arrowColourId, text);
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

    juce::ignoreUnused (slider);

    // Scale printed on the faceplate
    g.setColour (ink);
    for (int i = 0; i <= 10; ++i)
    {
        const float a = startAngle + (endAngle - startAngle) * float (i) / 10.0f;
        g.drawLine ({ centre.getPointOnCircumference (radius - 3.5f, a),
                      centre.getPointOnCircumference (radius + 0.5f, a) }, i % 5 == 0 ? 1.8f : 1.0f);
    }

    const float body = radius - 6.0f;
    for (int i = 3; i > 0; --i) // soft shadow cast downwards
    {
        g.setColour (juce::Colours::black.withAlpha (0.13f));
        g.fillEllipse (circle (centre.translated (0.0f, 2.0f + float (i)), body + float (i) * 0.8f));
    }

    g.setGradientFill ({ juce::Colour (0xff5a5a5a), centre.x, centre.y - body, juce::Colour (0xff050505), centre.x, centre.y + body, false });
    g.fillEllipse (circle (centre, body));

    g.setColour (juce::Colours::white.withAlpha (0.16f)); // knurled grip, turns with the knob
    for (int i = 0; i < 30; ++i)
    {
        const float a = angle + juce::MathConstants<float>::twoPi * float (i) / 30.0f;
        g.drawLine ({ centre.getPointOnCircumference (body * 0.78f, a),
                      centre.getPointOnCircumference (body * 0.97f, a) }, 1.2f);
    }

    const float cap = body * 0.68f;
    g.setGradientFill ({ juce::Colour (0xfffafafa), centre.x - cap, centre.y - cap,
                         juce::Colour (0xff767676), centre.x + cap, centre.y + cap, false });
    g.fillEllipse (circle (centre, cap));
    g.setColour (juce::Colours::white.withAlpha (0.7f));
    g.drawEllipse (circle (centre, cap - 1.0f), 0.8f);

    g.setColour (ink);
    g.drawLine ({ centre.getPointOnCircumference (cap * 0.25f, angle),
                  centre.getPointOnCircumference (cap * 0.95f, angle) }, 3.0f);
    g.setColour (juce::Colours::white);
    g.drawLine ({ centre.getPointOnCircumference (body * 0.74f, angle),
                  centre.getPointOnCircumference (body * 0.98f, angle) }, 2.6f);
}

void PswnLookAndFeel::drawToggleButton (juce::Graphics& g, juce::ToggleButton& b, bool highlighted, bool down)
{
    const bool on = b.getToggleState();
    const bool pressed = on || down;
    auto r = b.getLocalBounds().toFloat().reduced (1.5f);

    g.setColour (juce::Colour (0xff111111));
    g.fillRoundedRectangle (r, 4.0f);
    auto key = r.reduced (2.0f).translated (0.0f, pressed ? 0.8f : -0.4f);
    g.setGradientFill ({ juce::Colour (pressed ? 0xff1c1c1c : highlighted ? 0xff5c5c5c : 0xff4a4a4a), 0, key.getY(),
                         juce::Colour (pressed ? 0xff303030 : 0xff1a1a1a), 0, key.getBottom(), false });
    g.fillRoundedRectangle (key, 3.0f);

    const juce::Point<float> lamp (key.getX() + 9.0f, key.getCentreY());
    if (on)
    {
        g.setColour (juce::Colours::white.withAlpha (0.25f));
        g.fillEllipse (circle (lamp, 7.0f));
    }
    g.setColour (juce::Colour (on ? 0xffffffff : 0xff000000));
    g.fillEllipse (circle (lamp, 3.5f));

    g.setColour (text);
    g.setFont (juce::FontOptions (11.0f, juce::Font::bold));
    g.drawFittedText (b.getButtonText().toUpperCase(), key.toNearestInt().withTrimmedLeft (15).withTrimmedRight (2),
                      juce::Justification::centred, 1);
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
    g.fillAll (panel);
    g.setColour (outline.withAlpha (0.45f));
    for (float x = 40.0f; x < w; x += 40.0f) g.drawVerticalLine (int (x), 1.0f, h - 1.0f);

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

    g.setGradientFill ({ accent.withAlpha (0.4f), 0, 0, accent.withAlpha (0.05f), 0, h, false });
    g.fillPath (input);
    glow (g, output, accent, 1.4f);

    juce::Path fill (reduction);
    fill.lineTo (w, 0);
    fill.closeSubPath();
    g.setColour (reductionColour.withAlpha (0.2f));
    g.fillPath (fill);
    glow (g, reduction, reductionColour, 1.6f);

    const float db = processor.state.getRawParameterValue ("threshold")->load();
    const float ty = dbToY (db, h);
    g.setColour (dim);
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

    g.fillAll (panel);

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
    glow (g, p, accent, 1.8f);

    if (inputDb > floorDb)
    {
        g.setColour (reductionColour);
        g.fillEllipse (juce::Rectangle<float> (7, 7).withCentre (point (juce::jmin (0.0f, inputDb))));
    }
}

void Meters::update (const MeterPoint& p)
{
    in = juce::jmax (pswn::gainToDb (p.inPeak), in - 1.2f);
    out = juce::jmax (pswn::gainToDb (p.outPeak), out - 1.2f);
    reduction = juce::jmax (p.reductionDb, reduction - 0.8f);
    needle += (p.reductionDb - needle) * 0.35f; // mechanical inertia

    if (reduction >= maxReduction || --holdFrames <= 0)
    {
        maxReduction = reduction;
        holdFrames = 45;
    }
    repaint();
}

void Meters::paint (juce::Graphics& g)
{
    // Analogue gain reduction meter: rests on the right, swings left as it compresses.
    const juce::Rectangle<float> face (0.0f, 0.0f, float (getWidth()) - 148.0f, float (getHeight()));
    g.setGradientFill ({ juce::Colours::white, face.getCentreX(), face.getY(), dial.darker (0.18f),
                         face.getCentreX(), face.getBottom(), false });
    g.fillRect (face);

    const juce::Point<float> pivot (face.getCentreX(), face.getBottom() + 26.0f);
    const float radius = face.getHeight() - 8.0f;
    auto angleFor = [] (float db)
    {
        return juce::degreesToRadians (52.0f - 104.0f * std::pow (juce::jlimit (0.0f, 24.0f, db) / 24.0f, 0.75f));
    };

    juce::Path scale;
    scale.addCentredArc (pivot.x, pivot.y, radius, radius, 0.0f, angleFor (24.0f), angleFor (0.0f), true);
    g.setColour (ink);
    g.strokePath (scale, juce::PathStrokeType (1.6f));
    g.setFont (juce::FontOptions (12.0f, juce::Font::bold));
    for (int db : { 0, 2, 4, 6, 9, 12, 18, 24 })
    {
        const float a = angleFor (float (db));
        g.drawLine ({ pivot.getPointOnCircumference (radius, a), pivot.getPointOnCircumference (radius + 7.0f, a) }, 1.6f);
        const auto at = pivot.getPointOnCircumference (radius + 17.0f, a);
        g.drawText (juce::String (db), juce::Rectangle<float> (26, 14).withCentre (at), juce::Justification::centred);
    }
    g.drawText ("GAIN REDUCTION  dB", face.withTrimmedTop (face.getHeight() * 0.52f).withHeight (16.0f),
                juce::Justification::centred);
    g.setFont (juce::FontOptions (11.0f));
    g.drawText ("max " + juce::String (maxReduction, 1), face.reduced (8.0f, 5.0f), juce::Justification::bottomRight);

    {
        juce::Graphics::ScopedSaveState clip (g);
        g.reduceClipRegion (face.toNearestInt());
        const float a = angleFor (needle);
        g.setColour (juce::Colours::black.withAlpha (0.18f));
        g.drawLine ({ pivot.translated (3, 3), pivot.getPointOnCircumference (radius + 4.0f, a).translated (3, 3) }, 2.0f);
        g.setColour (ink);
        g.drawLine ({ pivot, pivot.getPointOnCircumference (radius + 4.0f, a) }, 2.0f);
        g.fillEllipse (circle (pivot, 38.0f));
    }

    const char* names[] = { "IN", "OUT" };
    for (int i = 0; i < 2; ++i)
    {
        auto column = juce::Rectangle<int> (getWidth() - 132 + i * 66, 0, 58, getHeight()).reduced (6, 5);
        g.setFont (juce::FontOptions (11.0f, juce::Font::bold));
        g.setColour (text);
        g.drawText (names[i], column.removeFromTop (14), juce::Justification::centred);
        const float level = i == 0 ? in : out;
        g.drawText (level <= -99.0f ? juce::String ("-inf") : juce::String (level, 1),
                    column.removeFromBottom (14), juce::Justification::centred);

        const auto bar = column.toFloat().reduced (8.0f, 2.0f);
        const float edge = dbToY (level, bar.getHeight());
        for (float y = 0.0f; y + 4.0f <= bar.getHeight(); y += 6.0f)
        {
            g.setColour (y >= edge ? (level > 0.0f ? juce::Colours::white : accent) : outline);
            g.fillRoundedRectangle (bar.getX(), bar.getY() + y, bar.getWidth(), 4.0f, 1.5f);
        }
    }
}

Knob::Knob (PswnCompProcessor& p, const juce::String& id, const juce::String& title)
    : attachment (p.state, id, slider)
{
    label.setText (title.toUpperCase(), juce::dontSendNotification);
    label.setJustificationType (juce::Justification::centred);
    label.setFont (juce::FontOptions (11.0f, juce::Font::bold));
    slider.setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag);
    slider.setTextBoxStyle (juce::Slider::TextBoxBelow, false, 70, 16);
    slider.setTitle (title);
    slider.setColour (juce::Slider::textBoxOutlineColourId, juce::Colours::transparentBlack);
    slider.setColour (juce::Slider::textBoxBackgroundColourId, panel);
    slider.setColour (juce::Slider::textBoxTextColourId, text);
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

    drawFaceplate();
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

// Drawn once and cached: brushed aluminium, engraved lettering, screws and window bezels.
void PswnCompEditor::drawFaceplate()
{
    faceplate = juce::Image (juce::Image::RGB, baseWidth * 2, baseHeight * 2, true);
    juce::Graphics g (faceplate);
    g.addTransform (juce::AffineTransform::scale (2.0f));

    g.setGradientFill ({ juce::Colour (0xffd9d9d9), 0, 0, juce::Colour (0xffa9a9a9), 0, float (baseHeight), false });
    g.fillAll();

    juce::Random random (7);
    for (int i = 0; i < 5000; ++i) // brush strokes
    {
        const float x = random.nextFloat() * baseWidth - 60.0f, y = random.nextFloat() * baseHeight;
        g.setColour ((random.nextBool() ? juce::Colours::white : juce::Colours::black).withAlpha (0.03f + random.nextFloat() * 0.07f));
        g.fillRect (x, y, 30.0f + random.nextFloat() * 160.0f, 0.6f);
    }

    auto groove = [&g] (float x1, float y1, float x2, float y2)
    {
        g.setColour (juce::Colours::black.withAlpha (0.4f));
        g.drawLine (x1, y1, x2, y2, 1.2f);
        g.setColour (juce::Colours::white.withAlpha (0.7f));
        g.drawLine (x1 + 1, y1 + 1, x2 + 1, y2 + 1, 1.0f);
    };
    groove (26, 46, baseWidth - 26.0f, 46);
    groove (211, 56, 211, baseHeight - 12.0f);
    groove (220, 480, baseWidth - 12.0f, 480);
    groove (589, 490, 589, baseHeight - 12.0f);

    bezel (g, { 224, 60, 170, 158 });  // transfer curve
    bezel (g, { 408, 60, 562, 158 });  // meters
    bezel (g, { 224, 234, 746, 236 }); // history

    for (auto corner : { juce::Point<float> (13, 14), { baseWidth - 13.0f, 14 },
                         { 13, baseHeight - 14.0f }, { baseWidth - 13.0f, baseHeight - 14.0f } })
        screw (g, corner, random.nextFloat() * 3.0f);

    g.setFont (juce::FontOptions (23.0f, juce::Font::bold).withKerningFactor (0.18f));
    g.setColour (juce::Colours::white.withAlpha (0.8f));
    g.drawText ("PSWN COMP", 31, 11, 175, 30, juce::Justification::left);
    g.setColour (ink);
    g.drawText ("PSWN COMP", 30, 10, 175, 30, juce::Justification::left);
    g.setFont (juce::FontOptions (10.0f, juce::Font::bold).withKerningFactor (0.3f));
    g.drawText ("STEREO DYNAMICS PROCESSOR", 600, 16, 250, 18, juce::Justification::centredRight);
}

void PswnCompEditor::paint (juce::Graphics& g)
{
    g.drawImage (faceplate, getLocalBounds().toFloat());
}

void PswnCompEditor::resized()
{
    content.setBounds (0, 0, baseWidth, baseHeight);
    content.setTransform (juce::AffineTransform::scale (float (getWidth()) / baseWidth));

    // Header
    combos[0]->setBounds (216, 11, 150, 28);
    combos[1]->setBounds (376, 11, 120, 28);
    combos[2]->setBounds (506, 11, 90, 28);
    toggles[4]->setBounds (baseWidth - 120, 11, 92, 28);

    // Left rail: threshold to hold
    for (int i = 0; i < 8; ++i)
        knobs[i]->setBounds (10 + (i % 2) * 100, 54 + (i / 2) * 108, 96, 104);
    toggles[0]->setBounds (14, 490, 192, 28);
    toggles[1]->setBounds (14, 524, 192, 28);

    graph.setBounds (224, 234, 746, 236);
    curve.setBounds (224, 60, 170, 158);
    meters.setBounds (408, 60, 562, 158);

    // Bottom strip: gain staging, then detector
    for (int i = 8; i < 12; ++i)
        knobs[i]->setBounds (216 + (i - 8) * 92, 484, 88, 104);
    for (int i = 12; i < 15; ++i)
        knobs[i]->setBounds (600 + (i - 12) * 92, 484, 88, 104);
    toggles[2]->setBounds (878, 500, 92, 28);
    toggles[3]->setBounds (878, 536, 92, 28);
    repaint();
}
