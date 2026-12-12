#pragma once

#include <juce_gui_basics/juce_gui_basics.h>
#include "PluginProcessor.h"
#include "SjamPresetBar.h"

namespace ui
{
    using APVTS = juce::AudioProcessorValueTreeState;

    /** Gothic display face (Pirata One, SIL OFL) used for the name and module titles. */
    juce::Font gothicFont (float height);

    class LookAndFeel : public juce::LookAndFeel_V4
    {
    public:
        LookAndFeel();
        void drawRotarySlider (juce::Graphics&, int x, int y, int w, int h, float pos,
                               float startAngle, float endAngle, juce::Slider&) override;
        void drawToggleButton (juce::Graphics&, juce::ToggleButton&, bool highlighted, bool down) override;
        void drawComboBox (juce::Graphics&, int w, int h, bool down, int bx, int by, int bw, int bh, juce::ComboBox&) override;
        void positionComboBoxText (juce::ComboBox&, juce::Label&) override;
        juce::Font getComboBoxFont (juce::ComboBox&) override;
        juce::Font getPopupMenuFont() override;
        juce::Label* createSliderTextBox (juce::Slider&) override;
    };

    // ------------------------------------------------------------------ controls
    class Knob : public juce::Component
    {
    public:
        Knob (APVTS&, const juce::String& paramId, const juce::String& name, juce::Colour accent, bool bipolar = false);
        void resized() override;
        juce::Slider slider;
        juce::Label label;
    private:
        std::unique_ptr<APVTS::SliderAttachment> attachment;
    };

    /** Illuminated push button. */
    class Toggle : public juce::Component
    {
    public:
        Toggle (APVTS&, const juce::String& paramId, const juce::String& text, juce::Colour accent);
        void resized() override { button.setBounds (getLocalBounds()); }
        /** Shows the LED lit and locks the button (used when a delay is in Link mode). */
        void setForcedOn (bool forced);
        juce::ToggleButton button;
    private:
        std::unique_ptr<APVTS::ButtonAttachment> attachment;
    };

    /** Hardware-style slide switch with 2 or 3 positions, bound to a choice parameter. */
    class SlideSwitch : public juce::Component
    {
    public:
        SlideSwitch (APVTS&, const juce::String& paramId, juce::StringArray labels, juce::Colour accent);
        void paint (juce::Graphics&) override;
        void mouseDown (const juce::MouseEvent&) override;
        void mouseDrag (const juce::MouseEvent&) override;
        int getIndex() const noexcept { return index; }
    private:
        void select (int newIndex);
        juce::StringArray labels;
        juce::Colour accent;
        int index = 0;
        std::unique_ptr<juce::ParameterAttachment> attachment;
    };

    /** LCD-style selector with an optional caption above. */
    class Choice : public juce::Component
    {
    public:
        Choice (APVTS&, const juce::String& paramId, const juce::String& name, juce::Colour accent);
        void resized() override;
        juce::ComboBox box;
        juce::Label label;
    private:
        std::unique_ptr<APVTS::ComboBoxAttachment> attachment;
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

    /** Small hardware button with an up or down arrow (moves a module in the chain). */
    class MoveButton : public juce::Button
    {
    public:
        MoveButton (bool pointsUp, juce::Colour accent);
        void paintButton (juce::Graphics&, bool highlighted, bool down) override;
    private:
        bool up;
        juce::Colour accent;
    };

    // ------------------------------------------------------------------ containers
    /** Recessed well inside a delay: one module of its chain (Delay / Drive / Mod / Filter). */
    class Well : public juce::Component
    {
    public:
        Well (const juce::String& title, juce::Colour accent);
        void setHeaderLeft (juce::Component& c, int width)  { addAndMakeVisible (c); left = &c; leftWidth = width; }
        void setHeaderRight (juce::Component& c, int width) { addAndMakeVisible (c); right = &c; rightWidth = width; }
        void addItem (juce::Component& c) { addAndMakeVisible (c); items.push_back (&c); }
        /** A row under the knobs (e.g. Division / Sync / Ping-Pong). */
        void setFooter (juce::Component& c, int height) { addAndMakeVisible (c); footer = &c; footerHeight = height; }
        /** Adds up/down buttons to the header; onMove receives -1 (up) or +1 (down). */
        void enableMoveButtons (std::function<void (int)> onMove);
        void setMovable (bool canMoveUp, bool canMoveDown);
        /** A LOOP button in the header (puts this module inside the delay's feedback loop). */
        void setLoopToggle (juce::Component& c, int width) { addAndMakeVisible (c); loopToggle = &c; loopWidth = width; }
        /** Small engraved note in the header, e.g. what the Mod is doing in this position. */
        void setSubtitle (const juce::String& text);
        void setContentAlpha (float a);
        void paint (juce::Graphics&) override;
        void resized() override;
        juce::Colour accent;
    private:
        juce::String title, subtitle;
        juce::Component* left = nullptr;
        juce::Component* right = nullptr;
        juce::Component* footer = nullptr;
        juce::Component* loopToggle = nullptr;
        int leftWidth = 0, rightWidth = 0, footerHeight = 0, loopWidth = 0;
        std::vector<juce::Component*> items;
        std::unique_ptr<MoveButton> upButton, downButton;
        juce::Rectangle<int> subtitleArea;
    };

