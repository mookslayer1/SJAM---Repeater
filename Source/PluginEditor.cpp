#include "PluginEditor.h"
#include "BinaryData.h"

// ---------------------------------------------------------------------------
// Version shown in the window, taken from the project VERSION in CMakeLists.txt,
// so it can never go out of date (e.g. "1.6.0" is shown as "v1.6").
#ifndef JucePlugin_VersionString
 #define JucePlugin_VersionString "0.0.0"
#endif
static juce::String sjamVersionText()
{
    auto v = juce::String (JucePlugin_VersionString);
    if (v.retainCharacters (".").length() == 2 && v.endsWith (".0"))
        v = v.dropLastCharacters (2);
    return "v" + v;
}


namespace
{
    namespace C
    {
        const juce::Colour bgTop       { 0xff1b1e23 };
        const juce::Colour bgBottom    { 0xff0e1013 };
        const juce::Colour plateTop    { 0xff2b2f37 };
        const juce::Colour plateBottom { 0xff1c1f25 };
        const juce::Colour well        { 0xff121418 };
        const juce::Colour edge        { 0xff07080a };
        const juce::Colour track       { 0xff2a2f37 };
        const juce::Colour text        { 0xffdde1e7 };
        const juce::Colour dim         { 0xff858d99 };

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

    /** Text with a dark drop below it so it reads as engraved into the metal. */
    void drawEngraved (juce::Graphics& g, const juce::String& s, juce::Rectangle<float> r,
                       juce::Justification j, juce::Colour c)
    {
        g.setColour (juce::Colours::black.withAlpha (0.65f));
        g.drawText (s, r.translated (0.0f, 1.2f), j, false);
        g.setColour (c);
        g.drawText (s, r, j, false);
    }

    void drawScrew (juce::Graphics& g, juce::Point<float> c, float r, float angle)
    {
        g.setColour (juce::Colours::black.withAlpha (0.5f));
        g.fillEllipse (juce::Rectangle<float> (r * 2.0f + 2.0f, r * 2.0f + 2.0f).withCentre (c.translated (0.0f, 1.0f)));
        juce::ColourGradient grad (juce::Colour (0xff6b717b), c.x - r, c.y - r, juce::Colour (0xff23262b), c.x + r, c.y + r, false);
        g.setGradientFill (grad);
        g.fillEllipse (juce::Rectangle<float> (r * 2.0f, r * 2.0f).withCentre (c));
        g.setColour (juce::Colour (0xff15171a));
        const auto d = juce::Point<float> (std::cos (angle), std::sin (angle)) * (r * 0.7f);
        g.drawLine ({ c - d, c + d }, 1.4f);
    }

