#pragma once

#include <juce_gui_basics/juce_gui_basics.h>
#include "PluginProcessor.h"
#include <array>
#include <memory>

class GE7LookAndFeel : public juce::LookAndFeel_V4
{
public:
    static constexpr int kThumbRadius = 12;

    int getSliderThumbRadius (juce::Slider&) override { return kThumbRadius; }

    void drawLinearSlider (juce::Graphics& g,
                           int x, int y, int width, int height,
                           float sliderPos,
                           float minSliderPos,
                           float maxSliderPos,
                           const juce::Slider::SliderStyle style,
                           juce::Slider& slider) override;
};

class BarloGE7ProAudioProcessorEditor : public juce::AudioProcessorEditor,
                                        private juce::Timer
{
public:
    explicit BarloGE7ProAudioProcessorEditor (BarloGE7ProAudioProcessor&);
    ~BarloGE7ProAudioProcessorEditor() override;

    void paint (juce::Graphics&) override;
    void resized() override;
    void mouseDown (const juce::MouseEvent& e) override;

private:
    void timerCallback() override;
    void configureFader (juce::Slider& slider, juce::Colour capLineColour);
    void resetAllBandsFlat();

    BarloGE7ProAudioProcessor& audioProcessor;
    GE7LookAndFeel lnf;

    std::array<juce::Slider, BarloGE7ProAudioProcessor::kNumBands> bandSliders;
    juce::Slider shelfLowSlider;
    juce::Slider shelfHighSlider;
    juce::Slider levelSlider;

    std::array<std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment>,
               BarloGE7ProAudioProcessor::kNumBands> bandAttachments;
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> shelfLowAttachment;
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> shelfHighAttachment;
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> levelAttachment;

    juce::TextButton modeButton { "PRO 18V" };
    juce::TextButton flatButton { "FLAT" };

    juce::Rectangle<int> stompPadBounds;
    bool ledActive = true;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (BarloGE7ProAudioProcessorEditor)
};
