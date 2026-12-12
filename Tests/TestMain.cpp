// Offline DSP checks for Grim Repeater. Build with -DSJAM_BUILD_TESTS=ON, run GrimRepeaterTests.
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

    void setD (RepeaterAudioProcessor& p, int tap, const char* name, float value) { set (p, Params::delay (tap, name), value); }

    void setOrder (RepeaterAudioProcessor& p, int tap, Params::Order o) { setD (p, tap, "order", (float) Params::indexFromOrder (o)); }

    using M = Params::Module;

    constexpr double sr = 48000.0;
    constexpr int block = 512;

    juce::AudioBuffer<float> run (RepeaterAudioProcessor& p, double seconds, std::function<float (int64_t, int)> input)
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

    float rmsIn (const juce::AudioBuffer<float>& b, double fromS, double toS)
    {
        const int a = (int) (fromS * sr), z = juce::jmin (b.getNumSamples(), (int) (toS * sr));
        return b.getRMSLevel (0, a, z - a);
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

    /** Wet only, all filters open, so echoes are clean impulses. */
    void cleanWet (RepeaterAudioProcessor& p)
    {
        set (p, Params::mix, 100.0f);
        for (int i = 0; i < Params::numDelays; ++i)
        {
            setD (p, i, "hpf", Params::hpfOffHz);
            setD (p, i, "lpf", Params::lpfOffHz);
            setD (p, i, "pan", 0.0f);
            setD (p, i, "level", 100.0f);
        }
    }

    auto impulse = [] (int64_t n, int) { return n == 0 ? 1.0f : 0.0f; };

    /** Peak output of the drive stage for a 200 Hz sine at 'amp' (after settling). */
    float drivePeak (float amount, float amp)
    {
        sjam::Overdrive d;
        d.prepare (sr, 32);
        d.setOn (true);
        float L[32], R[32], peak = 0.0f;
        for (int pos = 0; pos < (int) sr; pos += 32)
        {
            for (int i = 0; i < 32; ++i)
                L[i] = R[i] = amp * (float) std::sin (2.0 * juce::MathConstants<double>::pi * 200.0 * (pos + i) / sr);
            d.process (L, R, 32, amount, 20000.0f, 0.0f);
            if (pos > sr / 2)
                for (int i = 0; i < 32; ++i) peak = juce::jmax (peak, std::abs (L[i]));
        }
        return peak;
    }
}