    void drawInset (juce::Graphics& g, juce::Rectangle<float> r, float corner, juce::Colour fill)
    {
        g.setColour (fill);
        g.fillRoundedRectangle (r, corner);
        // inner shadow along the top, light catching the bottom lip
        juce::ColourGradient shade (juce::Colours::black.withAlpha (0.55f), 0.0f, r.getY(),
                                    juce::Colours::transparentBlack, 0.0f, r.getY() + juce::jmin (10.0f, r.getHeight() * 0.4f), false);
        g.setGradientFill (shade);
        g.fillRoundedRectangle (r, corner);
        g.setColour (juce::Colours::black.withAlpha (0.8f));
        g.drawRoundedRectangle (r, corner, 1.0f);
        g.setColour (juce::Colours::white.withAlpha (0.07f));
        g.drawLine (r.getX() + corner, r.getBottom() + 0.5f, r.getRight() - corner, r.getBottom() + 0.5f, 1.0f);
    }
}

namespace ui
{
juce::Font gothicFont (float height)
{
    static juce::Typeface::Ptr face = juce::Typeface::createSystemTypefaceFor (BinaryData::PirataOneRegular_ttf,
                                                                              (size_t) BinaryData::PirataOneRegular_ttfSize);
    return juce::Font (juce::FontOptions (face).withHeight (height));
}

// =====================================================================================
LookAndFeel::LookAndFeel()
{
    setColour (juce::ResizableWindow::backgroundColourId, C::bgBottom);
    setColour (juce::Label::textColourId, C::text);
    setColour (juce::Slider::textBoxTextColourId, C::text);
    setColour (juce::Slider::textBoxOutlineColourId, juce::Colours::transparentBlack);
    setColour (juce::Slider::textBoxBackgroundColourId, juce::Colours::transparentBlack);
    setColour (juce::ComboBox::backgroundColourId, juce::Colour (0xff090a0c));
    setColour (juce::ComboBox::outlineColourId, C::edge);
    setColour (juce::ComboBox::arrowColourId, C::dim);
    setColour (juce::PopupMenu::backgroundColourId, juce::Colour (0xff1d2026));
    setColour (juce::PopupMenu::textColourId, C::text);
    setColour (juce::PopupMenu::highlightedBackgroundColourId, juce::Colour (0xff33383f));
    setColour (juce::PopupMenu::highlightedTextColourId, juce::Colours::white);
}

void LookAndFeel::drawRotarySlider (juce::Graphics& g, int x, int y, int w, int h, float pos,
                                    float startAngle, float endAngle, juce::Slider& s)
{
    const bool enabled = s.isEnabled();
    const auto accent = s.findColour (juce::Slider::rotarySliderFillColourId);
    const auto bounds = juce::Rectangle<int> (x, y, w, h).toFloat().reduced (2.0f);
    const float r = juce::jmin (bounds.getWidth(), bounds.getHeight()) * 0.5f;
    const auto c = bounds.getCentre();
    const float angle = startAngle + pos * (endAngle - startAngle);

    // --- LED ring
    const float ringT = juce::jmax (2.0f, r * 0.085f);
    const float ringR = r - ringT;
    juce::Path ring;
    ring.addCentredArc (c.x, c.y, ringR, ringR, 0.0f, startAngle, endAngle, true);
    g.setColour (juce::Colours::black.withAlpha (0.6f));
    g.strokePath (ring, juce::PathStrokeType (ringT + 2.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    g.setColour (C::track);
    g.strokePath (ring, juce::PathStrokeType (ringT, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));

    const bool bipolar = s.getProperties().getWithDefault ("bipolar", false);
    const float from = bipolar ? (startAngle + endAngle) * 0.5f : startAngle;
    if (std::abs (angle - from) > 0.001f)
    {
        juce::Path arc;
        arc.addCentredArc (c.x, c.y, ringR, ringR, 0.0f, juce::jmin (from, angle), juce::jmax (from, angle), true);
        const auto lit = enabled ? accent : accent.withSaturation (0.15f).withMultipliedBrightness (0.6f);
        if (enabled)
        {
            g.setColour (lit.withAlpha (0.22f));
            g.strokePath (arc, juce::PathStrokeType (ringT * 3.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        }
        g.setColour (lit);
        g.strokePath (arc, juce::PathStrokeType (ringT, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    }

    // --- Shadow under the knob
    const float kr = r * 0.72f;
    for (int i = 6; i >= 1; --i)
    {
        g.setColour (juce::Colours::black.withAlpha (0.07f));
        g.fillEllipse (juce::Rectangle<float> ((kr + (float) i) * 2.0f, (kr + (float) i) * 2.0f).withCentre (c.translated (0.0f, 2.0f + (float) i * 0.6f)));
    }

    // --- Skirt with knurled edge
    juce::ColourGradient skirt (juce::Colour (0xff4b515b), c.x, c.y - kr, juce::Colour (0xff15171b), c.x, c.y + kr, false);
    g.setGradientFill (skirt);
    g.fillEllipse (juce::Rectangle<float> (kr * 2.0f, kr * 2.0f).withCentre (c));

    constexpr int ridges = 36;
    for (int i = 0; i < ridges; ++i)
    {
        const float a = juce::MathConstants<float>::twoPi * (float) i / (float) ridges;
        const auto p1 = c.getPointOnCircumference (kr * 0.84f, a);
        const auto p2 = c.getPointOnCircumference (kr * 0.99f, a);
        const float lightness = 0.5f + 0.5f * std::cos (a); // brighter on top (angle 0 = 12 o'clock)
        g.setColour (juce::Colours::black.withAlpha (0.45f));
        g.drawLine ({ p1, p2 }, 1.2f);
        g.setColour (juce::Colours::white.withAlpha (0.04f + 0.09f * lightness));
        g.drawLine ({ p1.translated (0.7f, 0.0f), p2.translated (0.7f, 0.0f) }, 0.6f);
    }

    // --- Cap
    const float cr = kr * 0.78f;
    g.setColour (juce::Colours::black.withAlpha (0.55f));
    g.fillEllipse (juce::Rectangle<float> (cr * 2.0f + 2.0f, cr * 2.0f + 2.0f).withCentre (c.translated (0.0f, 1.0f)));
    juce::ColourGradient cap (juce::Colour (0xff5d646f), c.x - cr * 0.5f, c.y - cr, juce::Colour (0xff23262c), c.x + cr * 0.4f, c.y + cr, false);
    g.setGradientFill (cap);
    g.fillEllipse (juce::Rectangle<float> (cr * 2.0f, cr * 2.0f).withCentre (c));
    juce::ColourGradient sheen (juce::Colours::white.withAlpha (0.16f), c.x, c.y - cr,
                                juce::Colours::transparentWhite, c.x, c.y, false);
    g.setGradientFill (sheen);
    g.fillEllipse (juce::Rectangle<float> (cr * 1.6f, cr * 1.1f).withCentre (c.translated (0.0f, -cr * 0.38f)));
    g.setColour (juce::Colours::white.withAlpha (0.12f));
    g.drawEllipse (juce::Rectangle<float> (cr * 2.0f, cr * 2.0f).withCentre (c), 0.8f);

    // --- Pointer
    const auto tip  = c.getPointOnCircumference (cr * 0.88f, angle);
    const auto base = c.getPointOnCircumference (cr * 0.30f, angle);
    g.setColour (juce::Colours::black.withAlpha (0.5f));
    g.drawLine ({ base.translated (0.0f, 1.0f), tip.translated (0.0f, 1.0f) }, juce::jmax (2.0f, r * 0.06f));
    g.setColour (enabled ? juce::Colour (0xfff2f4f7) : C::dim);
    g.drawLine ({ base, tip }, juce::jmax (2.0f, r * 0.06f));
}

void LookAndFeel::drawToggleButton (juce::Graphics& g, juce::ToggleButton& b, bool highlighted, bool down)
{
    const auto accent = b.findColour (juce::ToggleButton::tickColourId);
    const bool forced = b.getProperties().getWithDefault ("forced", false);
    const bool on = b.getToggleState() || forced;

    auto r = b.getLocalBounds().toFloat().reduced (1.0f);
    const float h = juce::jmin (r.getHeight(), 22.0f);
    r = r.withSizeKeepingCentre (r.getWidth(), h);
    const float corner = 4.0f;

    // bezel + cap
    g.setColour (juce::Colours::black.withAlpha (0.7f));
    g.fillRoundedRectangle (r.translated (0.0f, 1.0f), corner);
    g.setColour (C::edge);
    g.fillRoundedRectangle (r, corner);
    auto face = r.reduced (1.5f);
    juce::ColourGradient grad (down ? juce::Colour (0xff1f2328) : juce::Colour (0xff3c424b), 0.0f, face.getY(),
                               down ? juce::Colour (0xff2c3139) : juce::Colour (0xff22262c), 0.0f, face.getBottom(), false);
    g.setGradientFill (grad);
    g.fillRoundedRectangle (face, corner - 1.0f);
    g.setColour (juce::Colours::white.withAlpha (highlighted ? 0.18f : 0.10f));
    g.drawLine (face.getX() + 3.0f, face.getY() + 0.5f, face.getRight() - 3.0f, face.getY() + 0.5f, 1.0f);

    // LED
    const float lr = h * 0.2f;
    const juce::Point<float> lc { face.getX() + h * 0.5f, face.getCentreY() };
    if (on)
    {
        const auto led = forced && ! b.getToggleState() ? accent.withMultipliedSaturation (0.7f) : accent;
        juce::ColourGradient glow (led.withAlpha (0.55f), lc.x, lc.y, led.withAlpha (0.0f), lc.x + lr * 3.2f, lc.y, true);
        g.setGradientFill (glow);
        g.fillEllipse (juce::Rectangle<float> (lr * 6.4f, lr * 6.4f).withCentre (lc));
        g.setColour (led);
        g.fillEllipse (juce::Rectangle<float> (lr * 2.0f, lr * 2.0f).withCentre (lc));
        g.setColour (juce::Colours::white.withAlpha (0.65f));
        g.fillEllipse (juce::Rectangle<float> (lr * 0.8f, lr * 0.8f).withCentre (lc.translated (-lr * 0.25f, -lr * 0.3f)));
    }
    else
    {
        g.setColour (juce::Colour (0xff0b0c0e));
        g.fillEllipse (juce::Rectangle<float> (lr * 2.0f, lr * 2.0f).withCentre (lc));
        g.setColour (accent.withAlpha (0.18f));
        g.drawEllipse (juce::Rectangle<float> (lr * 2.0f, lr * 2.0f).withCentre (lc), 0.8f);
    }

    if (b.getButtonText().isNotEmpty())
    {
        g.setFont (font (juce::jmin (10.5f, h * 0.52f), true));
        drawEngraved (g, b.getButtonText(), face.withTrimmedLeft (h * 0.95f).withTrimmedRight (3.0f),
                      juce::Justification::centred, on ? C::text : C::dim);
    }
}

void LookAndFeel::drawComboBox (juce::Graphics& g, int w, int h, bool, int, int, int, int, juce::ComboBox& box)
{
    auto r = juce::Rectangle<float> (0, 0, (float) w, (float) h).reduced (0.5f);
    drawInset (g, r, 3.0f, box.findColour (juce::ComboBox::backgroundColourId));

    // faint LCD scanlines
    g.setColour (juce::Colours::white.withAlpha (0.025f));
    for (float yy = r.getY() + 2.0f; yy < r.getBottom() - 1.0f; yy += 2.0f)
        g.drawHorizontalLine ((int) yy, r.getX() + 2.0f, r.getRight() - 2.0f);

    juce::Path arrow;
    const float ax = (float) w - 10.0f, ay = (float) h * 0.5f;
    arrow.addTriangle (ax - 3.5f, ay - 2.0f, ax + 3.5f, ay - 2.0f, ax, ay + 2.5f);
    g.setColour (box.findColour (juce::ComboBox::textColourId).withAlpha (box.isEnabled() ? 0.7f : 0.3f));
    g.fillPath (arrow);
}

void LookAndFeel::positionComboBoxText (juce::ComboBox& box, juce::Label& label)
{
    label.setBounds (2, 1, box.getWidth() - 16, box.getHeight() - 2);
    label.setFont (getComboBoxFont (box));
    label.setJustificationType (juce::Justification::centred);
}

juce::Font LookAndFeel::getComboBoxFont (juce::ComboBox&) { return font (12.0f, true); }
juce::Font LookAndFeel::getPopupMenuFont()                 { return font (13.0f); }

juce::Label* LookAndFeel::createSliderTextBox (juce::Slider& s)
{
    auto* l = LookAndFeel_V4::createSliderTextBox (s);
    l->setFont (font (11.0f));
    l->setColour (juce::Label::textColourId, C::text.withAlpha (0.9f));
    l->setColour (juce::Label::backgroundColourId, juce::Colours::transparentBlack);
    l->setColour (juce::Label::outlineColourId, juce::Colours::transparentBlack);
    l->setColour (juce::TextEditor::backgroundColourId, C::well);
    l->setColour (juce::TextEditor::outlineColourId, C::edge);
    l->setColour (juce::TextEditor::focusedOutlineColourId, C::edge);
    return l;
}

// =====================================================================================
Knob::Knob (APVTS& state, const juce::String& paramId, const juce::String& name, juce::Colour accent, bool bipolar)
{
    slider.setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag);
    slider.setTextBoxStyle (juce::Slider::TextBoxBelow, false, 80, 15);
    slider.setColour (juce::Slider::rotarySliderFillColourId, accent);
    slider.setRotaryParameters (juce::MathConstants<float>::pi * 1.25f, juce::MathConstants<float>::pi * 2.75f, true);
    if (bipolar) slider.getProperties().set ("bipolar", true);
    addAndMakeVisible (slider);

    label.setText (name.toUpperCase(), juce::dontSendNotification);
    label.setJustificationType (juce::Justification::centred);
    label.setFont (font (10.0f, true));
    label.setColour (juce::Label::textColourId, C::dim);
    label.setInterceptsMouseClicks (false, false);
    addAndMakeVisible (label);

    attachment = std::make_unique<APVTS::SliderAttachment> (state, paramId, slider);
    auto* p = state.getParameter (paramId);
    slider.setDoubleClickReturnValue (true, (double) p->convertFrom0to1 (p->getDefaultValue()));
}

void Knob::resized()
{
    auto r = getLocalBounds();
    label.setBounds (r.removeFromTop (13));
    slider.setTextBoxStyle (juce::Slider::TextBoxBelow, false, juce::jmin (r.getWidth(), 84), 15);
    slider.setBounds (r);
}

// =====================================================================================
Toggle::Toggle (APVTS& state, const juce::String& paramId, const juce::String& text, juce::Colour accent)
{
    button.setButtonText (text);
    button.setColour (juce::ToggleButton::tickColourId, accent);
    addAndMakeVisible (button);
    attachment = std::make_unique<APVTS::ButtonAttachment> (state, paramId, button);
}

void Toggle::setForcedOn (bool forced)
{
    if ((bool) button.getProperties().getWithDefault ("forced", false) != forced)
    {
        button.getProperties().set ("forced", forced);
        button.setEnabled (! forced);
        button.setTooltip (forced ? "Linked: follows the delay's on/off" : juce::String());
        button.repaint();
    }
}

// =====================================================================================
SlideSwitch::SlideSwitch (APVTS& state, const juce::String& paramId, juce::StringArray l, juce::Colour a)
    : labels (std::move (l)), accent (a)
{
    auto* param = state.getParameter (paramId);
    attachment = std::make_unique<juce::ParameterAttachment> (*param, [this] (float v)
    {
        index = juce::jlimit (0, labels.size() - 1, juce::roundToInt (v));
        repaint();
    });
    attachment->sendInitialUpdate();
    setMouseCursor (juce::MouseCursor::PointingHandCursor);
}

void SlideSwitch::select (int newIndex)
{
    newIndex = juce::jlimit (0, labels.size() - 1, newIndex);
    if (newIndex != index)
        attachment->setValueAsCompleteGesture ((float) newIndex);
}

void SlideSwitch::mouseDown (const juce::MouseEvent& e)
{
    select (e.x * labels.size() / juce::jmax (1, getWidth()));
}

void SlideSwitch::mouseDrag (const juce::MouseEvent& e)
{
    select (e.x * labels.size() / juce::jmax (1, getWidth()));
}

void SlideSwitch::paint (juce::Graphics& g)
{
    auto r = getLocalBounds().toFloat().reduced (1.0f);
    drawInset (g, r, 4.0f, juce::Colour (0xff0a0b0d));

    const int n = labels.size();
    const float seg = r.getWidth() / (float) n;

    // Largest font (up to 10 pt) at which every label fits its segment
    float fs = juce::jmin (10.0f, r.getHeight() * 0.48f);
    for (; fs > 7.0f; fs -= 0.5f)
    {
        bool fits = true;
        for (auto& l : labels)
            fits = fits && juce::GlyphArrangement::getStringWidth (font (fs, true), l) <= seg - 8.0f;
        if (fits) break;
    }
    g.setFont (font (fs, true));

    for (int i = 0; i < n; ++i)
        if (i != index)
        {
            g.setColour (C::dim.withAlpha (0.75f));
            g.drawText (labels[i], juce::Rectangle<float> (r.getX() + seg * (float) i, r.getY(), seg, r.getHeight()),
                        juce::Justification::centred, false);
        }

    // lever
    auto lever = juce::Rectangle<float> (r.getX() + seg * (float) index, r.getY(), seg, r.getHeight()).reduced (2.0f);
    g.setColour (juce::Colours::black.withAlpha (0.6f));
    g.fillRoundedRectangle (lever.translated (0.0f, 1.5f), 3.0f);
    juce::ColourGradient metal (juce::Colour (0xff666d78), 0.0f, lever.getY(), juce::Colour (0xff2b2f36), 0.0f, lever.getBottom(), false);
    g.setGradientFill (metal);
    g.fillRoundedRectangle (lever, 3.0f);
    g.setColour (juce::Colours::white.withAlpha (0.28f));
    g.drawLine (lever.getX() + 3.0f, lever.getY() + 0.6f, lever.getRight() - 3.0f, lever.getY() + 0.6f, 1.0f);
    g.setColour (juce::Colours::black.withAlpha (0.7f));
    g.drawRoundedRectangle (lever, 3.0f, 0.8f);

    const bool isOff = labels[index].equalsIgnoreCase ("off");
    const auto textColour = ! isEnabled() ? C::dim : (isOff ? C::text.withAlpha (0.75f) : accent.brighter (0.25f));
    g.setColour (juce::Colours::black.withAlpha (0.6f));
    g.drawText (labels[index], lever.translated (0.0f, 1.0f), juce::Justification::centred, false);
    g.setColour (textColour);
    g.drawText (labels[index], lever, juce::Justification::centred, false);
}

// =====================================================================================
Choice::Choice (APVTS& state, const juce::String& paramId, const juce::String& name, juce::Colour accent)
{
    if (auto* p = dynamic_cast<juce::AudioParameterChoice*> (state.getParameter (paramId)))
        box.addItemList (p->choices, 1);
    box.setColour (juce::ComboBox::textColourId, accent.brighter (0.2f));
    addAndMakeVisible (box);

    label.setText (name.toUpperCase(), juce::dontSendNotification);
    label.setJustificationType (juce::Justification::centred);
    label.setFont (font (10.0f, true));
    label.setColour (juce::Label::textColourId, C::dim);
    addAndMakeVisible (label);

    attachment = std::make_unique<APVTS::ComboBoxAttachment> (state, paramId, box);
}

void Choice::resized()
{
    auto r = getLocalBounds();
    if (label.getText().isNotEmpty())
        label.setBounds (r.removeFromTop (13));
    const int h = juce::jmin (24, r.getHeight());
    box.setBounds (r.withSizeKeepingCentre (juce::jmin (r.getWidth() - 6, 96), h));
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
    g.setFont (font (9.5f, true));
    drawEngraved (g, "GR", r.removeFromTop (13.0f), juce::Justification::centred, C::dim);
    auto valueArea = r.removeFromBottom (15.0f);

    auto bar = r.withSizeKeepingCentre (juce::jmin (16.0f, r.getWidth()), r.getHeight());
    drawInset (g, bar, 3.0f, juce::Colour (0xff08090b));

    constexpr int segments = 12;
    constexpr float range = 24.0f;
    auto inner = bar.reduced (3.0f);
    const float segH = inner.getHeight() / (float) segments;
    for (int i = 0; i < segments; ++i)
    {
        const float segDb = range * (float) (i + 1) / (float) segments;
        auto s = juce::Rectangle<float> (inner.getX(), inner.getY() + segH * (float) i, inner.getWidth(), segH).reduced (0.0f, 1.0f);
        const bool lit = reductionDb >= segDb - range / (float) segments * 0.5f;
        const bool peak = std::abs (peakDb - segDb) < range / (float) segments * 0.5f;
        g.setColour (lit ? C::duck : (peak ? C::duck.withAlpha (0.6f) : C::duck.withAlpha (0.08f)));
        g.fillRoundedRectangle (s, 1.0f);
    }

    g.setFont (font (10.0f));
    drawEngraved (g, juce::String (-reductionDb, 1), valueArea, juce::Justification::centred, C::text);
}

// =====================================================================================
Well::Well (const juce::String& t, juce::Colour a) : accent (a), title (t) {}

void Well::enableMoveButtons (std::function<void (int)> onMove)
{
    upButton   = std::make_unique<MoveButton> (true, accent);
    downButton = std::make_unique<MoveButton> (false, accent);
    upButton->setTooltip ("Move earlier in this delay's chain");
    downButton->setTooltip ("Move later in this delay's chain");
    upButton->onClick   = [onMove] { onMove (-1); };
    downButton->onClick = [onMove] { onMove (+1); };
    addAndMakeVisible (*upButton);
    addAndMakeVisible (*downButton);
}

void Well::setMovable (bool canMoveUp, bool canMoveDown)
{
    if (upButton != nullptr)   upButton->setEnabled (canMoveUp);
    if (downButton != nullptr) downButton->setEnabled (canMoveDown);
}

void Well::setSubtitle (const juce::String& text)
{
    if (subtitle != text)
    {
        subtitle = text;
        repaint (subtitleArea);
    }
}

void Well::setContentAlpha (float a)
{
    for (auto* c : items) c->setAlpha (a);
    if (right != nullptr) right->setAlpha (a);
    if (footer != nullptr) footer->setAlpha (a);
}

void Well::paint (juce::Graphics& g)
{
    auto r = getLocalBounds().toFloat().reduced (0.5f);
    drawInset (g, r, 6.0f, C::well);

    if (left == nullptr && title.isNotEmpty())
    {
        g.setColour (accent);
        g.fillEllipse (juce::Rectangle<float> (6.0f, 6.0f).withCentre ({ r.getX() + 14.0f, r.getY() + 15.0f }));
        g.setFont (font (10.5f, true));
        drawEngraved (g, title.toUpperCase(), juce::Rectangle<float> (r.getX() + 24.0f, r.getY() + 5.0f, 120.0f, 20.0f),
                      juce::Justification::centredLeft, C::text);
    }

    if (subtitle.isNotEmpty() && ! subtitleArea.isEmpty())
    {
        g.setFont (font (9.0f, true));
        drawEngraved (g, subtitle, subtitleArea.toFloat(), juce::Justification::centredLeft, accent.withAlpha (0.75f));
    }
}

void Well::resized()
{
    auto r = getLocalBounds().reduced (6, 5);
    auto header = r.removeFromTop (22);

    if (downButton != nullptr)
    {
        downButton->setBounds (header.removeFromRight (20).reduced (0, 1));
        header.removeFromRight (3);
        upButton->setBounds (header.removeFromRight (20).reduced (0, 1));
        header.removeFromRight (6);
    }
    if (loopToggle != nullptr)
    {
        loopToggle->setBounds (header.removeFromRight (loopWidth));
        header.removeFromRight (4);
    }
    if (right != nullptr)
    {
        right->setBounds (header.removeFromRight (rightWidth));
        header.removeFromRight (4);
    }
    if (left != nullptr)
        left->setBounds (header.removeFromLeft (leftWidth));
    else
        header.removeFromLeft (80); // painted title
    subtitleArea = header.withTrimmedLeft (8);

    if (footer != nullptr)
    {
        footer->setBounds (r.removeFromBottom (footerHeight));
        r.removeFromBottom (4);
    }
    r.removeFromTop (2);

    if (items.empty()) return;
    const int n = (int) items.size();
    const int w = r.getWidth() / n;
    for (int i = 0; i < n; ++i)
        items[(size_t) i]->setBounds (i == n - 1 ? r : r.removeFromLeft (w));
}

// =====================================================================================
MoveButton::MoveButton (bool pointsUp, juce::Colour a) : juce::Button (pointsUp ? "up" : "down"), up (pointsUp), accent (a) {}

void MoveButton::paintButton (juce::Graphics& g, bool highlighted, bool down)
{
    auto r = getLocalBounds().toFloat().reduced (1.0f);
    g.setColour (juce::Colours::black.withAlpha (0.7f));
    g.fillRoundedRectangle (r.translated (0.0f, 1.0f), 3.0f);
    g.setColour (C::edge);
    g.fillRoundedRectangle (r, 3.0f);
    auto face = r.reduced (1.2f);
    juce::ColourGradient grad (down ? juce::Colour (0xff1f2328) : juce::Colour (0xff3c424b), 0.0f, face.getY(),
                               down ? juce::Colour (0xff2c3139) : juce::Colour (0xff22262c), 0.0f, face.getBottom(), false);
    g.setGradientFill (grad);
    g.fillRoundedRectangle (face, 2.5f);
    g.setColour (juce::Colours::white.withAlpha (highlighted && isEnabled() ? 0.18f : 0.09f));
    g.drawLine (face.getX() + 2.0f, face.getY() + 0.5f, face.getRight() - 2.0f, face.getY() + 0.5f, 1.0f);

    const auto c = face.getCentre();
    const float w = juce::jmin (face.getWidth(), face.getHeight()) * 0.26f;
    juce::Path tri;
    if (up) tri.addTriangle (c.x - w, c.y + w * 0.6f, c.x + w, c.y + w * 0.6f, c.x, c.y - w * 0.8f);
    else    tri.addTriangle (c.x - w, c.y - w * 0.6f, c.x + w, c.y - w * 0.6f, c.x, c.y + w * 0.8f);
    g.setColour (isEnabled() ? (highlighted ? accent.brighter (0.3f) : C::text) : C::dim.withAlpha (0.35f));
    g.fillPath (tri);
}

// =====================================================================================
void Row::resized()
{
    auto r = getLocalBounds();
    const int n = (int) children.size();
    if (n == 0) return;
    const int w = r.getWidth() / n;
    for (int i = 0; i < n; ++i)
        children[(size_t) i]->setBounds ((i == n - 1 ? r : r.removeFromLeft (w)).reduced (5, 0));
}

// =====================================================================================
Plate::Plate (const juce::String& t, juce::Colour a) : accent (a), title (t) {}

juce::Rectangle<int> Plate::getContentArea() const
{
    return getLocalBounds().reduced (12, 0).withTrimmedTop (44).withTrimmedBottom (12);
}

void Plate::paint (juce::Graphics& g)
{
    auto r = getLocalBounds().toFloat();
    const float corner = 9.0f;

    juce::ColourGradient face (C::plateTop, 0.0f, r.getY(), C::plateBottom, 0.0f, r.getBottom(), false);
    g.setGradientFill (face);
    g.fillRoundedRectangle (r, corner);

    // bevel
    g.setColour (juce::Colours::white.withAlpha (0.10f));
    g.drawLine (r.getX() + corner, r.getY() + 0.8f, r.getRight() - corner, r.getY() + 0.8f, 1.2f);
    g.setColour (juce::Colours::black.withAlpha (0.85f));
    g.drawRoundedRectangle (r.reduced (0.5f), corner, 1.0f);

    // screws
    const float s = 4.2f, inset = 11.0f;
    drawScrew (g, { r.getX() + inset, r.getY() + inset }, s, 0.6f);
    drawScrew (g, { r.getRight() - inset, r.getY() + inset }, s, 2.1f);
    drawScrew (g, { r.getX() + inset, r.getBottom() - inset }, s, 1.3f);
    drawScrew (g, { r.getRight() - inset, r.getBottom() - inset }, s, 0.2f);

    // gothic title + accent jewel
    const auto jewel = juce::Point<float> (r.getX() + 30.0f, r.getY() + 22.0f);
    juce::ColourGradient jg (accent.brighter (0.4f), jewel.x - 2.0f, jewel.y - 2.0f, accent.darker (0.6f), jewel.x + 3.0f, jewel.y + 3.0f, true);
    g.setGradientFill (jg);
    g.fillEllipse (juce::Rectangle<float> (7.0f, 7.0f).withCentre (jewel));
    g.setColour (juce::Colours::black.withAlpha (0.8f));
    g.drawEllipse (juce::Rectangle<float> (7.0f, 7.0f).withCentre (jewel), 0.8f);

    g.setFont (gothicFont (27.0f));
    drawEngraved (g, title, juce::Rectangle<float> (r.getX() + 40.0f, r.getY() + 6.0f, r.getWidth() * 0.6f, 32.0f),
                  juce::Justification::centredLeft, C::text);
}

void Plate::resized()
{
    if (headerRight != nullptr)
        headerRight->setBounds (getLocalBounds().removeFromTop (44).reduced (26, 10).removeFromRight (headerRightWidth));
    layoutContent (getContentArea());
}

// =====================================================================================
void RowPlate::setContentAlpha (float a)
{
    for (auto* c : items) c->setAlpha (a);
    if (side != nullptr) side->setAlpha (a);
}

void RowPlate::layoutContent (juce::Rectangle<int> r)
{
    if (side != nullptr)
        side->setBounds (r.removeFromRight (sideWidth).withTrimmedLeft (6));
    if (items.empty()) return;
    const int n = (int) items.size();
    const int w = r.getWidth() / n;
    for (int i = 0; i < n; ++i)
        items[(size_t) i]->setBounds (i == n - 1 ? r : r.removeFromLeft (w));
}

// =====================================================================================
DelayModule::DelayModule (APVTS& s, int i)
    : Plate ("Delay " + juce::String (i + 1), C::delay), state (s), index (i),
      order (Params::orderFromIndex (Params::defaultOrderIndex())),
      delayWell ("Delay", C::delay), driveWell ("Drive", C::drive), modWell ("Mod", C::mod), filterWell ("Filter", C::filter)
{
    auto id = [i] (const char* name) { return Params::delay (i, name); };

    modeSwitch = &make<SlideSwitch> (s, id ("mode"), juce::StringArray { "OFF", "ON", "LINK" }, C::delay);
    setHeaderRight (*modeSwitch, 150);

    // Delay
    time     = &make<Knob> (s, id ("time"), "Time", C::delay);
    feedback = &make<Knob> (s, id ("feedback"), "Feedback", C::delay);
    level    = &make<Knob> (s, id ("level"), "Level", C::delay);
    pan      = &make<Knob> (s, id ("pan"), "Pan", C::delay, true);
    division = &make<Choice> (s, id ("division"), "", C::delay);
    sync     = &make<Toggle> (s, id ("sync"), "SYNC", C::delay);
    pingPong = &make<Toggle> (s, id ("pingpong"), "PING-PONG", C::delay);
    for (auto* k : { time, feedback, level, pan })
        delayWell.addItem (*k);
    auto& footer = make<Row>();
    footer.add (*division);
    footer.add (*sync);
    footer.add (*pingPong);
    delayWell.setFooter (footer, 24);

    // Drive
    driveOn = &make<Toggle> (s, id ("drive_on"), "DRIVE", C::drive);
    driveWell.setHeaderLeft (*driveOn, 84);
    driveWell.addItem (make<Knob> (s, id ("drive"), "Drive", C::drive));
    driveWell.addItem (make<Knob> (s, id ("drive_tone"), "Tone", C::drive));
    driveWell.addItem (make<Knob> (s, id ("drive_out"), "Output", C::drive));

    // Modulation
    modOn = &make<Toggle> (s, id ("mod_on"), "MOD", C::mod);
    modWell.setHeaderLeft (*modOn, 64);
    modWell.setHeaderRight (make<Choice> (s, id ("mod_shape"), "", C::mod), 76);
    modWell.addItem (make<Knob> (s, id ("mod_rate"), "Rate", C::mod));
    modWell.addItem (make<Knob> (s, id ("mod_depth"), "Depth", C::mod));
    modWell.addItem (make<Knob> (s, id ("mod_spread"), "Stereo", C::mod));

    // Filter (fixed Butterworth slopes, no resonance)
    filterWell.addItem (make<Knob> (s, id ("hpf"), "High-Pass", C::filter));
    filterWell.addItem (make<Knob> (s, id ("lpf"), "Low-Pass", C::filter));

    driveWell.setLoopToggle (make<Toggle> (s, id ("drive_loop"), "LOOP", C::delay), 58);
    modWell.setLoopToggle (make<Toggle> (s, id ("mod_loop"), "LOOP", C::delay), 58);
    filterWell.setLoopToggle (make<Toggle> (s, id ("filter_loop"), "LOOP", C::delay), 58);

    for (int m = 0; m < Params::numModules; ++m)
    {
        wellFor (m).enableMoveButtons ([this, m] (int dir) { moveModule (m, dir); });
        addAndMakeVisible (wellFor (m));
    }
}

Well& DelayModule::wellFor (int module)
{
    switch (module)
    {
        case Params::moduleDrive:  return driveWell;
        case Params::moduleMod:    return modWell;
        case Params::moduleFilter: return filterWell;
        default:                   return delayWell;
    }
}

bool DelayModule::isLooped (int module) const
{
    return module != Params::moduleDelay && loopFlags[module];
}

std::vector<int> DelayModule::chainModules() const
{
    std::vector<int> c;
    for (const int m : order)
        if (! isLooped (m)) c.push_back (m);
    return c;
}

void DelayModule::moveModule (int module, int direction)
{
    // Swap with the neighbouring main-chain module (looped modules aren't in the chain).
    const auto chain = chainModules();
    const auto it = std::find (chain.begin(), chain.end(), module);
    if (it == chain.end()) return;
    const int pos = (int) std::distance (chain.begin(), it);
    const int target = pos + direction;
    if (target < 0 || target >= (int) chain.size()) return;

    auto o = order;
    auto a = std::find (o.begin(), o.end(), module);
    auto b = std::find (o.begin(), o.end(), chain[(size_t) target]);
    std::iter_swap (a, b);

    if (auto* p = state.getParameter (Params::delay (index, "order")))
    {
        p->beginChangeGesture();
        p->setValueNotifyingHost (p->convertTo0to1 ((float) Params::indexFromOrder (o)));
        p->endChangeGesture();
    }
    refresh (state);
}

void DelayModule::layoutContent (juce::Rectangle<int> r)
{
    // Main chain top to bottom in signal order. Looped modules sit right under the Delay,
    // indented, with a feedback bracket drawn alongside (fixed loop order: Drive, Filter, Mod).
    std::vector<std::pair<int, bool>> stack; // module, looped
    for (const int m : chainModules())
    {
        stack.push_back ({ m, false });
        if (m == Params::moduleDelay)
            for (const int lm : { Params::moduleDrive, Params::moduleFilter, Params::moduleMod })
                if (isLooped (lm)) stack.push_back ({ lm, true });
    }

    const int gap = 7, indent = 16;
    const float delayShare = 1.45f;
    const float unit = (float) (r.getHeight() - gap * (Params::numModules - 1)) / (3.0f + delayShare);

    loopFrom = loopTo = {};
    for (size_t k = 0; k < stack.size(); ++k)
    {
        const auto [m, looped] = stack[k];
        const int h = (k == stack.size() - 1) ? r.getHeight()
                                              : juce::roundToInt (unit * (m == Params::moduleDelay ? delayShare : 1.0f));
        auto area = r.removeFromTop (h);
        r.removeFromTop (gap);
        if (looped)
        {
            area.removeFromLeft (indent);
            loopTo = area;
        }
        if (m == Params::moduleDelay) loopFrom = area;
        wellFor (m).setBounds (area);
    }
    repaint();
}

void DelayModule::paintOverChildren (juce::Graphics& g)
{
    if (loopTo.isEmpty() || loopFrom.isEmpty()) return;

    // Feedback bracket: from the looped modules back up into the bottom of the Delay.
    const float x = (float) loopTo.getX() - 8.0f;
    const float top = (float) loopFrom.getBottom() + 1.0f;
    const float bottom = (float) loopTo.getCentreY();
    const auto colour = C::delay.withAlpha (0.85f);

    juce::Path p;
    p.startNewSubPath ((float) loopTo.getX(), bottom);
    p.lineTo (x, bottom);
    p.lineTo (x, top + 6.0f);
    g.setColour (juce::Colours::black.withAlpha (0.6f));
    g.strokePath (p, juce::PathStrokeType (3.0f), juce::AffineTransform::translation (0.0f, 1.0f));
    g.setColour (colour);
    g.strokePath (p, juce::PathStrokeType (1.6f));

    juce::Path arrow; // pointing up, into the Delay
    arrow.addTriangle (x - 4.0f, top + 7.0f, x + 4.0f, top + 7.0f, x, top);
    g.fillPath (arrow);

    // ticks into each looped module
    for (auto* w : { &driveWell, &filterWell, &modWell })
        if (w->isVisible() && w->getX() == loopTo.getX())
            g.drawLine (x, (float) w->getBounds().getCentreY(), (float) w->getX(), (float) w->getBounds().getCentreY(), 1.6f);
}

void DelayModule::refresh (APVTS& s)
{
    auto value = [&] (const char* name) { return s.getRawParameterValue (Params::delay (index, name))->load(); };

    bool changed = false;
    const auto newOrder = Params::orderFromIndex (juce::roundToInt (value ("order")));
    if (newOrder != order) { order = newOrder; changed = true; }

    const bool newLoops[Params::numModules] = { value ("drive_loop") > 0.5f, value ("mod_loop") > 0.5f,
                                                value ("filter_loop") > 0.5f, false };
    for (int m = 0; m < Params::numModules; ++m)
        if (newLoops[m] != loopFlags[m]) { loopFlags[m] = newLoops[m]; changed = true; }

    if (changed) resized();

    const auto chain = chainModules();
    int modPos = -10, delayPos = -10;
    for (int k = 0; k < (int) chain.size(); ++k)
    {
        wellFor (chain[(size_t) k]).setMovable (k > 0, k < (int) chain.size() - 1);
        if (chain[(size_t) k] == Params::moduleMod)   modPos = k;
        if (chain[(size_t) k] == Params::moduleDelay) delayPos = k;
    }
    for (int m = 0; m < Params::numModules; ++m)
        if (isLooped (m)) wellFor (m).setMovable (false, false);

    modWell.setSubtitle (isLooped (Params::moduleMod) ? "LOOP VIBRATO"
                         : (std::abs (modPos - delayPos) == 1 ? "DELAY TIME" : "VIBRATO"));

    const int mode = juce::roundToInt (value ("mode"));
    const bool on = mode != Params::modeOff;
    const bool link = mode == Params::modeLink;
    const bool synced = value ("sync") > 0.5f;
    const bool driveActive = on && (link || value ("drive_on") > 0.5f);
    const bool modActive = on && (link || value ("mod_on") > 0.5f);

    const float a = on ? 1.0f : 0.42f;
    for (auto* w : { &delayWell, &driveWell, &modWell, &filterWell })
        w->setAlpha (a);

    time->slider.setEnabled (! synced);
    time->label.setText (synced ? "TIME (SYNC)" : "TIME", juce::dontSendNotification);
    division->box.setEnabled (synced);
    division->setAlpha (synced ? 1.0f : 0.45f);

    driveOn->setForcedOn (link);
    modOn->setForcedOn (link);
    driveWell.setContentAlpha (driveActive || ! on ? 1.0f : 0.55f);
    modWell.setContentAlpha (modActive || ! on ? 1.0f : 0.55f);
}

// ------------------------------------------------------------------ small wrapper
/** A control with a caption above it (for switches in the bottom row). */
class Captioned : public juce::Component
{
public:
    Captioned (const juce::String& caption, juce::Component& c, int maxWidth) : child (c), maxW (maxWidth)
    {
        label.setText (caption.toUpperCase(), juce::dontSendNotification);
        label.setJustificationType (juce::Justification::centred);
        label.setFont (font (10.0f, true));
        label.setColour (juce::Label::textColourId, C::dim);
        addAndMakeVisible (label);
        addAndMakeVisible (child);
    }
    void resized() override
    {
        auto r = getLocalBounds();
        label.setBounds (r.removeFromTop (13));
        child.setBounds (r.withSizeKeepingCentre (juce::jmin (maxW, r.getWidth() - 8), 24));
    }
private:
    juce::Label label;
    juce::Component& child;
    int maxW;
};
}

// =====================================================================================
RepeaterAudioProcessorEditor::RepeaterAudioProcessorEditor (RepeaterAudioProcessor& p)
    : AudioProcessorEditor (&p), repeater (p), presets (p, "Grim Repeater")
{
    addAndMakeVisible (presets);
    setLookAndFeel (&lnf);
    auto& s = repeater.apvts;

    // Brushed-metal texture, generated once.
    {
        brushed = juce::Image (juce::Image::ARGB, 256, 256, true);
        juce::Random rng (7);
        juce::Image::BitmapData bd (brushed, juce::Image::BitmapData::writeOnly);
        for (int y = 0; y < 256; ++y)
        {
            const float row = rng.nextFloat();
            for (int x = 0; x < 256; ++x)
            {
                const float v = 0.6f * row + 0.4f * rng.nextFloat();
                bd.setPixelColour (x, y, juce::Colours::white.withAlpha (v * 0.05f));
            }
        }
    }

    for (int i = 0; i < Params::numDelays; ++i)
    {
        delays[i] = std::make_unique<ui::DelayModule> (s, i);
        addAndMakeVisible (*delays[i]);
    }

    // Dynamic delay
    duckPlate = std::make_unique<ui::RowPlate> ("Dynamic Delay", C::duck);
    duckOn = &make<ui::Toggle> (s, Params::duckOn, "DUCK", C::duck);
    duckPlate->setHeaderRight (*duckOn, 84);
    duckPlate->addItem (make<ui::Knob> (s, Params::duckThresh, "Threshold", C::duck));
    duckPlate->addItem (make<ui::Knob> (s, Params::duckRatio, "Ratio", C::duck));
    duckPlate->addItem (make<ui::Knob> (s, Params::duckKnee, "Knee", C::duck));
    duckPlate->addItem (make<ui::Knob> (s, Params::duckAttack, "Attack", C::duck));
    duckPlate->addItem (make<ui::Knob> (s, Params::duckHold, "Hold", C::duck));
    duckPlate->addItem (make<ui::Knob> (s, Params::duckRelease, "Release", C::duck));
    duckPlate->addItem (make<ui::Knob> (s, Params::duckMakeup, "Makeup", C::duck));
    auto& detect = make<ui::SlideSwitch> (s, Params::duckSource, juce::StringArray { "INPUT", "S-CHAIN" }, C::duck);
    duckPlate->addItem (make<ui::Captioned> ("Detect", detect, 112));
    duckPlate->setSide (grMeter, 40);
    addAndMakeVisible (*duckPlate);

    // Master
    masterPlate = std::make_unique<ui::RowPlate> ("Master", C::master);
    auto& routing = make<ui::SlideSwitch> (s, Params::routing, juce::StringArray { "SERIAL", "PARALLEL" }, C::delay);
    masterPlate->addItem (make<ui::Captioned> ("Routing", routing, 150));
    masterPlate->addItem (make<ui::Knob> (s, Params::mix, "Mix", C::master));
    masterPlate->addItem (make<ui::Knob> (s, Params::output, "Output", C::master));
    addAndMakeVisible (*masterPlate);

    setResizable (true, true);
    setResizeLimits (868, 616, 1736, 1232);
    getConstrainer()->setFixedAspectRatio (1240.0 / 880.0);
    setSize (1240, 880);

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
    auto& s = repeater.apvts;
    for (auto& d : delays)
        d->refresh (s);

    duckPlate->setContentAlpha (s.getRawParameterValue (Params::duckOn)->load() > 0.5f ? 1.0f : 0.45f);
    grMeter.setReduction (repeater.duckReductionDb.load());
}

void RepeaterAudioProcessorEditor::paint (juce::Graphics& g)
{
    auto r = getLocalBounds().toFloat();

    // Chassis: dark gradient with a brushed grain
    juce::ColourGradient bg (C::bgTop, 0.0f, 0.0f, C::bgBottom, 0.0f, r.getBottom(), false);
    g.setGradientFill (bg);
    g.fillRect (r);
    g.setTiledImageFill (brushed, 0, 0, 1.0f);
    g.fillRect (r);
    juce::ColourGradient vignette (juce::Colours::transparentBlack, r.getCentreX(), r.getCentreY(),
                                   juce::Colours::black.withAlpha (0.45f), 0.0f, 0.0f, true);
    g.setGradientFill (vignette);
    g.fillRect (r);

    // Header
    auto header = getLocalBounds().removeFromTop (70).reduced (26, 0).toFloat();

    g.setFont (font (11.0f, true));
    drawEngraved (g, "S J A M   A U D I O", header.removeFromLeft (150.0f), juce::Justification::centredLeft, C::dim);

    // Name: gothic, embossed chrome
    const auto nameArea = header.removeFromLeft (420.0f).translated (0.0f, -1.0f);
    g.setFont (ui::gothicFont (50.0f));
    g.setColour (juce::Colours::black.withAlpha (0.8f));
    g.drawText ("Grim Repeater", nameArea.translated (0.0f, 2.0f), juce::Justification::centredLeft, false);
    juce::ColourGradient chrome (juce::Colour (0xfff4f6f8), 0.0f, nameArea.getY() + 16.0f,
                                 juce::Colour (0xff8d949e), 0.0f, nameArea.getBottom() - 14.0f, false);
    g.setGradientFill (chrome);
    g.drawText ("Grim Repeater", nameArea, juce::Justification::centredLeft, false);

    g.setFont (font (10.5f, true));
    drawEngraved (g, juce::String::fromUTF8 ("TRIPLE DELAY  \xc2\xb7  DRIVE  \xc2\xb7  MODULATION  \xc2\xb7  DUCKING  \xc2\xb7  ") + sjamVersionText(),
                  header.withTrimmedRight (290.0f), juce::Justification::centredRight, C::dim.withAlpha (0.8f));

    // Drop shadows beneath every plate
    for (juce::Component* c : { (juce::Component*) delays[0].get(), (juce::Component*) delays[1].get(), (juce::Component*) delays[2].get(),
                                (juce::Component*) duckPlate.get(), (juce::Component*) masterPlate.get() })
        juce::DropShadow (juce::Colours::black.withAlpha (0.6f), 18, { 0, 8 }).drawForRectangle (g, c->getBounds());
}

void RepeaterAudioProcessorEditor::resized()
{
    // presets: top right of the header
    presets.setBounds (getWidth() - 26 - 270, 21, 270, 28);

    auto r = getLocalBounds().reduced (16);
    r.removeFromTop (56);
    const int gap = 14;

    auto bottom = r.removeFromBottom (juce::roundToInt ((float) r.getHeight() * 0.205f));
    r.removeFromBottom (gap);

    const int w = (r.getWidth() - 2 * gap) / 3;
    for (int i = 0; i < Params::numDelays; ++i)
    {
        delays[i]->setBounds (i == Params::numDelays - 1 ? r : r.removeFromLeft (w));
        r.removeFromLeft (gap);
    }

    masterPlate->setBounds (bottom.removeFromRight (juce::roundToInt ((float) bottom.getWidth() * 0.30f)));
    bottom.removeFromRight (gap);
    duckPlate->setBounds (bottom);
}
