#include "PluginEditor.h"

namespace
{
    namespace C
    {
        const juce::Colour background { 0xff111317 };
        const juce::Colour panel      { 0xff1a1d23 };
        const juce::Colour panelEdge  { 0xff2a2f38 };
        const juce::Colour knobBody   { 0xff252a32 };
        const juce::Colour track      { 0xff323843 };
        const juce::Colour text       { 0xffd9dde4 };
        const juce::Colour dim        { 0xff7f8793 };

        const juce::Colour drive  { 0xffff9f43 };
        const juce::Colour delay  { 0xff2ed3b7 };
        const juce::Colour mod    { 0xffa78bfa };
        const juce::Colour filter { 0xff5ab0ff };
        const juce::Colour duck   { 0xffff6b6b };
        const juce::Colour master { 0xffe8e8e8 };
    }

    juce::Font font (float size, bool bold = false)
    {
        return juce::Font (juce::FontOptions (size, bold ? juce::Font::bold : juce::Font::plain));
    }
}

namespace ui
{
// =====================================================================================
LookAndFeel::LookAndFeel()
{
    setColour (juce::ResizableWindow::backgroundColourId, C::background);
    setColour (juce::Label::textColourId, C::text);
    setColour (juce::Slider::textBoxTextColourId, C::text);
    setColour (juce::Slider::textBoxOutlineColourId, juce::Colours::transparentBlack);
    setColour (juce::Slider::textBoxBackgroundColourId, juce::Colours::transparentBlack);
    setColour (juce::ComboBox::backgroundColourId, C::knobBody);
    setColour (juce::ComboBox::outlineColourId, C::panelEdge);
    setColour (juce::ComboBox::textColourId, C::text);
    setColour (juce::ComboBox::arrowColourId, C::dim);
    setColour (juce::PopupMenu::backgroundColourId, C::panel);
    setColour (juce::PopupMenu::textColourId, C::text);
    setColour (juce::PopupMenu::highlightedBackgroundColourId, C::track);
    setColour (juce::PopupMenu::highlightedTextColourId, juce::Colours::white);
    setColour (juce::ToggleButton::textColourId, C::text);
}

void LookAndFeel::drawRotarySlider (juce::Graphics& g, int x, int y, int w, int h, float pos,
                                    float startAngle, float endAngle, juce::Slider& s)
{
    const auto accent = s.findColour (juce::Slider::rotarySliderFillColourId);
    const auto bounds = juce::Rectangle<int> (x, y, w, h).toFloat().reduced (4.0f);
    const float radius = juce::jmin (bounds.getWidth(), bounds.getHeight()) * 0.5f;
    const auto centre = bounds.getCentre();
    const float thickness = juce::jmax (2.5f, radius * 0.11f);
    const float arcRadius = radius - thickness * 0.5f;
    const float angle = startAngle + pos * (endAngle - startAngle);

    juce::Path trackArc;
    trackArc.addCentredArc (centre.x, centre.y, arcRadius, arcRadius, 0.0f, startAngle, endAngle, true);
    g.setColour (C::track);
    g.strokePath (trackArc, juce::PathStrokeType (thickness, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));

    const bool bipolar = s.getProperties().getWithDefault ("bipolar", false);
    const float from = bipolar ? (startAngle + endAngle) * 0.5f : startAngle;
    if (std::abs (angle - from) > 0.001f)
    {
        juce::Path valueArc;
        valueArc.addCentredArc (centre.x, centre.y, arcRadius, arcRadius, 0.0f,
                                juce::jmin (from, angle), juce::jmax (from, angle), true);
        g.setColour (s.isEnabled() ? accent : accent.withSaturation (0.1f).withAlpha (0.5f));
        g.strokePath (valueArc, juce::PathStrokeType (thickness, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    }

    const float bodyRadius = arcRadius - thickness * 1.4f;
    g.setColour (C::knobBody);
    g.fillEllipse (juce::Rectangle<float> (bodyRadius * 2.0f, bodyRadius * 2.0f).withCentre (centre));
    g.setColour (C::panelEdge);
    g.drawEllipse (juce::Rectangle<float> (bodyRadius * 2.0f, bodyRadius * 2.0f).withCentre (centre), 1.0f);

    const auto tip = centre.getPointOnCircumference (bodyRadius * 0.82f, angle);
    const auto base = centre.getPointOnCircumference (bodyRadius * 0.25f, angle);
    g.setColour (s.isEnabled() ? C::text : C::dim);
    g.drawLine ({ base, tip }, juce::jmax (2.0f, thickness * 0.7f));
}

void LookAndFeel::drawToggleButton (juce::Graphics& g, juce::ToggleButton& b, bool highlighted, bool)
{
    const auto accent = b.findColour (juce::ToggleButton::tickColourId);
    auto r = b.getLocalBounds().toFloat().reduced (1.0f);
    const float h = juce::jmin (r.getHeight(), 20.0f);
    auto pill = r.withSizeKeepingCentre (r.getWidth(), h);

    g.setColour (b.getToggleState() ? accent.withAlpha (0.16f) : C::knobBody);
    g.fillRoundedRectangle (pill, h * 0.5f);
    g.setColour (highlighted ? C::dim : C::panelEdge);
    g.drawRoundedRectangle (pill, h * 0.5f, 1.0f);

    const float led = h * 0.42f;
    auto ledArea = juce::Rectangle<float> (led, led).withCentre ({ pill.getX() + h * 0.55f, pill.getCentreY() });
    g.setColour (b.getToggleState() ? accent : C::track);
    g.fillEllipse (ledArea);

    if (b.getButtonText().isNotEmpty())
    {
        g.setColour (b.getToggleState() ? C::text : C::dim);
        g.setFont (font (juce::jmin (10.5f, h * 0.55f), true));
        g.drawText (b.getButtonText(), pill.withTrimmedLeft (h * 0.9f).withTrimmedRight (2.0f),
                    juce::Justification::centred, false);
    }
}

void LookAndFeel::drawComboBox (juce::Graphics& g, int w, int h, bool, int, int, int, int, juce::ComboBox& box)
{
    auto r = juce::Rectangle<float> (0, 0, (float) w, (float) h).reduced (0.5f);
    g.setColour (box.findColour (juce::ComboBox::backgroundColourId));
    g.fillRoundedRectangle (r, 4.0f);
    g.setColour (box.findColour (juce::ComboBox::outlineColourId));
    g.drawRoundedRectangle (r, 4.0f, 1.0f);

    juce::Path arrow;
    const float ax = (float) w - 14.0f, ay = (float) h * 0.5f;
    arrow.startNewSubPath (ax - 4.0f, ay - 2.0f);
    arrow.lineTo (ax, ay + 2.5f);
    arrow.lineTo (ax + 4.0f, ay - 2.0f);
    g.setColour (box.findColour (juce::ComboBox::arrowColourId));
    g.strokePath (arrow, juce::PathStrokeType (1.5f));
}

juce::Font LookAndFeel::getComboBoxFont (juce::ComboBox&) { return font (12.5f); }
juce::Font LookAndFeel::getLabelFont (juce::Label& l)     { return l.getFont(); }

juce::Label* LookAndFeel::createSliderTextBox (juce::Slider& s)
{
    auto* l = LookAndFeel_V4::createSliderTextBox (s);
    l->setFont (font (11.5f));
    l->setColour (juce::Label::textColourId, C::text);
    l->setColour (juce::Label::backgroundColourId, juce::Colours::transparentBlack);
    l->setColour (juce::Label::outlineColourId, juce::Colours::transparentBlack);
    l->setColour (juce::TextEditor::backgroundColourId, C::knobBody);
    l->setColour (juce::TextEditor::outlineColourId, C::panelEdge);
    l->setColour (juce::TextEditor::focusedOutlineColourId, C::panelEdge);
    return l;
}

// =====================================================================================
Knob::Knob (APVTS& state, const juce::String& paramId, const juce::String& name, juce::Colour accent)
{
    slider.setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag);
    slider.setTextBoxStyle (juce::Slider::TextBoxBelow, false, 80, 16);
    slider.setColour (juce::Slider::rotarySliderFillColourId, accent);
    slider.setRotaryParameters (juce::MathConstants<float>::pi * 1.25f, juce::MathConstants<float>::pi * 2.75f, true);
    addAndMakeVisible (slider);

    label.setText (name.toUpperCase(), juce::dontSendNotification);
    label.setJustificationType (juce::Justification::centred);
    label.setFont (font (10.5f, true));
    label.setColour (juce::Label::textColourId, C::dim);
    label.setInterceptsMouseClicks (false, false);
    addAndMakeVisible (label);

    attachment = std::make_unique<APVTS::SliderAttachment> (state, paramId, slider);
    slider.setDoubleClickReturnValue (true, (double) state.getParameter (paramId)->convertFrom0to1 (
                                                state.getParameter (paramId)->getDefaultValue()));
}

void Knob::resized()
{
    auto r = getLocalBounds().withTrimmedBottom (4);
    label.setBounds (r.removeFromTop (14));
    slider.setTextBoxStyle (juce::Slider::TextBoxBelow, false, juce::jmin (r.getWidth(), 84), 16);
    slider.setBounds (r);
}

// =====================================================================================
Choice::Choice (APVTS& state, const juce::String& paramId, const juce::String& name)
{
    if (auto* p = dynamic_cast<juce::AudioParameterChoice*> (state.getParameter (paramId)))
        box.addItemList (p->choices, 1);
    box.setJustificationType (juce::Justification::centred);
    addAndMakeVisible (box);

    label.setText (name.toUpperCase(), juce::dontSendNotification);
    label.setJustificationType (juce::Justification::centred);
    label.setFont (font (10.5f, true));
    label.setColour (juce::Label::textColourId, C::dim);
    addAndMakeVisible (label);

    attachment = std::make_unique<APVTS::ComboBoxAttachment> (state, paramId, box);
}

void Choice::resized()
{
    auto r = getLocalBounds();
    label.setBounds (r.removeFromTop (14));
    const int h = juce::jmin (24, r.getHeight());
    box.setBounds (r.withSizeKeepingCentre (juce::jmin (r.getWidth() - 8, 110), h));
}

// =====================================================================================
Toggle::Toggle (APVTS& state, const juce::String& paramId, const juce::String& text, juce::Colour accent)
{
    button.setButtonText (text);
    button.setColour (juce::ToggleButton::tickColourId, accent);
    addAndMakeVisible (button);
    attachment = std::make_unique<APVTS::ButtonAttachment> (state, paramId, button);
}

void ToggleStack::resized()
{
    auto r = getLocalBounds().reduced (4, 0);
    const int n = (int) toggles.size();
    if (n == 0) return;
    const int h = 22, gap = 8;
    const int total = n * h + (n - 1) * gap;
    auto area = r.withSizeKeepingCentre (juce::jmin (r.getWidth(), 104), total);
    for (auto& t : toggles)
    {
        t->setBounds (area.removeFromTop (h));
        area.removeFromTop (gap);
    }
}

// =====================================================================================
void GainReductionMeter::setReduction (float db)
{
    reductionDb = juce::jlimit (0.0f, 30.0f, reductionDb + (db - reductionDb) * 0.5f);
    if (db >= peakDb) { peakDb = db; peakHold = 30; }
    else if (--peakHold < 0) peakDb = juce::jmax (0.0f, peakDb - 0.5f);
    repaint();
}

void GainReductionMeter::paint (juce::Graphics& g)
{
    auto r = getLocalBounds().toFloat();
    g.setColour (C::dim);
    g.setFont (font (10.0f, true));
    g.drawText ("GR", r.removeFromTop (14.0f), juce::Justification::centred);
    auto labelArea = r.removeFromBottom (16.0f);

    auto bar = r.withSizeKeepingCentre (juce::jmin (14.0f, r.getWidth()), r.getHeight());
    g.setColour (C::knobBody);
    g.fillRoundedRectangle (bar, 3.0f);

    constexpr float range = 24.0f;
    const float frac = juce::jlimit (0.0f, 1.0f, reductionDb / range);
    g.setColour (C::duck);
    g.fillRoundedRectangle (bar.withHeight (bar.getHeight() * frac), 3.0f);

    const float peakY = bar.getY() + bar.getHeight() * juce::jlimit (0.0f, 1.0f, peakDb / range);
    g.setColour (C::text.withAlpha (0.7f));
    g.drawHorizontalLine ((int) peakY, bar.getX(), bar.getRight());

    g.setColour (C::dim);
    g.setFont (font (9.0f));
    for (float db : { 6.0f, 12.0f, 18.0f })
    {
        const float y = bar.getY() + bar.getHeight() * db / range;
        g.drawHorizontalLine ((int) y, bar.getRight() + 1.0f, bar.getRight() + 4.0f);
    }

    g.setColour (C::text);
    g.setFont (font (10.5f));
    g.drawText (juce::String (-reductionDb, 1), labelArea, juce::Justification::centred);
}

// =====================================================================================
Section::Section (const juce::String& t, juce::Colour a, int cols)
    : accent (a), title (t), columns (juce::jmax (1, cols)) {}

void Section::setPowerToggle (APVTS& state, const juce::String& paramId)
{
    power = std::make_unique<Toggle> (state, paramId, "", accent);
    addAndMakeVisible (*power);
}

void Section::refreshActive()
{
    const bool on = power == nullptr || power->button.getToggleState();
    const float a = on ? 1.0f : 0.38f;
    for (auto* c : items) c->setAlpha (a);
    if (side != nullptr) side->setAlpha (a);
    if (headerExtra != nullptr) headerExtra->setAlpha (a);
}

void Section::paint (juce::Graphics& g)
{
    auto r = getLocalBounds().toFloat().reduced (0.5f);
    g.setColour (C::panel);
    g.fillRoundedRectangle (r, 8.0f);
    g.setColour (C::panelEdge);
    g.drawRoundedRectangle (r, 8.0f, 1.0f);

    auto header = getLocalBounds().removeFromTop (30).reduced (12, 0);
    g.setColour (accent);
    g.fillRoundedRectangle (juce::Rectangle<float> ((float) header.getX(), (float) header.getCentreY() - 6.0f, 3.0f, 12.0f), 1.5f);
    g.setColour (C::text);
    g.setFont (font (12.5f, true));
    g.drawText (title.toUpperCase(), header.withTrimmedLeft (10), juce::Justification::centredLeft);

    g.setColour (C::panelEdge);
    g.drawHorizontalLine (30, 10.0f, (float) getWidth() - 10.0f);
}

void Section::resized()
{
    auto r = getLocalBounds();
    auto header = r.removeFromTop (30).reduced (10, 5);
    if (power != nullptr)
        power->setBounds (header.removeFromRight (40));
    if (headerExtra != nullptr)
    {
        header.removeFromRight (6);
        headerExtra->setBounds (header.removeFromRight (headerExtraWidth));
    }

    r.reduce (8, 8);
    if (side != nullptr)
        side->setBounds (r.removeFromRight (sideWidth).withTrimmedLeft (6));

    if (items.empty()) return;
    const int rows = ((int) items.size() + columns - 1) / columns;
    const int cw = r.getWidth() / columns;
    const int rh = r.getHeight() / rows;
    for (size_t i = 0; i < items.size(); ++i)
    {
        const int col = (int) i % columns, row = (int) i / columns;
        items[i]->setBounds (r.getX() + col * cw, r.getY() + row * rh, cw, rh);
    }
}
}

// =====================================================================================
RepeaterAudioProcessorEditor::RepeaterAudioProcessorEditor (RepeaterAudioProcessor& p)
    : AudioProcessorEditor (&p), processor (p)
{
    setLookAndFeel (&lnf);
    auto& s = processor.apvts;

    auto knob = [&] (ui::Section& sec, const juce::String& id, const juce::String& name, bool bipolar = false) -> ui::Knob&
    {
        auto& k = make<ui::Knob> (s, id, name, sec.accent);
        if (bipolar) k.slider.getProperties().set ("bipolar", true);
        sec.addItem (k);
        return k;
    };
    auto choice = [&] (ui::Section& sec, const juce::String& id, const juce::String& name) -> ui::Choice&
    {
        auto& c = make<ui::Choice> (s, id, name);
        sec.addItem (c);
        return c;
    };

    // ---- Pre-overdrive
    driveSection = std::make_unique<ui::Section> ("Pre Drive", C::drive, 2);
    driveSection->setPowerToggle (s, Params::driveOn);
    knob (*driveSection, Params::drive, "Drive");
    knob (*driveSection, Params::driveTone, "Tone");
    knob (*driveSection, Params::driveOut, "Output");
    choice (*driveSection, Params::driveType, "Type");

    // ---- Delay taps
    for (int i = 0; i < Params::numDelays; ++i)
    {
        auto& sec = *(delaySections[i] = std::make_unique<ui::Section> ("Delay " + juce::String (i + 1), C::delay, 3));
        sec.setPowerToggle (s, Params::delay (i, "on"));
        timeKnobs[i] = &knob (sec, Params::delay (i, "time"), "Time");
        knob (sec, Params::delay (i, "feedback"), "Feedback");
        knob (sec, Params::delay (i, "level"), "Level");
        divisionChoices[i] = &choice (sec, Params::delay (i, "division"), "Division");
        knob (sec, Params::delay (i, "pan"), "Pan", true);

        auto& stack = make<ui::ToggleStack>();
        stack.add (std::make_unique<ui::Toggle> (s, Params::delay (i, "sync"), "SYNC", C::delay));
        stack.add (std::make_unique<ui::Toggle> (s, Params::delay (i, "pingpong"), "PING-PONG", C::delay));
        sec.addItem (stack);
    }

    // ---- Filters
    filterSection = std::make_unique<ui::Section> ("Filters", C::filter, 2);
    knob (*filterSection, Params::hpf, "High-Pass");
    knob (*filterSection, Params::lpf, "Low-Pass");
    knob (*filterSection, Params::filterQ, "Resonance");
    choice (*filterSection, Params::filterPos, "Position");

    // ---- Modulation
    modSection = std::make_unique<ui::Section> ("Modulation", C::mod, 2);
    modSection->setPowerToggle (s, Params::modOn);
    knob (*modSection, Params::modRate, "Rate");
    knob (*modSection, Params::modDepth, "Depth");
    knob (*modSection, Params::modSpread, "Stereo");
    choice (*modSection, Params::modShape, "Shape");

    // ---- Dynamic delay (ducker)
    duckSection = std::make_unique<ui::Section> ("Dynamic Delay", C::duck, 4);
    duckSection->setPowerToggle (s, Params::duckOn);
    knob (*duckSection, Params::duckThresh, "Threshold");
    knob (*duckSection, Params::duckRatio, "Ratio");
    knob (*duckSection, Params::duckKnee, "Knee");
    knob (*duckSection, Params::duckMakeup, "Makeup");
    knob (*duckSection, Params::duckAttack, "Attack");
    knob (*duckSection, Params::duckHold, "Hold");
    knob (*duckSection, Params::duckRelease, "Release");
    choice (*duckSection, Params::duckSource, "Detect");
    duckSection->setSideComponent (grMeter, 40);

    // ---- Master
    masterSection = std::make_unique<ui::Section> ("Master", C::master, 2);
    choice (*masterSection, Params::routing, "Routing");
    knob (*masterSection, Params::mix, "Mix");
    knob (*masterSection, Params::output, "Output");

    for (auto* sec : { driveSection.get(), filterSection.get(), modSection.get(), duckSection.get(), masterSection.get() })
        addAndMakeVisible (*sec);
    for (auto& sec : delaySections)
        addAndMakeVisible (*sec);

    setResizable (true, true);
    setResizeLimits (900, 560, 1800, 1120);
    getConstrainer()->setFixedAspectRatio (1160.0 / 720.0);
    setSize (1160, 720);

    timerCallback();
    startTimerHz (30);
}

RepeaterAudioProcessorEditor::~RepeaterAudioProcessorEditor()
{
    stopTimer();
    setLookAndFeel (nullptr);
}

void RepeaterAudioProcessorEditor::timerCallback()
{
    auto& s = processor.apvts;
    for (int i = 0; i < Params::numDelays; ++i)
    {
        const bool sync = s.getRawParameterValue (Params::delay (i, "sync"))->load() > 0.5f;
        timeKnobs[i]->slider.setEnabled (! sync);
        timeKnobs[i]->label.setText (sync ? "TIME (SYNCED)" : "TIME", juce::dontSendNotification);
        divisionChoices[i]->box.setEnabled (sync);
        divisionChoices[i]->setAlpha (sync ? 1.0f : 0.5f);
        delaySections[i]->refreshActive();
    }

    for (auto* sec : { driveSection.get(), filterSection.get(), modSection.get(), duckSection.get(), masterSection.get() })
        sec->refreshActive();

    // refreshActive() resets alphas, so re-apply the division dimming after it.
    for (int i = 0; i < Params::numDelays; ++i)
    {
        const bool on = s.getRawParameterValue (Params::delay (i, "on"))->load() > 0.5f;
        const bool sync = s.getRawParameterValue (Params::delay (i, "sync"))->load() > 0.5f;
        divisionChoices[i]->setAlpha ((on ? 1.0f : 0.38f) * (sync ? 1.0f : 0.5f));
    }

    grMeter.setReduction (processor.duckReductionDb.load());
}

void RepeaterAudioProcessorEditor::paint (juce::Graphics& g)
{
    g.fillAll (C::background);

    auto header = getLocalBounds().removeFromTop (56).reduced (18, 0);

    g.setColour (C::dim);
    g.setFont (font (11.0f, true));
    g.drawText ("S J A M   A U D I O", header.removeFromLeft (140), juce::Justification::centredLeft);

    g.setColour (C::text);
    g.setFont (font (24.0f, true));
    g.drawText ("REPEATER", header.removeFromLeft (200), juce::Justification::centredLeft);

    g.setColour (C::dim);
    g.setFont (font (11.0f));
    g.drawText (juce::String::fromUTF8 ("DRIVE \xe2\x86\x92 DELAY 1 \xc2\xb7 2 \xc2\xb7 3 \xe2\x86\x92 FILTERS \xe2\x86\x92 DUCK \xe2\x86\x92 MIX"),
                header, juce::Justification::centredRight);
}

void RepeaterAudioProcessorEditor::resized()
{
    auto r = getLocalBounds().reduced (12);
    r.removeFromTop (44);
    const int gap = 10;

    auto top = r.removeFromTop ((int) ((r.getHeight() - gap) * 0.54f));
    r.removeFromTop (gap);
    auto bottom = r;

    // Top row: drive + three delays
    {
        const int w = top.getWidth() - 3 * gap;
        driveSection->setBounds (top.removeFromLeft ((int) (w * 0.19f)));
        top.removeFromLeft (gap);
        const int dw = (top.getWidth() - 2 * gap) / 3;
        for (int i = 0; i < Params::numDelays; ++i)
        {
            delaySections[i]->setBounds (i == Params::numDelays - 1 ? top : top.removeFromLeft (dw));
            if (i < Params::numDelays - 1) top.removeFromLeft (gap);
        }
    }

    // Bottom row: filters, modulation, ducking, master
    {
        const int w = bottom.getWidth() - 3 * gap;
        filterSection->setBounds (bottom.removeFromLeft ((int) (w * 0.19f)));
        bottom.removeFromLeft (gap);
        modSection->setBounds (bottom.removeFromLeft ((int) (w * 0.19f)));
        bottom.removeFromLeft (gap);
        duckSection->setBounds (bottom.removeFromLeft ((int) (w * 0.42f)));
        bottom.removeFromLeft (gap);
        masterSection->setBounds (bottom);
    }
}
