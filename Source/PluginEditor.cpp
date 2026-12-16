#include "PluginEditor.h"

using APVTS = juce::AudioProcessorValueTreeState;

//==============================================================================
AlienVocalChainAudioProcessorEditor::AlienVocalChainAudioProcessorEditor (AlienVocalChainAudioProcessor& p)
    : AudioProcessorEditor (&p), proc (p)
{
    // Frente: EQ
    addKnob ("hpf",      "Low Cut",   330, 112, false);
    addKnob ("lowmid",   "Barro",     410, 112, false);
    addKnob ("presence", "Presencia", 490, 112, false);
    addKnob ("air",      "Aire",      570, 112, false);

    // Ojo izquierdo: compresor
    addKnob ("comp_thresh",  "Umbral",  130, 258, true);
    addKnob ("comp_ratio",   "Ratio",   196, 258, true);
    addKnob ("comp_attack",  "Ataque",  262, 258, true);
    addKnob ("comp_release", "Release", 328, 258, true);
    addKnob ("comp_makeup",  "Makeup",  394, 258, true);

    // Ojo derecho: de-esser + saturacion
    addKnob ("deess_freq",   "Freq",     506, 258, true);
    addKnob ("deess_thresh", "Umbral",   572, 258, true);
    addKnob ("deess_amount", "Cantidad", 638, 258, true);
    addKnob ("sat_drive",    "Drive",    704, 258, true);
    addKnob ("sat_mix",      "Mezcla",   770, 258, true);

    // Mejillas: reverb + delay
    addKnob ("rev_size", "Tamano",   265, 376, false);
    addKnob ("rev_damp", "Damp",     339, 376, false);
    addKnob ("rev_mix",  "Mezcla",   413, 376, false);
    addKnob ("dly_time", "Tiempo",   487, 376, false);
    addKnob ("dly_fb",   "Feedback", 561, 376, false);
    addKnob ("dly_mix",  "Mezcla",   635, 376, false);

    // Boca: ducking + volumen
    addKnob ("duck_amount",  "Cantidad", 336, 494, true);
    addKnob ("duck_thresh",  "Umbral",   412, 494, true);
    addKnob ("duck_release", "Release",  488, 494, true);
    addKnob ("out_gain",     "Volumen",  564, 494, true);

    setResizable (true, true);
    setResizeLimits (450, 380, 1350, 1140);
    getConstrainer()->setFixedAspectRatio (900.0 / 760.0);
    setSize (900, 760);

    startTimerHz (30);
}

AlienVocalChainAudioProcessorEditor::~AlienVocalChainAudioProcessorEditor()
{
    stopTimer();
    for (auto& k : knobs)
        k->slider.setLookAndFeel (nullptr);
}

//==============================================================================
void AlienVocalChainAudioProcessorEditor::addKnob (const juce::String& paramId, const juce::String& text,
                                                   int cx, int top, bool lightText)
{
    auto k = std::make_unique<Knob>();
    k->cx = cx;
    k->top = top;

    k->slider.setLookAndFeel (&lnf);
    k->slider.setRotaryParameters (juce::MathConstants<float>::pi * 1.2f,
                                   juce::MathConstants<float>::pi * 2.8f, true);
    k->slider.setPopupDisplayEnabled (true, true, this);
    addAndMakeVisible (k->slider);

    k->label.setText (text, juce::dontSendNotification);
    k->label.setJustificationType (juce::Justification::centred);
    k->label.setColour (juce::Label::textColourId,
                        lightText ? juce::Colour (0xffd8ffe6) : juce::Colour (0xff06210f));
    k->label.setInterceptsMouseClicks (false, false);
    addAndMakeVisible (k->label);

    k->attachment = std::make_unique<APVTS::SliderAttachment> (proc.apvts, paramId, k->slider);
    knobs.push_back (std::move (k));
}

//==============================================================================
juce::Path AlienVocalChainAudioProcessorEditor::makeHead()
{
    const float cx = 450.0f;
    juce::Path head;
    head.startNewSubPath (cx, 20.0f);
    head.cubicTo (cx + 520.0f, 20.0f, cx + 470.0f, 420.0f, cx + 120.0f, 735.0f);
    head.cubicTo (cx +  60.0f, 760.0f, cx -  60.0f, 760.0f, cx - 120.0f, 735.0f);
    head.cubicTo (cx - 470.0f, 420.0f, cx - 520.0f,  20.0f, cx,          20.0f);
    head.closeSubPath();
    return head;
}

