// Offline DSP checks for SJAM Repeater. Build with -DSJAM_BUILD_TESTS=ON, run SJAMRepeaterTests.
// Pass a file path as the first argument to also render a PNG snapshot of the editor.

#include "PluginProcessor.h"
#include "PluginEditor.h"

namespace
{
    int failures = 0;

    void check (bool ok, const juce::String& what)
    {
        std::cout << (ok ? "  PASS  " : "  FAIL  ") << what << std::endl;
        if (! ok) ++failures;
    }

    void set (RepeaterAudioProcessor& p, const juce::String& id, float value)
    {
        auto* param = p.apvts.getParameter (id);
        param->setValueNotifyingHost (param->convertTo0to1 (value));
    }

    constexpr double sr = 48000.0;
    constexpr int block = 512;

    /** Runs 'seconds' of audio through the plugin. 'input' fills each block (absolute sample index). */
    juce::AudioBuffer<float> run (RepeaterAudioProcessor& p, double seconds,
                                  std::function<float (int64_t, int)> input)
    {
        const int total = (int) (seconds * sr);
        juce::AudioBuffer<float> out (2, total);
        juce::AudioBuffer<float> buf (2, block);
        juce::MidiBuffer midi;
        for (int pos = 0; pos < total; pos += block)
        {
            const int n = juce::jmin (block, total - pos);
            buf.setSize (2, n, false, false, true);
            for (int ch = 0; ch < 2; ++ch)
                for (int i = 0; i < n; ++i)
                    buf.setSample (ch, i, input (pos + i, ch));
            p.processBlock (buf, midi);
            for (int ch = 0; ch < 2; ++ch)
                out.copyFrom (ch, pos, buf, ch, 0, n);
        }
        return out;
    }

    float peakIn (const juce::AudioBuffer<float>& b, double fromS, double toS)
    {
        const int a = (int) (fromS * sr), z = juce::jmin (b.getNumSamples(), (int) (toS * sr));
        float m = 0.0f;
        for (int ch = 0; ch < b.getNumChannels(); ++ch)
            m = juce::jmax (m, b.getMagnitude (ch, a, z - a));
        return m;
    }

    bool allFinite (const juce::AudioBuffer<float>& b)
    {
        for (int ch = 0; ch < b.getNumChannels(); ++ch)
            for (int i = 0; i < b.getNumSamples(); ++i)
                if (! std::isfinite (b.getSample (ch, i))) return false;
        return true;
    }

    std::unique_ptr<RepeaterAudioProcessor> makePlugin()
    {
        auto p = std::make_unique<RepeaterAudioProcessor>();
        p->setPlayConfigDetails (2, 2, sr, block);
        p->prepareToPlay (sr, block);
        return p;
    }

    auto impulse = [] (int64_t n, int) { return n == 0 ? 1.0f : 0.0f; };
}

