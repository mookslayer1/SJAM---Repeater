#include "PluginProcessor.h"
#include "PluginEditor.h"

namespace
{
    constexpr int chunkSize = 32; // control-rate update interval (samples)
}

RepeaterAudioProcessor::RepeaterAudioProcessor()
    : AudioProcessor (BusesProperties()
                          .withInput  ("Input",     juce::AudioChannelSet::stereo(), true)
                          .withOutput ("Output",    juce::AudioChannelSet::stereo(), true)
                          .withInput  ("Sidechain", juce::AudioChannelSet::stereo(), false)),
      apvts (*this, nullptr, "SJAMRepeater", Params::createLayout())
{
    auto p = [this] (const juce::String& id) { return apvts.getRawParameterValue (id); };

    pRouting  = p (Params::routing);
    pMix      = p (Params::mix);
    pOutput   = p (Params::output);
    pDriveOn  = p (Params::driveOn);
    pDrive    = p (Params::drive);
    pDriveTone= p (Params::driveTone);
    pDriveOut = p (Params::driveOut);
    pDriveType= p (Params::driveType);

    for (int i = 0; i < Params::numDelays; ++i)
    {
        auto& t = pTap[i];
        t.on       = p (Params::delay (i, "on"));
        t.time     = p (Params::delay (i, "time"));
        t.sync     = p (Params::delay (i, "sync"));
        t.division = p (Params::delay (i, "division"));
        t.feedback = p (Params::delay (i, "feedback"));
        t.level    = p (Params::delay (i, "level"));
        t.pan      = p (Params::delay (i, "pan"));
        t.pingPong = p (Params::delay (i, "pingpong"));
    }

    pModOn     = p (Params::modOn);
    pModRate   = p (Params::modRate);
    pModDepth  = p (Params::modDepth);
    pModSpread = p (Params::modSpread);
    pModShape  = p (Params::modShape);

    pHpf       = p (Params::hpf);
    pLpf       = p (Params::lpf);
    pFilterQ   = p (Params::filterQ);
    pFilterPos = p (Params::filterPos);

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
    wetBuffer.setSize (2, maxBlock, false, true, false);
    detector.assign ((size_t) maxBlock, 0.0f);

    const double maxSeconds = (Params::maxDelayMs + Params::maxModDepthMs) / 1000.0 + 0.05;
    for (auto& t : taps)
    {
        t.line.prepare (sr, maxSeconds);
        t.enable.prepare (sr, 15.0f, 0.0f);
        t.gainL.prepare (sr, 20.0f, 0.0f);
        t.gainR.prepare (sr, 20.0f, 0.0f);
        t.active = t.enabled = false;
    }

    overdrive.prepare (sr, maxBlock);
    ducker.prepare (sr);
    lfo.prepare (sr);
    outputFilter.reset();

    modDepth.prepare (sr, 50.0f, 0.0f);
    dryGain.prepare (sr, 20.0f, 1.0f);
    wetGain.prepare (sr, 20.0f, 1.0f);
    outGain.prepare (sr, 20.0f, 1.0f);
    hpfHz.prepare (sr / chunkSize, 40.0f, pHpf->load());
    lpfHz.prepare (sr / chunkSize, 40.0f, pLpf->load());

    updateChunkParameters (120.0f);
    for (auto* s : { &modDepth, &dryGain, &wetGain, &outGain })
        s->snap();
    for (auto& t : taps) { t.gainL.snap(); t.gainR.snap(); t.enable.snap(); }
}

