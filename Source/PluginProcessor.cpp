#include "PluginProcessor.h"
#include "PluginEditor.h"

RepeaterAudioProcessor::RepeaterAudioProcessor()
    : AudioProcessor (BusesProperties()
                          .withInput  ("Input",     juce::AudioChannelSet::stereo(), true)
                          .withOutput ("Output",    juce::AudioChannelSet::stereo(), true)
                          .withInput  ("Sidechain", juce::AudioChannelSet::stereo(), false)),
      apvts (*this, nullptr, "GrimRepeater", Params::createLayout())
{
    auto p = [this] (const juce::String& id) { return apvts.getRawParameterValue (id); };

    pRouting = p (Params::routing);
    pMix     = p (Params::mix);
    pOutput  = p (Params::output);

    for (int i = 0; i < Params::numDelays; ++i)
    {
        auto d = [&] (const char* name) { return p (Params::delay (i, name)); };
        auto& t = pTap[i];
        t.mode = d ("mode");            t.time = d ("time");           t.sync = d ("sync");
        t.division = d ("division");    t.feedback = d ("feedback");   t.level = d ("level");
        t.pan = d ("pan");              t.pingPong = d ("pingpong");
        t.order = d ("order");
        t.driveLoop = d ("drive_loop"); t.modLoop = d ("mod_loop"); t.filterLoop = d ("filter_loop");
        t.driveOn = d ("drive_on");     t.drive = d ("drive");         t.driveTone = d ("drive_tone");
        t.driveOut = d ("drive_out");
        t.modOn = d ("mod_on");         t.modRate = d ("mod_rate");    t.modDepth = d ("mod_depth");
        t.modSpread = d ("mod_spread"); t.modShape = d ("mod_shape");
        t.hpf = d ("hpf");              t.lpf = d ("lpf");
    }

    pDuckOn      = p (Params::duckOn);
    pDuckThresh  = p (Params::duckThresh);
    pDuckRatio   = p (Params::duckRatio);
    pDuckKnee    = p (Params::duckKnee);
    pDuckAttack  = p (Params::duckAttack);
    pDuckHold    = p (Params::duckHold);
    pDuckRelease = p (Params::duckRelease);
    pDuckMakeup  = p (Params::duckMakeup);
    pDuckSource  = p (Params::duckSource);
}

bool RepeaterAudioProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    const auto mono = juce::AudioChannelSet::mono();
    const auto stereo = juce::AudioChannelSet::stereo();

    const auto in  = layouts.getMainInputChannelSet();
    const auto out = layouts.getMainOutputChannelSet();

    if (out != mono && out != stereo) return false;
    if (in  != mono && in  != stereo) return false;
    if (in.size() > out.size())       return false; // mono->mono, mono->stereo, stereo->stereo

    if (layouts.inputBuses.size() > 1)
    {
        const auto sc = layouts.getChannelSet (true, 1);
        if (! sc.isDisabled() && sc != mono && sc != stereo) return false;
    }
    return true;
}

void RepeaterAudioProcessor::prepareToPlay (double sampleRate, int samplesPerBlock)
{
    sr = sampleRate;
    maxBlock = juce::jmax (samplesPerBlock, chunkSize);

    dryBuffer.setSize (2, maxBlock, false, true, false);
    detector.assign ((size_t) maxBlock, 0.0f);

    const double maxSeconds = (Params::maxDelayMs + Params::maxModDepthMs) / 1000.0 + 0.05;
    for (int i = 0; i < Params::numDelays; ++i)
    {
        auto& t = taps[i];
        t.line.prepare (sr, maxSeconds);
        t.vibrato.prepare (sr, (Params::maxModDepthMs + 5.0) / 1000.0);
        t.vibrato.setFeedback (0.0f);
        t.vibrato.setDelaySamples ((float) (0.001 * sr)); // 1 ms base; modulation adds on top
        t.vibrato.snapDelay();
        t.drive.prepare (sr, chunkSize);
        t.lfo.prepare (sr);
        t.chainFilter.reset();
        t.enable.prepare (sr, 15.0f, 0.0f);
        t.gainL.prepare (sr, 20.0f, 0.0f);
        t.gainR.prepare (sr, 20.0f, 0.0f);
        t.modDepth.prepare (sr, 50.0f, 0.0f);
        t.hpfHz.prepare (sr / chunkSize, 40.0f, pTap[i].hpf->load());
        t.lpfHz.prepare (sr / chunkSize, 40.0f, pTap[i].lpf->load());
        t.active = t.enabled = false;
    }

    ducker.prepare (sr);
    dryGain.prepare (sr, 20.0f, 1.0f);
    wetGain.prepare (sr, 20.0f, 1.0f);
    outGain.prepare (sr, 20.0f, 1.0f);

    updateChunkParameters (120.0f);
    for (auto* s : { &dryGain, &wetGain, &outGain })
        s->snap();
    for (auto& t : taps)
    {
        t.gainL.snap(); t.gainR.snap(); t.enable.snap(); t.modDepth.snap();
    }
}

