#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include "Parameters.h"
#include "DSP/DelayLine.h"
#include "DSP/Overdrive.h"
#include "DSP/Ducker.h"
#include "DSP/Lfo.h"

class RepeaterAudioProcessor : public juce::AudioProcessor
{
public:
    RepeaterAudioProcessor();
    ~RepeaterAudioProcessor() override = default;

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout& layouts) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    using AudioProcessor::processBlock;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return JucePlugin_Name; }
    bool acceptsMidi() const override { return false; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 10.0; }

    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram (int) override {}
    const juce::String getProgramName (int) override { return {}; }
    void changeProgramName (int, const juce::String&) override {}

    void getStateInformation (juce::MemoryBlock& destData) override;
    void setStateInformation (const void* data, int sizeInBytes) override;

    juce::AudioProcessorValueTreeState apvts;

    /** Current ducking gain reduction in dB (for the editor's meter). */
    std::atomic<float> duckReductionDb { 0.0f };

private:
    void processChunk (int start, int num, float& maxReduction);
    void updateChunkParameters (float bpm);

    struct TapParams
    {
        std::atomic<float>* on = nullptr;
        std::atomic<float>* time = nullptr;
        std::atomic<float>* sync = nullptr;
        std::atomic<float>* division = nullptr;
        std::atomic<float>* feedback = nullptr;
        std::atomic<float>* level = nullptr;
        std::atomic<float>* pan = nullptr;
        std::atomic<float>* pingPong = nullptr;
    };

    struct Tap
    {
        sjam::DelayLine line;
        sjam::Smoother enable, gainL, gainR;
        bool active = false;   // still producing audio (enabled, or fading out)
        bool enabled = false;
    };

    // Parameters
    std::atomic<float>* pRouting = nullptr;
    std::atomic<float>* pMix = nullptr;
    std::atomic<float>* pOutput = nullptr;
    std::atomic<float>* pDriveOn = nullptr;
    std::atomic<float>* pDrive = nullptr;
    std::atomic<float>* pDriveTone = nullptr;
    std::atomic<float>* pDriveOut = nullptr;
    std::atomic<float>* pDriveType = nullptr;
    TapParams pTap[Params::numDelays];
    std::atomic<float>* pModOn = nullptr;
    std::atomic<float>* pModRate = nullptr;
    std::atomic<float>* pModDepth = nullptr;
    std::atomic<float>* pModSpread = nullptr;
    std::atomic<float>* pModShape = nullptr;
    std::atomic<float>* pHpf = nullptr;
    std::atomic<float>* pLpf = nullptr;
    std::atomic<float>* pFilterQ = nullptr;
    std::atomic<float>* pFilterPos = nullptr;
    std::atomic<float>* pDuckOn = nullptr;
    std::atomic<float>* pDuckThresh = nullptr;
    std::atomic<float>* pDuckRatio = nullptr;
    std::atomic<float>* pDuckKnee = nullptr;
    std::atomic<float>* pDuckAttack = nullptr;
    std::atomic<float>* pDuckHold = nullptr;
    std::atomic<float>* pDuckRelease = nullptr;
    std::atomic<float>* pDuckMakeup = nullptr;
    std::atomic<float>* pDuckSource = nullptr;

    // DSP
    double sr = 44100.0;
    int maxBlock = 512;
    Tap taps[Params::numDelays];
    sjam::Overdrive overdrive;
    sjam::Ducker ducker;
    sjam::Lfo lfo;
    sjam::ToneFilter outputFilter;
    sjam::Smoother modDepth, dryGain, wetGain, outGain, hpfHz, lpfHz;

    // Per-chunk state
    bool serial = false;
    bool filterOnOutput = false;
    bool duckOn = false;
    bool wasDuckOn = false;
    float modRateHz = 0.5f;
    double modSpreadCycles = 0.25;
    sjam::Lfo::Shape modShape = sjam::Lfo::Shape::sine;

    juce::AudioBuffer<float> dryBuffer, wetBuffer;
    std::vector<float> detector;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (RepeaterAudioProcessor)
};
