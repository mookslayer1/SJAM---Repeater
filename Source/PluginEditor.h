#pragma once

#include <juce_gui_basics/juce_gui_basics.h>
#include "PluginProcessor.h"

namespace ui
{
    using APVTS = juce::AudioProcessorValueTreeState;

    class LookAndFeel : public juce::LookAndFeel_V4
    {
    public:
        LookAndFeel();
        void drawRotarySlider (juce::Graphics&, int x, int y, int w, int h, float pos,
                               float startAngle, float endAngle, juce::Slider&) override;
        void drawToggleButton (juce::Graphics&, juce::ToggleButton&, bool highlighted, bool down) override;
        void drawComboBox (juce::Graphics&, int w, int h, bool down, int bx, int by, int bw, int bh, juce::ComboBox&) override;
        juce::Font getComboBoxFont (juce::ComboBox&) override;
        juce::Font getLabelFont (juce::Label&) override;
        juce::Label* createSliderTextBox (juce::Slider&) override;
    };

    class Knob : public juce::Component
    {
    public:
        Knob (APVTS&, const juce::String& paramId, const juce::String& name, juce::Colour accent);
        void resized() override;
        juce::Slider slider;
        juce::Label label;
    private:
        std::unique_ptr<APVTS::SliderAttachment> attachment;
    };

    class Choice : public juce::Component
    {
    public:
        Choice (APVTS&, const juce::String& paramId, const juce::String& name);
        void resized() override;
        juce::ComboBox box;
        juce::Label label;
    private:
        std::unique_ptr<APVTS::ComboBoxAttachment> attachment;
    };

    class Toggle : public juce::Component
    {
    public:
        Toggle (APVTS&, const juce::String& paramId, const juce::String& text, juce::Colour accent);
        void resized() override { button.setBounds (getLocalBounds()); }
        juce::ToggleButton button;
    private:
        std::unique_ptr<APVTS::ButtonAttachment> attachment;
    };

    /** Vertical stack of toggles occupying one grid cell. */
    class ToggleStack : public juce::Component
    {
    public:
        void add (std::unique_ptr<Toggle> t) { addAndMakeVisible (*t); toggles.push_back (std::move (t)); }
        void resized() override;
        std::vector<std::unique_ptr<Toggle>> toggles;
    };

    class GainReductionMeter : public juce::Component
    {
    public:
        void setReduction (float db);
        void paint (juce::Graphics&) override;
    private:
        float reductionDb = 0.0f, peakDb = 0.0f;
        int peakHold = 0;
    };

    /** Titled panel with an optional power switch and a grid of controls. */
    class Section : public juce::Component
    {
    public:
        Section (const juce::String& title, juce::Colour accent, int columns);

        void setPowerToggle (APVTS&, const juce::String& paramId);
        void addItem (juce::Component& c) { addAndMakeVisible (c); items.push_back (&c); }
        void setSideComponent (juce::Component& c, int width) { addAndMakeVisible (c); side = &c; sideWidth = width; }
        void setHeaderComponent (juce::Component& c, int width) { addAndMakeVisible (c); headerExtra = &c; headerExtraWidth = width; }

        /** Dims the controls when the section's power switch is off. */
        void refreshActive();

        void paint (juce::Graphics&) override;
        void resized() override;

        juce::Colour accent;

    private:
        juce::String title;
        int columns;
        std::vector<juce::Component*> items;
        juce::Component* side = nullptr;
        int sideWidth = 0;
        juce::Component* headerExtra = nullptr;
        int headerExtraWidth = 0;
        std::unique_ptr<Toggle> power;
    };
}

class RepeaterAudioProcessorEditor : public juce::AudioProcessorEditor, private juce::Timer
{
public:
    explicit RepeaterAudioProcessorEditor (RepeaterAudioProcessor&);
    ~RepeaterAudioProcessorEditor() override;

    void paint (juce::Graphics&) override;
    void resized() override;

private:
    void timerCallback() override;

    RepeaterAudioProcessor& processor;
    ui::LookAndFeel lnf;

    std::vector<std::unique_ptr<juce::Component>> owned;
    template <typename T, typename... Args>
    T& make (Args&&... args)
    {
        auto c = std::make_unique<T> (std::forward<Args> (args)...);
        auto& ref = *c;
        owned.push_back (std::move (c));
        return ref;
    }

    std::unique_ptr<ui::Section> driveSection, filterSection, modSection, duckSection, masterSection;
    std::unique_ptr<ui::Section> delaySections[Params::numDelays];

    ui::Knob* timeKnobs[Params::numDelays] {};
    ui::Choice* divisionChoices[Params::numDelays] {};
    ui::GainReductionMeter grMeter;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (RepeaterAudioProcessorEditor)
};