void RepeaterAudioProcessor::updateChunkParameters (float bpm)
{
    serial = pRouting->load() < 0.5f;

    // Mix: dry stays at unity up to 50 %, wet reaches unity at 50 %.
    const float m = pMix->load() * 0.01f;
    dryGain.setTarget (m <= 0.5f ? 1.0f : 2.0f * (1.0f - m));
    wetGain.setTarget (m >= 0.5f ? 1.0f : 2.0f * m);
    outGain.setTarget (juce::Decibels::decibelsToGain (pOutput->load()));

    for (int i = 0; i < Params::numDelays; ++i)
    {
        auto& t = taps[i];
        auto& p = pTap[i];

        // Off / On / Link. In Link, Drive and Mod follow the delay's own on/off.
        const int mode = juce::jlimit (0, 2, (int) p.mode->load());
        const bool link = mode == Params::modeLink;
        t.enabled = mode != Params::modeOff;

        if (t.enabled && ! t.active)
        {
            t.line.reset();
            t.drive.reset();
            t.vibrato.reset();
            t.lfo.reset();
            t.chainFilter.reset();
            t.active = true;
        }
        t.enable.setTarget (t.enabled ? 1.0f : 0.0f);

        // Time
        float ms = p.time->load();
        if (p.sync->load() > 0.5f)
        {
            const int div = juce::jlimit (0, Params::numDivisions - 1, (int) p.division->load());
            ms = 60000.0f / juce::jmax (bpm, 20.0f) * Params::divisions[div].beats;
        }
        ms = juce::jlimit (1.0f, Params::maxDelayMs, ms);
        if (p.modLoop->load() > 0.5f)
            ms = juce::jmax (1.0f, ms - 1.0f); // the looped vibrato adds its 1 ms base to every pass
        t.line.setDelaySamples (ms * 0.001f * (float) sr);
        if (t.enable.current < 1.0e-4f) t.line.snapDelay();

        t.line.setFeedback (p.feedback->load() * 0.01f);
        t.line.setPingPong (p.pingPong->load() > 0.5f);

        // Level / pan (balance)
        const float level = p.level->load() * 0.01f;
        const float pan = p.pan->load();
        t.gainL.setTarget (level * (pan > 0.0f ? 1.0f - pan : 1.0f));
        t.gainR.setTarget (level * (pan < 0.0f ? 1.0f + pan : 1.0f));

        // Chain order and loop slot. Looped modules leave the main chain and run inside the
        // feedback path. Mod right next to the Delay (in the main chain) wobbles its time;
        // anywhere else, including in the loop, it is a vibrato.
        t.order = Params::orderFromIndex ((int) p.order->load());
        t.driveLoop  = p.driveLoop->load() > 0.5f;
        t.modLoop    = p.modLoop->load() > 0.5f;
        t.filterLoop = p.filterLoop->load() > 0.5f;
        {
            int pos = 0, modPos = -10, delayPos = -10;
            for (const int m : t.order)
            {
                if ((m == Params::moduleDrive && t.driveLoop) || (m == Params::moduleMod && t.modLoop)
                    || (m == Params::moduleFilter && t.filterLoop))
                    continue;
                if (m == Params::moduleMod)   modPos = pos;
                if (m == Params::moduleDelay) delayPos = pos;
                ++pos;
            }
            t.modOnTime = ! t.modLoop && std::abs (modPos - delayPos) == 1;
        }

        // Drive
        t.drive.setOn (t.enabled && (link || p.driveOn->load() > 0.5f));
        t.driveAmount = p.drive->load() * 0.01f;
        t.driveTone   = p.driveTone->load();
        t.driveOut    = p.driveOut->load();

        // Modulation
        const bool modOn = t.enabled && (link || p.modOn->load() > 0.5f);
        t.modDepth.setTarget (modOn ? p.modDepth->load() * 0.001f * (float) sr : 0.0f);
        t.modRate   = p.modRate->load();
        t.modSpread = p.modSpread->load() / 360.0;
        t.modShape  = (sjam::Lfo::Shape) juce::jlimit (0, 2, (int) p.modShape->load());

        // Filters
        t.hpfHz.setTarget (p.hpf->load());
        t.lpfHz.setTarget (p.lpf->load());
        const float hp = t.hpfHz.next();
        const float lp = t.lpfHz.next();
        const bool hpOn = p.hpf->load() > Params::hpfOffHz + 0.5f || hp > Params::hpfOffHz + 0.5f;
        const bool lpOn = p.lpf->load() < Params::lpfOffHz - 1.0f || lp < Params::lpfOffHz - 1.0f;
        t.line.setFilter (hp, false, lp, false, Params::filterQ, false); // the filter is its own module now
        t.vibrato.setFilter (hp, false, lp, false, Params::filterQ, false);
        t.chainFilter.set (hp, hpOn, lp, lpOn, Params::filterQ, sr);
    }

    // Ducker
    duckOn = pDuckOn->load() > 0.5f;
    if (duckOn && ! wasDuckOn) ducker.reset();
    wasDuckOn = duckOn;
    ducker.setParams (pDuckThresh->load(), pDuckRatio->load(), pDuckKnee->load(),
                      pDuckAttack->load(), pDuckHold->load(), pDuckRelease->load(), pDuckMakeup->load());
}