int main (int argc, char** argv)
{
    juce::ScopedJuceInitialiser_GUI init;

    std::cout << "Single delay, 375 ms, 50 % feedback, 100 % wet" << std::endl;
    {
        auto p = makePlugin();
        cleanWet (*p);
        setD (*p, 0, "feedback", 50.0f);
        p->prepareToPlay (sr, block);

        auto out = run (*p, 1.5, impulse);
        const float e1 = peakIn (out, 0.370, 0.380);
        const float e2 = peakIn (out, 0.745, 0.755);
        check (peakIn (out, 0.0, 0.36) < 1.0e-4f, "no dry signal at 100 % wet");
        check (e1 > 0.9f && e1 < 1.1f, "first echo at 375 ms ~ unity (" + juce::String (e1, 3) + ")");
        check (e2 > 0.4f && e2 < 0.6f, "second echo ~ 0.5 (" + juce::String (e2, 3) + ")");
        check (peakIn (out, 0.40, 0.70) < 1.0e-3f, "silence between echoes");
    }

    std::cout << "Serial routing: delay 2 repeats delay 1's output" << std::endl;
    {
        auto p = makePlugin();
        cleanWet (*p);
        set (*p, Params::routing, 0.0f);
        setD (*p, 0, "time", 100.0f);  setD (*p, 0, "feedback", 0.0f); setD (*p, 0, "level", 0.0f);
        setD (*p, 1, "mode", 1.0f);    setD (*p, 1, "time", 200.0f);   setD (*p, 1, "feedback", 0.0f);
        p->prepareToPlay (sr, block);

        auto out = run (*p, 0.6, impulse);
        check (peakIn (out, 0.295, 0.305) > 0.9f, "echo arrives at 100 + 200 = 300 ms");
        check (peakIn (out, 0.0, 0.29) < 1.0e-3f, "nothing before 300 ms");
    }

    std::cout << "Parallel routing: delays are independent" << std::endl;
    {
        auto p = makePlugin();
        cleanWet (*p);
        setD (*p, 0, "time", 100.0f); setD (*p, 0, "feedback", 0.0f);
        setD (*p, 1, "mode", 1.0f);   setD (*p, 1, "time", 200.0f); setD (*p, 1, "feedback", 0.0f);
        p->prepareToPlay (sr, block);
        auto out = run (*p, 0.6, impulse);
        check (peakIn (out, 0.095, 0.105) > 0.9f && peakIn (out, 0.195, 0.205) > 0.9f, "echoes at 100 ms and 200 ms");
        check (peakIn (out, 0.29, 0.31) < 1.0e-3f, "no 300 ms cascade");
    }

    std::cout << "Tempo sync at 120 BPM (no host): 1/4 = 500 ms" << std::endl;
    {
        auto p = makePlugin();
        cleanWet (*p);
        setD (*p, 0, "sync", 1.0f); setD (*p, 0, "division", 9.0f); setD (*p, 0, "feedback", 0.0f);
        p->prepareToPlay (sr, block);
        auto out = run (*p, 0.7, impulse);
        check (peakIn (out, 0.495, 0.505) > 0.9f, "echo at 500 ms");
    }

    std::cout << "Drive curve: smooth at low settings, squishy fuzz at the top" << std::endl;
    {
        const float lowQuiet = drivePeak (0.0f, 0.02f) / 0.02f;
        const float lowLoud  = drivePeak (0.0f, 0.5f) / 0.5f;
        check (lowQuiet > 0.7f && lowQuiet < 1.6f, "0 %: quiet signal ~ unity gain (" + juce::String (lowQuiet, 2) + "x)");
        check (lowLoud < lowQuiet * 0.85f, "0 %: loud peaks already rounding off (" + juce::String (lowLoud, 2) + "x, low headroom)");

        const float fuzzQuiet = drivePeak (1.0f, 0.05f);
        const float fuzzLoud  = drivePeak (1.0f, 0.5f);
        const float squashDb = juce::Decibels::gainToDecibels (fuzzLoud / fuzzQuiet);
        check (squashDb < 3.0f, "100 %: 20 dB more input -> " + juce::String (squashDb, 1) + " dB more output");
        check (fuzzLoud > 0.12f && fuzzLoud < 1.0f, "100 %: output level stays sensible (" + juce::String (fuzzLoud, 2) + ")");
    }

    std::cout << "Link mode: Drive and Mod follow the delay" << std::endl;
    {
        auto tone = [] (int64_t n, int) { return n < (int64_t) (sr * 0.2) ? 0.6f * (float) std::sin (n * 0.03) : 0.0f; };
        auto render = [&] (int mode)
        {
            auto p = makePlugin();
            cleanWet (*p);
            setD (*p, 0, "mode", (float) mode);
            setD (*p, 0, "drive_on", 0.0f);
            setD (*p, 0, "mod_on", 0.0f);
            setD (*p, 0, "drive", 100.0f);
            setD (*p, 0, "time", 100.0f);
            setD (*p, 0, "feedback", 0.0f);
            p->prepareToPlay (sr, block);
            return run (*p, 0.4, tone);
        };
        auto on = render (Params::modeOn), link = render (Params::modeLink);
        float diff = 0.0f;
        for (int i = (int) (0.15 * sr); i < (int) (0.28 * sr); ++i)
            diff = juce::jmax (diff, std::abs (on.getSample (0, i) - link.getSample (0, i)));
        check (diff > 0.1f, "Link engages drive/mod even with their switches off (max diff " + juce::String (diff, 2) + ")");
    }

    std::cout << "Chain order: Drive before vs after the Delay" << std::endl;
    {
        auto render = [&] (bool post)
        {
            auto p = makePlugin();
            cleanWet (*p);
            setD (*p, 0, "drive_on", 1.0f);
            setD (*p, 0, "drive", 80.0f);
            if (post) setOrder (*p, 0, { M::moduleMod, M::moduleDelay, M::moduleDrive, M::moduleFilter });
            else      setOrder (*p, 0, { M::moduleDrive, M::moduleMod, M::moduleDelay, M::moduleFilter });
            setD (*p, 0, "time", 100.0f);
            setD (*p, 0, "feedback", 70.0f);
            p->prepareToPlay (sr, block);
            return run (*p, 1.0, [] (int64_t n, int) { return n < 2400 ? 0.5f * (float) std::sin (n * 0.05) : 0.0f; });
        };
        auto pre = render (false), post = render (true);
        const float preLate  = rmsIn (pre, 0.6, 0.65);
        const float postLate = rmsIn (post, 0.6, 0.65);
        check (allFinite (pre) && allFinite (post), "both finite");
        check (postLate > preLate * 1.5f, "drive after the delay lifts the late repeats (" + juce::String (postLate / juce::jmax (1.0e-9f, preLate), 1) + "x)");
    }

    std::cout << "Chain order: every one of the 24 orders" << std::endl;
    {
        bool namesOk = true, roundTrip = true;
        auto holder = makePlugin();
        auto* param = dynamic_cast<juce::AudioParameterChoice*> (holder->apvts.getParameter (Params::delay (0, "order")));
        namesOk = param != nullptr && param->choices.size() == Params::numOrders
                  && param->getCurrentChoiceName() == "Drive > Mod > Delay > Filter";
        for (int i = 0; i < Params::numOrders; ++i)
            roundTrip = roundTrip && Params::indexFromOrder (Params::orderFromIndex (i)) == i;
        check (namesOk, "24 named orders, default Drive > Mod > Delay > Filter");
        check (roundTrip, "order index <-> order round trip");

        bool allEcho = true;
        for (int i = 0; i < Params::numOrders; ++i)
        {
            auto p = makePlugin();
            cleanWet (*p);
            setD (*p, 0, "order", (float) i);
            setD (*p, 0, "time", 100.0f);
            setD (*p, 0, "feedback", 0.0f);
            p->prepareToPlay (sr, block);
            auto out = run (*p, 0.2, impulse);
            allEcho = allEcho && allFinite (out) && peakIn (out, 0.095, 0.108) > 0.5f && peakIn (out, 0.0, 0.09) < 1.0e-3f;
        }
        check (allEcho, "a clean echo at ~100 ms in all 24 orders");
    }

    std::cout << "Mod position: next to the Delay = delay time, elsewhere = vibrato" << std::endl;
    {
        auto echoTime = [&] (Params::Order o)
        {
            auto p = makePlugin();
            cleanWet (*p);
            setOrder (*p, 0, o);
            setD (*p, 0, "time", 100.0f);
            setD (*p, 0, "feedback", 0.0f);
            p->prepareToPlay (sr, block);
            auto out = run (*p, 0.2, impulse);
            int best = 0; float m = 0.0f;
            for (int i = 0; i < out.getNumSamples(); ++i)
                if (std::abs (out.getSample (0, i)) > m) { m = std::abs (out.getSample (0, i)); best = i; }
            return 1000.0 * best / sr;
        };
        const double adjacent = echoTime ({ M::moduleDrive, M::moduleMod, M::moduleDelay, M::moduleFilter });
        const double apart    = echoTime ({ M::moduleMod, M::moduleFilter, M::moduleDrive, M::moduleDelay });
        check (std::abs (adjacent - 100.0) < 0.1, "Mod next to Delay: echo at " + juce::String (adjacent, 2) + " ms");
        check (std::abs (apart - 101.0) < 0.1, "Mod as vibrato: its 1 ms stage in the chain (" + juce::String (apart, 2) + " ms)");
    }

    std::cout << "Loop slot: modules inside the feedback loop" << std::endl;
    {
        // Filter in the loop: each repeat passes through it again, so repeats get darker each time.
        auto echoRatio = [&] (bool inLoop)
        {
            auto p = makePlugin();
            cleanWet (*p);
            setOrder (*p, 0, { M::moduleDrive, M::moduleMod, M::moduleDelay, M::moduleFilter });
            setD (*p, 0, "lpf", 2000.0f);
            setD (*p, 0, "filter_loop", inLoop ? 1.0f : 0.0f);
            setD (*p, 0, "time", 100.0f);
            setD (*p, 0, "feedback", 60.0f);
            p->prepareToPlay (sr, block);
            auto out = run (*p, 0.45, impulse);
            return peakIn (out, 0.29, 0.32) / peakIn (out, 0.09, 0.12); // 3rd echo vs 1st
        };
        const float chain = echoRatio (false), loop = echoRatio (true);
        check (std::abs (chain - 0.36f) < 0.04f, "filter after the delay: 3rd/1st echo = feedback^2 (" + juce::String (chain, 3) + ")");
        check (loop < chain * 0.75f, "filter in the loop: repeats get darker each pass (" + juce::String (loop, 3) + ")");

        // Mod in the loop: the vibrato's 1 ms is taken off the delay time, so the echo stays on time.
        {
            auto p = makePlugin();
            cleanWet (*p);
            setD (*p, 0, "mod_loop", 1.0f);
            setD (*p, 0, "time", 100.0f);
            setD (*p, 0, "feedback", 0.0f);
            p->prepareToPlay (sr, block);
            auto out = run (*p, 0.2, impulse);
            int best = 0; float m = 0.0f;
            for (int i = 0; i < out.getNumSamples(); ++i)
                if (std::abs (out.getSample (0, i)) > m) { m = std::abs (out.getSample (0, i)); best = i; }
            const double ms = 1000.0 * best / sr;
            check (std::abs (ms - 100.0) < 0.1, "Mod in the loop: echo still at " + juce::String (ms, 2) + " ms");
        }

        // Drive in the loop with high feedback stays bounded.
        {
            auto p = makePlugin();
            cleanWet (*p);
            setD (*p, 0, "drive_on", 1.0f);
            setD (*p, 0, "drive", 100.0f);
            setD (*p, 0, "drive_loop", 1.0f);
            setD (*p, 0, "filter_loop", 1.0f);
            setD (*p, 0, "mod_loop", 1.0f);
            setD (*p, 0, "mod_on", 1.0f);
            setD (*p, 0, "time", 1.0f);      // shortest delay: loop runs block-wise even here
            setD (*p, 0, "feedback", 110.0f);
            p->prepareToPlay (sr, block);
            auto out = run (*p, 2.0, [] (int64_t n, int) { return n < 4800 ? 0.5f * (float) std::sin (n * 0.05) : 0.0f; });
            check (allFinite (out) && peakIn (out, 0.0, 2.0) < 4.0f, "all three in the loop, 1 ms, 110 % feedback: bounded (" + juce::String (peakIn (out, 0.0, 2.0), 2) + ")");
        }
    }

    std::cout << "Ducking: repeats are pushed down while input plays, recover in the gap" << std::endl;
    {
        auto burst = [] (int64_t n, int) { return n < (int64_t) (1.0 * sr) ? 0.5f * (float) std::sin (n * 0.05) : 0.0f; };
        auto measure = [&] (bool duck)
        {
            auto p = makePlugin();
            set (*p, Params::mix, 100.0f);
            setD (*p, 0, "time", 200.0f);
            setD (*p, 0, "feedback", 60.0f);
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

    std::cout << "Stress: 3 delays linked, 110 % feedback, drive 100 %, mod, mixed chain orders" << std::endl;
    {
        auto p = makePlugin();
        for (int i = 0; i < 3; ++i)
        {
            setD (*p, i, "mode", (float) Params::modeLink);
            setD (*p, i, "feedback", 110.0f);
            setD (*p, i, "pingpong", 1.0f);
            setD (*p, i, "drive", 100.0f);
            setD (*p, i, "order", (float) (i * 7 + 3));
            setD (*p, i, "mod_depth", 10.0f);
            setD (*p, i, "mod_rate", 8.0f);
            setD (*p, i, "mod_shape", 2.0f);
            setD (*p, i, "hpf", 400.0f);
            setD (*p, i, "drive_loop", (float) (i == 0));
            setD (*p, i, "filter_loop", (float) (i != 1));
            setD (*p, i, "mod_loop", (float) (i == 2));
        }
        set (*p, Params::duckOn, 1.0f);
        juce::Random rng (1);
        auto out = run (*p, 6.0, [&] (int64_t n, int) { return n < sr ? rng.nextFloat() * 2.0f - 1.0f : 0.0f; });
        check (allFinite (out), "output is finite");
        check (peakIn (out, 0.0, 6.0) < 16.0f, "output bounded (peak " + juce::String (peakIn (out, 0.0, 6.0), 2) + ")");

        set (*p, Params::routing, 0.0f);
        setD (*p, 1, "mode", 0.0f);
        setD (*p, 0, "order", 23.0f);
        setD (*p, 2, "order", 0.0f);
        out = run (*p, 2.0, [&] (int64_t, int) { return rng.nextFloat() - 0.5f; });
        check (allFinite (out), "finite after switching routing / modes / chain order");
    }

    std::cout << "Mono in -> stereo out layout and odd block sizes" << std::endl;
    {
        RepeaterAudioProcessor p;
        auto layout = p.getBusesLayout();
        layout.inputBuses.getReference (0) = juce::AudioChannelSet::mono();
        check (p.setBusesLayout (layout), "mono -> stereo accepted");
        p.prepareToPlay (sr, 64);
        juce::AudioBuffer<float> buf (3, 1000);
        buf.clear();
        buf.setSample (0, 0, 1.0f);
        juce::MidiBuffer midi;
        p.processBlock (buf, midi);
        bool ok = true;
        for (int ch = 0; ch < 2; ++ch)
            for (int i = 0; i < 1000; ++i)
                ok = ok && std::isfinite (buf.getSample (ch, i));
        check (ok, "oversized block handled");
    }

    if (argc > 1)
    {
        auto p = makePlugin();
        setD (*p, 0, "drive_on", 1.0f);
        setD (*p, 1, "mode", (float) Params::modeLink);
        setD (*p, 1, "sync", 1.0f);
        setOrder (*p, 1, { M::moduleFilter, M::moduleDelay, M::moduleDrive, M::moduleMod });
        setD (*p, 0, "filter_loop", 1.0f);
        setD (*p, 1, "drive_loop", 1.0f);
        setD (*p, 0, "mod_on", 1.0f);
        set (*p, Params::duckOn, 1.0f);
        std::unique_ptr<juce::AudioProcessorEditor> ed (p->createEditor());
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