void AlienVocalChainAudioProcessorEditor::drawTitle (juce::Graphics& g, const juce::String& text,
                                                     float cx, float y, juce::Colour colour, float size)
{
    g.setColour (colour);
    g.setFont (juce::Font (juce::FontOptions (size, juce::Font::bold)));
    g.drawText (text, juce::Rectangle<float> (cx - 120.0f, y, 240.0f, size + 6.0f),
                juce::Justification::centred, false);
}

void AlienVocalChainAudioProcessorEditor::drawEye (juce::Graphics& g, float x0, float x1,
                                                   float yc, bool left) const
{
    const float outerY = yc + 28.0f;
    const float innerY = yc - 14.0f;
    const float yL = left ? outerY : innerY;   // altura en x0
    const float yR = left ? innerY : outerY;   // altura en x1
    const float mx = (x0 + x1) * 0.5f;
    const float my = (yL + yR) * 0.5f;

    juce::Path eye;
    eye.startNewSubPath (x0, yL);
    eye.quadraticTo (mx, my - 110.0f, x1, yR);
    eye.quadraticTo (mx, my + 110.0f, x0, yL);
    eye.closeSubPath();

    g.setColour (juce::Colour (0xff050806));
    g.fillPath (eye);

    juce::ColourGradient halo (juce::Colour (0xff39ff88).withAlpha (0.10f + 0.45f * glow), mx, my,
                               juce::Colours::transparentBlack, x0, my, true);
    g.setGradientFill (halo);
    g.fillPath (eye);

    g.setColour (juce::Colour (0xff0f4d2a));
    g.strokePath (eye, juce::PathStrokeType (3.0f));
}

//==============================================================================
void AlienVocalChainAudioProcessorEditor::paint (juce::Graphics& g)
{
    g.fillAll (juce::Colour (0xff070a12));

    const float s = (float) getWidth() / 900.0f;
    g.addTransform (juce::AffineTransform::scale (s));

    // estrellas
    juce::Random rnd (7);
    g.setColour (juce::Colours::white.withAlpha (0.35f));
    for (int i = 0; i < 70; ++i)
        g.fillRect (rnd.nextFloat() * 900.0f, rnd.nextFloat() * 760.0f, 2.0f, 2.0f);

    // cabeza
    const auto head = makeHead();
    g.setGradientFill (juce::ColourGradient (juce::Colour (0xff9bf59a), 450.0f, 120.0f,
                                             juce::Colour (0xff2c9a58), 450.0f, 760.0f, false));
    g.fillPath (head);
    g.setColour (juce::Colour (0xff0f4d2a));
    g.strokePath (head, juce::PathStrokeType (5.0f));

    // ojos y boca
    drawEye (g,  90.0f, 435.0f, 290.0f, true);
    drawEye (g, 465.0f, 810.0f, 290.0f, false);

    g.setColour (juce::Colour (0xff0b1a12));
    g.fillRoundedRectangle (275.0f, 482.0f, 350.0f, 102.0f, 50.0f);

    // titulos de cada zona
    const auto dark = juce::Colour (0xff06210f);
    drawTitle (g, "EQ",         450.0f,  92.0f, dark);
    drawTitle (g, "COMPRESOR",  262.0f, 222.0f, dark);
    drawTitle (g, "DE-ESSER",   572.0f, 222.0f, dark);
    drawTitle (g, "SATURACION", 737.0f, 222.0f, dark);
    drawTitle (g, "REVERB",     339.0f, 358.0f, dark);
    drawTitle (g, "DELAY",      561.0f, 358.0f, dark);
    drawTitle (g, "DUCKING",    412.0f, 462.0f, dark);
    drawTitle (g, "SALIDA",     564.0f, 462.0f, dark);

    // barbilla
    drawTitle (g, "ALIEN VOCAL CHAIN", 450.0f, 625.0f, dark, 18.0f);
    drawTitle (g, "rap edition",       450.0f, 652.0f, dark, 12.0f);
}

void AlienVocalChainAudioProcessorEditor::resized()
{
    const float s = (float) getWidth() / 900.0f;

    for (auto& k : knobs)
    {
        k->slider.setBounds (juce::Rectangle<float> ((k->cx - 32) * s, (float) k->top * s,
                                                     64.0f * s, 62.0f * s).toNearestInt());
        k->label.setBounds (juce::Rectangle<float> ((k->cx - 36) * s, (float) (k->top + 62) * s,
                                                    72.0f * s, 16.0f * s).toNearestInt());
        k->label.setFont (juce::Font (juce::FontOptions (11.0f * s)));
    }
}

void AlienVocalChainAudioProcessorEditor::timerCallback()
{
    const float lvl = juce::jlimit (0.0f, 1.0f, proc.outputLevel.load() * 1.5f);
    glow = lvl > glow ? lvl : glow * 0.88f + lvl * 0.12f;
    repaint();
}