int main (int argc, char** argv)
{
    juce::ScopedJuceInitialiser_GUI init;

    std::cout << "Single tap, 375 ms, 50 % feedback, 100 % wet" << std::endl;
    {
        auto p = makePlugin();
        set (*p, Params::mix, 100.0f);
        set (*p, Params::hpf, Params::hpfOffHz);
        set (*p, Params::lpf, Params::lpfOffHz);
        set (*p, Params::delay (0, "feedback"), 50.0f);
        set (*p, Params::delay (0, "level"), 100.0f);
        set (*p, Params::delay (0, "pan"), 0.0f);
        p->prepareToPlay (sr, block); // snap smoothers to the new values

        auto out = run (*p, 1.5, impulse);
        const float e1 = peakIn (out, 0.370, 0.380);
        const float e2 = peakIn (out, 0.745, 0.755);
        const float gap = peakIn (out, 0.40, 0.70);
        check (peakIn (out, 0.0, 0.36) < 1.0e-4f, "no dry signal at 100 % wet");
        check (e1 > 0.9f && e1 < 1.1f, "first echo at 375 ms ~ unity (" + juce::String (e1, 3) + ")");
        check (e2 > 0.4f && e2 < 0.6f, "second echo ~ 0.5 (" + juce::String (e2, 3) + ")");
        check (gap < 1.0e-3f, "silence between echoes");
    }

    std::cout << "Serial routing: tap 2 repeats tap 1's output" << std::endl;
    {
        auto p = makePlugin();
        set (*p, Params::routing, 0.0f);
        set (*p, Params::mix, 100.0f);
        set (*p, Params::hpf, Params::hpfOffHz);
        set (*p, Params::lpf, Params::lpfOffHz);
        set (*p, Params::delay (0, "time"), 100.0f);
        set (*p, Params::delay (0, "feedback"), 0.0f);
        set (*p, Params::delay (0, "level"), 0.0f);
        set (*p, Params::delay (0, "pan"), 0.0f);
        set (*p, Params::delay (1, "on"), 1.0f);
        set (*p, Params::delay (1, "time"), 200.0f);
        set (*p, Params::delay (1, "feedback"), 0.0f);
        set (*p, Params::delay (1, "level"), 100.0f);
        set (*p, Params::delay (1, "pan"), 0.0f);
        p->prepareToPlay (sr, block);

        auto out = run (*p, 0.6, impulse);
        check (peakIn (out, 0.295, 0.305) > 0.9f, "echo arrives at 100 + 200 = 300 ms");
        check (peakIn (out, 0.0, 0.29) < 1.0e-3f, "nothing before 300 ms");
    }

    std::cout << "Parallel routing: taps are independent" << std::endl;
    {
        auto p = makePlugin();
        set (*p, Params::mix, 100.0f);
        set (*p, Params::hpf, Params::hpfOffHz);
        set (*p, Params::lpf, Params::lpfOffHz);
        set (*p, Params::delay (0, "time"), 100.0f);
        set (*p, Params::delay (0, "feedback"), 0.0f);
        set (*p, Params::delay (1, "on"), 1.0f);
        set (*p, Params::delay (1, "time"), 200.0f);
        set (*p, Params::delay (1, "feedback"), 0.0f);
        p->prepareToPlay (sr, block);
        auto out = run (*p, 0.6, impulse);
        check (peakIn (out, 0.095, 0.105) > 0.2f && peakIn (out, 0.195, 0.205) > 0.2f, "echoes at 100 ms and 200 ms");
        check (peakIn (out, 0.29, 0.31) < 1.0e-2f, "no 300 ms cascade");
    }

    std::cout << "Tempo sync at 120 BPM (no host) : 1/4 = 500 ms" << std::endl;
    {
        auto p = makePlugin();
        set (*p, Params::mix, 100.0f);
        set (*p, Params::hpf, Params::hpfOffHz);
        set (*p, Params::lpf, Params::lpfOffHz);
        set (*p, Params::delay (0, "sync"), 1.0f);
        set (*p, Params::delay (0, "division"), 9.0f);
        set (*p, Params::delay (0, "feedback"), 0.0f);
        p->prepareToPlay (sr, block);
        auto out = run (*p, 0.7, impulse);
        check (peakIn (out, 0.495, 0.505) > 0.5f, "echo at 500 ms");
    }

    std::cout << "Ducking: repeats are pushed down while input plays, recover in the gap" << std::endl;
    {
        auto burst = [] (int64_t n, int) { return n < (int64_t) (1.0 * sr) ? 0.5f * (float) std::sin (n * 0.05) : 0.0f; };

        auto measure = [&] (bool duck)
        {
            auto p = makePlugin();
            set (*p, Params::mix, 100.0f);
            set (*p, Params::delay (0, "time"), 200.0f);
            set (*p, Params::delay (0, "feedback"), 60.0f);
            set (*p, Params::duckOn, duck ? 1.0f : 0.0f);
            set (*p, Params::duckThresh, -30.0f);
            set (*p, Params::duckRatio, 10.0f);
            set (*p, Params::duckRelease, 150.0f);
            set (*p, Params::duckHold, 50.0f);
            p->prepareToPlay (sr, block);
            auto out = run (*p, 2.0, burst);
            return std::pair<float, float> { peakIn (out, 0.6, 0.95), peakIn (out, 1.5, 1.7) };
        };

        auto [duringOff, afterOff] = measure (false);
        auto [duringOn, afterOn]   = measure (true);
        const float duringDb = juce::Decibels::gainToDecibels (duringOn / duringOff);
        const float afterDb  = juce::Decibels::gainToDecibels (afterOn / afterOff);
        check (duringDb < -12.0f, "wet reduced while playing (" + juce::String (duringDb, 1) + " dB)");
        check (afterDb > -1.0f, "wet recovers in the gap (" + juce::String (afterDb, 1) + " dB)");
    }

    std::cout << "Stress: 3 taps, 110 % feedback, drive, modulation, resonant filters, ping-pong" << std::endl;
    {
        auto p = makePlugin();
        for (int i = 0; i < 3; ++i)
        {
            set (*p, Params::delay (i, "on"), 1.0f);
            set (*p, Params::delay (i, "feedback"), 110.0f);
            set (*p, Params::delay (i, "pingpong"), 1.0f);
        }
        set (*p, Params::driveOn, 1.0f);
        set (*p, Params::drive, 36.0f);
        set (*p, Params::driveType, 1.0f);
        set (*p, Params::modOn, 1.0f);
        set (*p, Params::modDepth, 10.0f);
        set (*p, Params::modRate, 8.0f);
        set (*p, Params::modShape, 2.0f);
        set (*p, Params::filterQ, 4.0f);
        set (*p, Params::duckOn, 1.0f);
        juce::Random rng (1);
        auto out = run (*p, 6.0, [&] (int64_t n, int) { return n < sr ? rng.nextFloat() * 2.0f - 1.0f : 0.0f; });
        check (allFinite (out), "output is finite");
        check (peakIn (out, 0.0, 6.0) < 16.0f, "output bounded (peak " + juce::String (peakIn (out, 0.0, 6.0), 2) + ")");

        // Toggle routing and taps while running.
        set (*p, Params::routing, 0.0f);
        set (*p, Params::delay (1, "on"), 0.0f);
        set (*p, Params::filterPos, 1.0f);
        out = run (*p, 2.0, [&] (int64_t, int) { return rng.nextFloat() - 0.5f; });
        check (allFinite (out), "finite after switching routing / taps / filter position");
    }

    std::cout << "Mono in -> stereo out layout and odd block sizes" << std::endl;
    {
        RepeaterAudioProcessor p;
        auto layout = p.getBusesLayout();
        layout.inputBuses.getReference (0) = juce::AudioChannelSet::mono();
        check (p.setBusesLayout (layout), "mono -> stereo accepted");
        p.prepareToPlay (sr, 64);
        juce::AudioBuffer<float> buf (3, 1000); // 1 main in + sidechain (disabled) / 2 out
        buf.clear();
        buf.setSample (0, 0, 1.0f);
        juce::MidiBuffer midi;
        p.processBlock (buf, midi); // larger than prepared block size
        bool ok = true;
        for (int ch = 0; ch < 2; ++ch)
            for (int i = 0; i < 1000; ++i)
                ok = ok && std::isfinite (buf.getSample (ch, i));
        check (ok, "oversized block handled");
    }

    if (argc > 1)
    {
        auto p = makePlugin();
        set (*p, Params::delay (1, "on"), 1.0f);
        set (*p, Params::delay (1, "sync"), 1.0f);
        set (*p, Params::modOn, 1.0f);
        set (*p, Params::duckOn, 1.0f);
        std::unique_ptr<juce::AudioProcessorEditor> ed (p->createEditor());
        ed->setSize (1160, 720);
        auto img = ed->createComponentSnapshot (ed->getLocalBounds(), true, 1.0f);
        juce::File f { juce::String (argv[1]) };
        f.deleteFile();
        juce::FileOutputStream os (f);
        juce::PNGImageFormat().writeImageToStream (img, os);
        std::cout << "Editor snapshot written to " << f.getFullPathName() << std::endl;
    }

    std::cout << (failures == 0 ? "ALL TESTS PASSED" : juce::String (failures) + " TEST(S) FAILED") << std::endl;
    return failures == 0 ? 0 : 1;
}