    /** Lays out a row of children with equal widths. */
    class Row : public juce::Component
    {
    public:
        void add (juce::Component& c) { addAndMakeVisible (c); children.push_back (&c); }
        void resized() override;
    private:
        std::vector<juce::Component*> children;
    };

    /** Raised faceplate with screws, a gothic title and a header control on the right. */
    class Plate : public juce::Component
    {
    public:
        Plate (const juce::String& title, juce::Colour accent);
        void setHeaderRight (juce::Component& c, int width) { addAndMakeVisible (c); headerRight = &c; headerRightWidth = width; }
        void paint (juce::Graphics&) override;
        void resized() override;
        /** Area below the header, inside the plate's margins. */
        juce::Rectangle<int> getContentArea() const;
        juce::Colour accent;
    protected:
        virtual void layoutContent (juce::Rectangle<int>) {}
    private:
        juce::String title;
        juce::Component* headerRight = nullptr;
        int headerRightWidth = 0;
    };

    /** Plate with a single row of controls (+ optional meter on the right). */
    class RowPlate : public Plate
    {
    public:
        using Plate::Plate;
        void addItem (juce::Component& c) { addAndMakeVisible (c); items.push_back (&c); }
        void setSide (juce::Component& c, int width) { addAndMakeVisible (c); side = &c; sideWidth = width; }
        void setContentAlpha (float a);
    protected:
        void layoutContent (juce::Rectangle<int>) override;
    private:
        std::vector<juce::Component*> items;
        juce::Component* side = nullptr;
        int sideWidth = 0;
    };

    /** One complete delay: its Delay, Drive, Mod and Filter modules, stacked in chain order. */
    class DelayModule : public Plate
    {
    public:
        DelayModule (APVTS&, int index);
        void refresh (APVTS&);
        void paintOverChildren (juce::Graphics&) override;
    protected:
        void layoutContent (juce::Rectangle<int>) override;
    private:
        void moveModule (int module, int direction);
        Well& wellFor (int module);
        bool isLooped (int module) const;
        /** Main-chain modules in order (looped ones removed). */
        std::vector<int> chainModules() const;

        APVTS& state;
        int index;
        Params::Order order;
        std::vector<std::unique_ptr<juce::Component>> owned;
        template <typename T, typename... Args> T& make (Args&&... args)
        {
            auto c = std::make_unique<T> (std::forward<Args> (args)...);
            auto& r = *c; owned.push_back (std::move (c)); return r;
        }

        SlideSwitch* modeSwitch = nullptr;
        Knob *time = nullptr, *feedback = nullptr, *level = nullptr, *pan = nullptr;
        Choice* division = nullptr;
        Toggle *sync = nullptr, *pingPong = nullptr;
        Well delayWell, driveWell, modWell, filterWell;
        Toggle *driveOn = nullptr, *modOn = nullptr;
        bool loopFlags[Params::numModules] {};       // indexed by module
        juce::Rectangle<int> loopFrom, loopTo;        // for the feedback bracket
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

    RepeaterAudioProcessor& repeater;
    sjam::PresetBar presets;
    ui::LookAndFeel lnf;
    juce::Image brushed;

    std::vector<std::unique_ptr<juce::Component>> owned;
    template <typename T, typename... Args> T& make (Args&&... args)
    {
        auto c = std::make_unique<T> (std::forward<Args> (args)...);
        auto& r = *c; owned.push_back (std::move (c)); return r;
    }

    std::unique_ptr<ui::DelayModule> delays[Params::numDelays];
    std::unique_ptr<ui::RowPlate> duckPlate, masterPlate;
    ui::Toggle* duckOn = nullptr;
    ui::GainReductionMeter grMeter;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (RepeaterAudioProcessorEditor)
};