void RepeaterAudioProcessor::processChunk (int start, int num, float& maxReduction)
{
    float* dryL = dryBuffer.getWritePointer (0) + start;
    float* dryR = dryBuffer.getWritePointer (1) + start;

    float chainL[chunkSize], chainR[chunkSize];   // serial chain signal
    float accL[chunkSize] {}, accR[chunkSize] {}; // summed wet
    std::copy (dryL, dryL + num, chainL);
    std::copy (dryR, dryR + num, chainR);

    for (int k = 0; k < Params::numDelays; ++k)
    {
        auto& t = taps[k];
        if (! t.active) continue; // in serial, an inactive delay passes the chain straight through

        const float* srcL = serial ? chainL : dryL;
        const float* srcR = serial ? chainR : dryR;
        std::copy (srcL, srcL + num, t.bufL);
        std::copy (srcR, srcR + num, t.bufR);

        // Modulation signal for this chunk (used by the delay time or the vibrato)
        bool modActive = false;
        for (int i = 0; i < num; ++i)
        {
            t.lfo.advance (t.modRate);
            const float depth = t.modDepth.next();
            if (depth > 1.0e-3f)
            {
                const auto seed = (uint32_t) (k + 1);
                t.modL[i] = depth * 0.5f * (1.0f + t.lfo.value (t.modShape, 0.0, seed));
                t.modR[i] = depth * 0.5f * (1.0f + t.lfo.value (t.modShape, t.modSpread, seed));
                modActive = true;
            }
            else
            {
                t.modL[i] = t.modR[i] = 0.0f;
            }
        }

        auto runFilter = [&t] (float* l, float* r, int n)
        {
            for (int i = 0; i < n; ++i)
            {
                l[i] = t.chainFilter.process (l[i], 0);
                r[i] = t.chainFilter.process (r[i], 1);
            }
        };
        auto runVibrato = [&t] (float* l, float* r, int n)
        {
            for (int i = 0; i < n; ++i)
            {
                float yL, yR;
                t.vibrato.process (l[i], r[i], t.modL[i], t.modR[i], yL, yR);
                l[i] = yL;
                r[i] = yR;
            }
        };

        // Run the main chain in the user's order (looped modules run inside the Delay instead)
        for (const int module : t.order)
        {
            switch (module)
            {
                case Params::moduleDrive:
                    if (! t.driveLoop)
                        t.drive.process (t.bufL, t.bufR, num, t.driveAmount, t.driveTone, t.driveOut);
                    break;

                case Params::moduleFilter:
                    if (! t.filterLoop)
                        runFilter (t.bufL, t.bufR, num);
                    break;

                case Params::moduleMod:
                    if (! t.modLoop && ! t.modOnTime)
                        runVibrato (t.bufL, t.bufR, num);
                    break;

                case Params::moduleDelay:
                default:
                {
                    static const float zeros[chunkSize] {};
                    const bool timeMod = t.modOnTime && modActive;
                    t.line.processBlock (t.bufL, t.bufR, num,
                                         timeMod ? t.modL : zeros, timeMod ? t.modR : zeros,
                                         [&] (float* l, float* r, int n)
                                         {
                                             // Loop slot, fixed order: Drive > Filter > Mod
                                             if (t.driveLoop)  t.drive.process (l, r, n, t.driveAmount, t.driveTone, t.driveOut);
                                             if (t.filterLoop) runFilter (l, r, n);
                                             if (t.modLoop)    runVibrato (l, r, n);
                                         });
                    break;
                }
            }
        }

        for (int i = 0; i < num; ++i)
        {
            const float yL = t.bufL[i], yR = t.bufR[i];
            const float e = t.enable.next();
            accL[i] += yL * e * t.gainL.next();
            accR[i] += yR * e * t.gainR.next();

            if (serial)
            {
                chainL[i] += (yL - chainL[i]) * e;
                chainR[i] += (yR - chainR[i]) * e;
            }
        }

        if (! t.enabled && t.enable.current < 1.0e-4f)
            t.active = false;
    }

    for (int i = 0; i < num; ++i)
    {
        float wL = accL[i], wR = accR[i];
        if (duckOn)
        {
            const float g = ducker.process (detector[(size_t) (start + i)]);
            wL *= g;
            wR *= g;
            maxReduction = juce::jmax (maxReduction, ducker.getReductionDb());
        }

        const float dg = dryGain.next(), wg = wetGain.next(), og = outGain.next();
        dryL[i] = (dryL[i] * dg + wL * wg) * og;
        dryR[i] = (dryR[i] * dg + wR * wg) * og;
    }
}

void RepeaterAudioProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
{
    juce::ScopedNoDenormals noDenormals;

    auto mainIn  = getBusBuffer (buffer, true, 0);
    auto mainOut = getBusBuffer (buffer, false, 0);
    const int inCh  = mainIn.getNumChannels();
    const int outCh = mainOut.getNumChannels();
    const int total = buffer.getNumSamples();

    if (outCh == 0) return;

    const bool useSidechain = pDuckSource->load() > 0.5f
                              && getBusCount (true) > 1
                              && getBus (true, 1) != nullptr
                              && getBus (true, 1)->isEnabled();
    auto scBuffer = useSidechain ? getBusBuffer (buffer, true, 1) : juce::AudioBuffer<float>();
    const int scCh = useSidechain ? scBuffer.getNumChannels() : 0;

    float bpm = 120.0f;
    if (auto* ph = getPlayHead())
        if (auto pos = ph->getPosition())
            if (auto b = pos->getBpm())
                bpm = (float) *b;

    float maxReduction = 0.0f;

    for (int offset = 0; offset < total; offset += maxBlock)
    {
        const int len = juce::jmin (maxBlock, total - offset);

        // Dry copy (mono input feeds both sides)
        for (int ch = 0; ch < 2; ++ch)
        {
            if (inCh > 0)
                dryBuffer.copyFrom (ch, 0, mainIn, juce::jmin (ch, inCh - 1), offset, len);
            else
                dryBuffer.clear (ch, 0, len);
        }

        // Ducking detector: dry input or external sidechain
        for (int n = 0; n < len; ++n)
        {
            float peak = 0.0f;
            if (scCh > 0)
            {
                for (int ch = 0; ch < scCh; ++ch)
                    peak = juce::jmax (peak, std::abs (scBuffer.getSample (ch, offset + n)));
            }
            else
            {
                peak = juce::jmax (std::abs (dryBuffer.getSample (0, n)), std::abs (dryBuffer.getSample (1, n)));
            }
            detector[(size_t) n] = peak;
        }

        for (int start = 0; start < len; start += chunkSize)
        {
            updateChunkParameters (bpm);
            processChunk (start, juce::jmin (chunkSize, len - start), maxReduction);
        }

        if (outCh >= 2)
        {
            mainOut.copyFrom (0, offset, dryBuffer, 0, 0, len);
            mainOut.copyFrom (1, offset, dryBuffer, 1, 0, len);
        }
        else
        {
            mainOut.copyFrom (0, offset, dryBuffer.getReadPointer (0), len, 0.5f);
            mainOut.addFrom  (0, offset, dryBuffer, 1, 0, len, 0.5f);
        }
    }

    duckReductionDb.store (duckOn ? maxReduction : 0.0f);
}

void RepeaterAudioProcessor::getStateInformation (juce::MemoryBlock& destData)
{
    if (auto xml = apvts.copyState().createXml())
        copyXmlToBinary (*xml, destData);
}

void RepeaterAudioProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    if (auto xml = getXmlFromBinary (data, sizeInBytes))
        if (xml->hasTagName (apvts.state.getType()))
            apvts.replaceState (juce::ValueTree::fromXml (*xml));
}

juce::AudioProcessorEditor* RepeaterAudioProcessor::createEditor()
{
    return new RepeaterAudioProcessorEditor (*this);
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new RepeaterAudioProcessor();
}
