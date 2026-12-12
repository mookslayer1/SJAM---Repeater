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

    static constexpr int chunkSize = 32; // control-rate update interval (samples)

private:
    void updateChunkParameters (float bpm);
    void processChunk (int start, int num, float& maxReduction);

    struct TapParams
    {
        std::atomic<float> *mode = nullptr, *time = nullptr, *sync = nullptr, *division = nullptr,
                           *feedback = nullptr, *level = nullptr, *pan = nullptr, *pingPong = nullptr,
                           *order = nullptr, *driveLoop = nullptr, *modLoop = nullptr, *filterLoop = nullptr,
                           *driveOn = nullptr, *drive = nullptr, *driveTone = nullptr, *driveOut = nullptr,
                           *modOn = nullptr, *modRate = nullptr, *modDepth = nullptr, *modSpread = nullptr, *modShape = nullptr,
                           *hpf = nullptr, *lpf = nullptr;
    };

    struct Tap
    {
        sjam::DelayLine line;
        sjam::DelayLine vibrato;       // Mod as a stand-alone vibrato (when not next to the delay)
        sjam::Overdrive drive;
        sjam::Lfo lfo;
        sjam::ToneFilter chainFilter;  // Filter module (fixed Butterworth slopes)
        sjam::Smoother enable, gainL, gainR, modDepth, hpfHz, lpfHz;

        bool active = false;   // producing audio (enabled, or fading out)
        bool enabled = false;
        Params::Order order { Params::moduleDrive, Params::moduleMod, Params::moduleDelay, Params::moduleFilter };
        bool modOnTime = true;         // Mod directly next to the Delay -> modulates the delay time
        bool driveLoop = false, modLoop = false, filterLoop = false; // inside the feedback loop
        float driveAmount = 0.3f, driveTone = 6000.0f, driveOut = 0.0f;
        float modRate = 0.5f;
        double modSpread = 0.25;
        sjam::Lfo::Shape modShape = sjam::Lfo::Shape::sine;
        float bufL[chunkSize] {}, bufR[chunkSize] {};
        float modL[chunkSize] {}, modR[chunkSize] {};
    };

    std::atomic<float>* pRouting = nullptr;
    std::atomic<float>* pMix = nullptr;
    std::atomic<float>* pOutput = nullptr;
    TapParams pTap[Params::numDelays];
    std::atomic<float>* pDuckOn = nullptr;
    std::atomic<float>* pDuckThresh = nullptr;
    std::atomic<float>* pDuckRatio = nullptr;
    std::atomic<float>* pDuckKnee = nullptr;
    std::atomic<float>* pDuckAttack = nullptr;
    std::atomic<float>* pDuckHold = nullptr;
    std::atomic<float>* pDuckRelease = nullptr;
    std::atomic<float>* pDuckMakeup = nullptr;
    std::atomic<float>* pDuckSource = nullptr;

    double sr = 44100.0;
    int maxBlock = 512;
    Tap taps[Params::numDelays];
    sjam::Ducker ducker;
    sjam::Smoother dryGain, wetGain, outGain;

    bool serial = false;
    bool duckOn = false;
    bool wasDuckOn = false;

    juce::AudioBuffer<float> dryBuffer;
    std::vector<float> detector;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (RepeaterAudioProcessor)
};