void RepeaterAudioProcessor::updateChunkParameters (float bpm)
{
    serial = pRouting->load() < 0.5f;

    // Mix: dry stays at unity up to 50 %, wet reaches unity at 50 %.
    const float m = pMix->load() * 0.01f;
    dryGain.setTarget (m <= 0.5f ? 1.0f : 2.0f * (1.0f - m));
    wetGain.setTarget (m >= 0.5f ? 1.0f : 2.0f * m);
    outGain.setTarget (juce::Decibels::decibelsToGain (pOutput->load()));

    // Modulation
    const bool modOn = pModOn->load() > 0.5f;
    modDepth.setTarget (modOn ? pModDepth->load() * 0.001f * (float) sr : 0.0f);
    modRateHz = pModRate->load();
    modSpreadCycles = pModSpread->load() / 360.0;
    modShape = (sjam::Lfo::Shape) juce::jlimit (0, 2, (int) pModShape->load());

    // Filters
    hpfHz.setTarget (pHpf->load());
    lpfHz.setTarget (pLpf->load());
    const float hp = hpfHz.next();
    const float lp = lpfHz.next();
    const bool hpOn = pHpf->load() > Params::hpfOffHz + 0.5f || hp > Params::hpfOffHz + 0.5f;
    const bool lpOn = pLpf->load() < Params::lpfOffHz - 1.0f || lp < Params::lpfOffHz - 1.0f;
    const float q = pFilterQ->load();
    filterOnOutput = pFilterPos->load() > 0.5f;
    if (filterOnOutput)
        outputFilter.set (hp, hpOn, lp, lpOn, q, sr);

    // Delay taps
    for (int i = 0; i < Params::numDelays; ++i)
    {
        auto& t = taps[i];
        auto& p = pTap[i];

        float ms = p.time->load();
        if (p.sync->load() > 0.5f)
        {
            const int div = juce::jlimit (0, Params::numDivisions - 1, (int) p.division->load());
            ms = 60000.0f / juce::jmax (bpm, 20.0f) * Params::divisions[div].beats;
        }
        ms = juce::jlimit (1.0f, Params::maxDelayMs, ms);
        t.line.setDelaySamples (ms * 0.001f * (float) sr);

        t.enabled = p.on->load() > 0.5f;
        if (t.enabled && ! t.active)
        {
            t.line.reset();
            t.line.snapDelay();
            t.active = true;
        }
        t.enable.setTarget (t.enabled ? 1.0f : 0.0f);

        t.line.setFeedback (p.feedback->load() * 0.01f);
        t.line.setPingPong (p.pingPong->load() > 0.5f);
        t.line.setFilter (hp, hpOn, lp, lpOn, q, ! filterOnOutput);

        const float level = p.level->load() * 0.01f;
        const float pan = p.pan->load();
        t.gainL.setTarget (level * (pan > 0.0f ? 1.0f - pan : 1.0f));
        t.gainR.setTarget (level * (pan < 0.0f ? 1.0f + pan : 1.0f));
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
    float* dryL = dryBuffer.getWritePointer (0);
    float* dryR = dryBuffer.getWritePointer (1);
    const float* wetL = wetBuffer.getReadPointer (0);
    const float* wetR = wetBuffer.getReadPointer (1);

    for (int i = start; i < start + num; ++i)
    {
        lfo.advance (modRateHz);
        const float depth = modDepth.next();

        const float xL = wetL[i], xR = wetR[i];
        float sL = xL, sR = xR;        // serial chain signal
        float accL = 0.0f, accR = 0.0f;

        for (int k = 0; k < Params::numDelays; ++k)
        {
            auto& t = taps[k];
            const float e  = t.enable.next();
            const float gl = t.gainL.next();
            const float gr = t.gainR.next();
            if (! t.active) continue;

            float modL = 0.0f, modR = 0.0f;
            if (depth > 1.0e-3f)
            {
                const double off = (double) k / 3.0;
                const auto seed = (uint32_t) (k + 1);
                modL = depth * 0.5f * (1.0f + lfo.value (modShape, off, seed));
                modR = depth * 0.5f * (1.0f + lfo.value (modShape, off + modSpreadCycles, seed));
            }

            const float inL = serial ? sL : xL;
            const float inR = serial ? sR : xR;
            float yL, yR;
            t.line.process (inL, inR, modL, modR, yL, yR);

            accL += yL * e * gl;
            accR += yR * e * gr;

            if (serial)
            {
                // A disabled tap passes the chain straight through.
                sL = inL + (yL - inL) * e;
                sR = inR + (yR - inR) * e;
            }

            if (! t.enabled && e < 1.0e-4f)
                t.active = false;
        }

        if (filterOnOutput)
        {
            accL = outputFilter.process (accL, 0);
            accR = outputFilter.process (accR, 1);
        }

        if (duckOn)
        {
            const float g = ducker.process (detector[(size_t) i]);
            accL *= g;
            accR *= g;
            maxReduction = juce::jmax (maxReduction, ducker.getReductionDb());
        }

        const float dg = dryGain.next(), wg = wetGain.next(), og = outGain.next();
        dryL[i] = (dryL[i] * dg + accL * wg) * og;
        dryR[i] = (dryR[i] * dg + accR * wg) * og;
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

    const bool driveOn = pDriveOn->load() > 0.5f;
    const auto driveType = (sjam::Overdrive::Type) juce::jlimit (0, 2, (int) pDriveType->load());

    float maxReduction = 0.0f;

    for (int offset = 0; offset < total; offset += maxBlock)
    {
        const int len = juce::jmin (maxBlock, total - offset);

        // 1. Dry copy (mono input feeds both sides)
        for (int ch = 0; ch < 2; ++ch)
        {
            if (inCh > 0)
                dryBuffer.copyFrom (ch, 0, mainIn, juce::jmin (ch, inCh - 1), offset, len);
            else
                dryBuffer.clear (ch, 0, len);
        }

        // 2. Ducking detector: dry input or external sidechain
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

        // 3. Wet path input -> pre-overdrive
        wetBuffer.copyFrom (0, 0, dryBuffer, 0, 0, len);
        wetBuffer.copyFrom (1, 0, dryBuffer, 1, 0, len);
        if (driveOn)
            overdrive.process (wetBuffer, len, pDrive->load(), pDriveTone->load(), pDriveOut->load(), driveType);

        // 4. Delays, filters, modulation, ducking, mix (control-rate chunks)
        for (int start = 0; start < len; start += chunkSize)
        {
            updateChunkParameters (bpm);
            processChunk (start, juce::jmin (chunkSize, len - start), maxReduction);
        }

        // 5. Output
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
