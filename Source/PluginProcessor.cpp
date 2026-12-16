#include "PluginProcessor.h"
#include "PluginEditor.h"

//==============================================================================
AlienVocalChainAudioProcessor::AlienVocalChainAudioProcessor()
    : AudioProcessor (BusesProperties()
                          .withInput  ("Input",  juce::AudioChannelSet::stereo(), true)
                          .withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "PARAMS", createLayout())
{
}

//==============================================================================
juce::AudioProcessorValueTreeState::ParameterLayout AlienVocalChainAudioProcessor::createLayout()
{
    juce::AudioProcessorValueTreeState::ParameterLayout layout;

    auto add = [&layout] (const juce::String& id, const juce::String& name,
                          float lo, float hi, float def, float skew, const juce::String& unit)
    {
        layout.add (std::make_unique<juce::AudioParameterFloat> (
            juce::ParameterID { id, 1 }, name,
            juce::NormalisableRange<float> (lo, hi, 0.01f, skew), def,
            juce::AudioParameterFloatAttributes().withLabel (unit)));
    };

    // EQ
    add ("hpf",      "Low Cut",        20.f,  300.f,  80.f, 0.5f, "Hz");
    add ("lowmid",   "Barro (300 Hz)", -12.f,   6.f,  -2.f, 1.0f, "dB");
    add ("presence", "Presencia",       -6.f,   9.f,   2.f, 1.0f, "dB");
    add ("air",      "Aire",             0.f,  12.f,   3.f, 1.0f, "dB");

    // De-esser
    add ("deess_freq",   "De-esser Freq",     4000.f, 10000.f, 7000.f, 1.0f, "Hz");
    add ("deess_thresh", "De-esser Umbral",    -50.f,    -5.f,  -28.f, 1.0f, "dB");
    add ("deess_amount", "De-esser Cantidad",    0.f,     1.f,   0.5f, 1.0f, "");

    // Compresor
    add ("comp_thresh",  "Comp Umbral",   -40.f,    0.f, -18.f, 1.0f, "dB");
    add ("comp_ratio",   "Comp Ratio",      1.f,   20.f,   4.f, 0.5f, ":1");
    add ("comp_attack",  "Comp Ataque",    0.1f,  100.f,  10.f, 0.5f, "ms");
    add ("comp_release", "Comp Release",   10.f, 1000.f, 100.f, 0.5f, "ms");
    add ("comp_makeup",  "Comp Makeup",     0.f,   18.f,   3.f, 1.0f, "dB");

    // Distorsion armonica
    add ("sat_drive", "Saturacion Drive",  0.f, 24.f, 6.f, 1.0f, "dB");
    add ("sat_mix",   "Saturacion Mezcla", 0.f,  1.f, 0.3f, 1.0f, "");

    // Reverb
    add ("rev_size", "Reverb Tamano", 0.f, 1.f, 0.4f, 1.0f, "");
    add ("rev_damp", "Reverb Damp",   0.f, 1.f, 0.5f, 1.0f, "");
    add ("rev_mix",  "Reverb Mezcla", 0.f, 1.f, 0.2f, 1.0f, "");

    // Delay
    add ("dly_time", "Delay Tiempo",   20.f, 1000.f, 250.f, 0.5f, "ms");
    add ("dly_fb",   "Delay Feedback",  0.f,   0.9f,  0.3f, 1.0f, "");
    add ("dly_mix",  "Delay Mezcla",    0.f,    1.f,  0.2f, 1.0f, "");

    // Ducking (la voz seca baja el reverb y el delay)
    add ("duck_amount",  "Ducking Cantidad", 0.f,   1.f,   0.7f, 1.0f, "");
    add ("duck_thresh",  "Ducking Umbral", -50.f,  -5.f, -30.f, 1.0f, "dB");
    add ("duck_release", "Ducking Release", 20.f, 1000.f, 250.f, 0.5f, "ms");

    // Salida
    add ("out_gain", "Volumen", -12.f, 12.f, 0.f, 1.0f, "dB");

    return layout;
}

//==============================================================================
bool AlienVocalChainAudioProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    const auto& out = layouts.getMainOutputChannelSet();
    if (out != juce::AudioChannelSet::mono() && out != juce::AudioChannelSet::stereo())
        return false;

    return out == layouts.getMainInputChannelSet();
}

