#pragma once

#include "PluginProcessor.h"

//==============================================================================
// Perillas verdes neon sobre fondo oscuro
class AlienLookAndFeel : public juce::LookAndFeel_V4
{
public:
    void drawRotarySlider (juce::Graphics& g, int x, int y, int w, int h, float pos,
                           float startAngle, float endAngle, juce::Slider&) override
    {
        auto bounds = juce::Rectangle<float> ((float) x, (float) y, (float) w, (float) h).reduced (4.0f);
        const float r = juce::jmin (bounds.getWidth(), bounds.getHeight()) * 0.5f;
        const auto  c = bounds.getCentre();
        const float angle = startAngle + pos * (endAngle - startAngle);

        g.setColour (juce::Colour (0xff0b1a12));
        g.fillEllipse (c.x - r, c.y - r, 2.0f * r, 2.0f * r);

        juce::Path track;
        track.addCentredArc (c.x, c.y, r - 4.0f, r - 4.0f, 0.0f, startAngle, endAngle, true);
        g.setColour (juce::Colour (0x5539ff88));
        g.strokePath (track, juce::PathStrokeType (3.0f));

        juce::Path value;
        value.addCentredArc (c.x, c.y, r - 4.0f, r - 4.0f, 0.0f, startAngle, angle, true);
        g.setColour (juce::Colour (0xffb6ff3c));
        g.strokePath (value, juce::PathStrokeType (3.0f, juce::PathStrokeType::curved,
                                                   juce::PathStrokeType::rounded));

        juce::Path pointer;
        pointer.addRoundedRectangle (-1.5f, -r + 8.0f, 3.0f, r * 0.4f, 1.0f);
        g.setColour (juce::Colours::white);
        g.fillPath (pointer, juce::AffineTransform::rotation (angle).translated (c));
    }
};

//==============================================================================
class AlienVocalChainAudioProcessorEditor : public juce::AudioProcessorEditor,
                                            private juce::Timer
{
public:
    explicit AlienVocalChainAudioProcessorEditor (AlienVocalChainAudioProcessor&);
    ~AlienVocalChainAudioProcessorEditor() override;

    void paint (juce::Graphics&) override;
    void resized() override;

private:
    struct Knob
    {
        juce::Slider slider { juce::Slider::RotaryHorizontalVerticalDrag, juce::Slider::NoTextBox };
        juce::Label  label;
        std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> attachment;
        int cx = 0, top = 0;   // posicion en el espacio de diseno (900 x 760)
    };

    void timerCallback() override;
    void addKnob (const juce::String& paramId, const juce::String& text, int cx, int top, bool lightText);
    void drawEye (juce::Graphics&, float x0, float x1, float yc, bool left) const;
    static juce::Path makeHead();
    static void drawTitle (juce::Graphics&, const juce::String&, float cx, float y,
                           juce::Colour colour, float size = 12.0f);

    AlienVocalChainAudioProcessor& proc;
    AlienLookAndFeel lnf;
    std::vector<std::unique_ptr<Knob>> knobs;
    float glow = 0.0f;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (AlienVocalChainAudioProcessorEditor)
};