void AlienVocalChainAudioProcessor::prepareToPlay (double sampleRate, int samplesPerBlock)
{
    sr = sampleRate;

    juce::dsp::ProcessSpec spec { sampleRate,
                                  (juce::uint32) samplesPerBlock,
                                  (juce::uint32) juce::jmax (1, getTotalNumOutputChannels()) };

    hpf.prepare (spec);
    lowMid.prepare (spec);
    presence.prepare (spec);
    air.prepare (spec);
    deessDetect.prepare (spec);
    deessHigh.prepare (spec);
    compressor.prepare (spec);
    reverb.prepare (spec);
    delay.prepare (spec);

    hpf.reset(); lowMid.reset(); presence.reset(); air.reset();
    deessDetect.reset(); deessHigh.reset();
    compressor.reset(); reverb.reset(); delay.reset();

    detectBuf.setSize (2, samplesPerBlock);
    highBuf.setSize   (2, samplesPerBlock);
    revBuf.setSize    (2, samplesPerBlock);

    deessEnv = 0.0f;
    duckEnv  = 0.0f;
    delayLP.fill (0.0f);
}

//==============================================================================
void AlienVocalChainAudioProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
{
    juce::ScopedNoDenormals noDenormals;

    const int numCh = juce::jmin (buffer.getNumChannels(), 2);
    const int n     = buffer.getNumSamples();

    for (int ch = getTotalNumInputChannels(); ch < getTotalNumOutputChannels(); ++ch)
        buffer.clear (ch, 0, n);

    auto dB   = [] (float x) { return juce::Decibels::decibelsToGain (x); };
    auto coef = [this] (float ms) { return std::exp (-1.0f / (0.001f * ms * (float) sr)); };
    const float fs = (float) sr;

    juce::dsp::AudioBlock<float> block (buffer);
    juce::dsp::ProcessContextReplacing<float> ctx (block);

    //----------------------------------------------------------------------
    // 1) EQ: low cut + barro + presencia
    //----------------------------------------------------------------------
    *hpf.state      = *Coeffs::makeHighPass   (sr, param ("hpf"));
    *lowMid.state   = *Coeffs::makePeakFilter (sr, 300.0f,  0.9f, dB (param ("lowmid")));
    *presence.state = *Coeffs::makePeakFilter (sr, 3500.0f, 0.8f, dB (param ("presence")));
    hpf.process (ctx);
    lowMid.process (ctx);
    presence.process (ctx);

    //----------------------------------------------------------------------
    // 2) De-esser: detecta la banda de las "s" y baja solo las altas
    //----------------------------------------------------------------------
    {
        const float freq = param ("deess_freq");
        *deessDetect.state = *Coeffs::makeBandPass (sr, freq, 1.5f);
        *deessHigh.state   = *Coeffs::makeHighPass (sr, freq * 0.8f);

        detectBuf.makeCopyOf (buffer, true);
        highBuf.makeCopyOf   (buffer, true);

        { juce::dsp::AudioBlock<float> b (detectBuf);
          deessDetect.process (juce::dsp::ProcessContextReplacing<float> (b)); }
        { juce::dsp::AudioBlock<float> b (highBuf);
          deessHigh.process (juce::dsp::ProcessContextReplacing<float> (b)); }

        const float thr    = dB (param ("deess_thresh"));
        const float amount = param ("deess_amount");
        const float atk    = coef (1.0f);
        const float rel    = coef (50.0f);

        for (int i = 0; i < n; ++i)
        {
            float det = 0.0f;
            for (int ch = 0; ch < numCh; ++ch)
                det = juce::jmax (det, std::abs (detectBuf.getReadPointer (ch)[i]));

            const float c = det > deessEnv ? atk : rel;
            deessEnv = det + c * (deessEnv - det);

            float g = 1.0f;
            if (deessEnv > thr)
                g = std::pow (thr / deessEnv, amount);

            for (int ch = 0; ch < numCh; ++ch)
                buffer.getWritePointer (ch)[i] -= (1.0f - g) * highBuf.getReadPointer (ch)[i];
        }
    }

    //----------------------------------------------------------------------
    // 3) Compresor
    //----------------------------------------------------------------------
    compressor.setThreshold (param ("comp_thresh"));
    compressor.setRatio     (param ("comp_ratio"));
    compressor.setAttack    (param ("comp_attack"));
    compressor.setRelease   (param ("comp_release"));
    compressor.process (ctx);
    buffer.applyGain (dB (param ("comp_makeup")));

    //----------------------------------------------------------------------
    // 4) Distorsion armonica (saturacion tanh con mezcla)
    //----------------------------------------------------------------------
    {
        const float drive = dB (param ("sat_drive"));
        const float mix   = param ("sat_mix");

        for (int ch = 0; ch < numCh; ++ch)
        {
            auto* d = buffer.getWritePointer (ch);
            for (int i = 0; i < n; ++i)
            {
                const float x   = d[i];
                const float wet = std::tanh (drive * x) / drive;
                d[i] = x + mix * (wet - x);
            }
        }
    }

    //----------------------------------------------------------------------
    // 5) Aire (shelf alto a 12 kHz, despues de la saturacion)
    //----------------------------------------------------------------------
    *air.state = *Coeffs::makeHighShelf (sr, 12000.0f, 0.7f, dB (param ("air")));
    air.process (ctx);

    //----------------------------------------------------------------------
    // 6) Envios: reverb y delay con ducking
    //----------------------------------------------------------------------
    {
        juce::Reverb::Parameters rp;
        rp.roomSize   = param ("rev_size");
        rp.damping    = param ("rev_damp");
        rp.wetLevel   = 1.0f;
        rp.dryLevel   = 0.0f;
        rp.width      = 1.0f;
        rp.freezeMode = 0.0f;
        reverb.setParameters (rp);

        revBuf.makeCopyOf (buffer, true);
        juce::dsp::AudioBlock<float> b (revBuf);
        reverb.process (juce::dsp::ProcessContextReplacing<float> (b));
    }

    const float revMix   = param ("rev_mix");
    const float dlyMix   = param ("dly_mix");
    const float fb       = param ("dly_fb");
    const float duckAmt  = param ("duck_amount");
    const float duckThr  = dB (param ("duck_thresh"));
    const float duckAtk  = coef (5.0f);
    const float duckRel  = coef (param ("duck_release"));
    const float lpCoef   = 1.0f - std::exp (-2.0f * juce::MathConstants<float>::pi * 5000.0f / fs);

    delay.setDelay (juce::jlimit (1.0f, 383999.0f, param ("dly_time") * 0.001f * fs));

    float*       out[2] = { nullptr, nullptr };
    const float* rev[2] = { nullptr, nullptr };
    for (int ch = 0; ch < numCh; ++ch)
    {
        out[ch] = buffer.getWritePointer (ch);
        rev[ch] = revBuf.getReadPointer (ch);
    }

    for (int i = 0; i < n; ++i)
    {
        // el detector del ducking es la voz seca
        float dry = 0.0f;
        for (int ch = 0; ch < numCh; ++ch)
            dry = juce::jmax (dry, std::abs (out[ch][i]));

        const float c = dry > duckEnv ? duckAtk : duckRel;
        duckEnv = dry + c * (duckEnv - dry);

        const float duckGain = 1.0f - duckAmt * juce::jlimit (0.0f, 1.0f, duckEnv / duckThr);

        for (int ch = 0; ch < numCh; ++ch)
        {
            const float in      = out[ch][i];
            const float delayed = delay.popSample (ch);

            delayLP[(size_t) ch] += lpCoef * (delayed - delayLP[(size_t) ch]);   // repeticiones mas oscuras
            delay.pushSample (ch, in + delayLP[(size_t) ch] * fb);

            out[ch][i] = in + duckGain * (revMix * rev[ch][i] + dlyMix * delayed);
        }
    }

    //----------------------------------------------------------------------
    // 7) Volumen de salida + medidor para los ojos
    //----------------------------------------------------------------------
    buffer.applyGain (dB (param ("out_gain")));
    outputLevel.store (buffer.getMagnitude (0, n));
}

//==============================================================================
juce::AudioProcessorEditor* AlienVocalChainAudioProcessor::createEditor()
{
    return new AlienVocalChainAudioProcessorEditor (*this);
}

void AlienVocalChainAudioProcessor::getStateInformation (juce::MemoryBlock& destData)
{
    auto state = apvts.copyState();
    std::unique_ptr<juce::XmlElement> xml (state.createXml());
    copyXmlToBinary (*xml, destData);
}

void AlienVocalChainAudioProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    std::unique_ptr<juce::XmlElement> xml (getXmlFromBinary (data, sizeInBytes));
    if (xml != nullptr && xml->hasTagName (apvts.state.getType()))
        apvts.replaceState (juce::ValueTree::fromXml (*xml));
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new AlienVocalChainAudioProcessor();
}
