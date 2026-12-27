#pragma once
#include <JuceHeader.h>
#include "PluginProcessor.h"
class EasyDrawAudioProcessorEditor : public juce::AudioProcessorEditor, private juce::Timer
{
public:
    explicit EasyDrawAudioProcessorEditor(EasyDrawAudioProcessor&);
    ~EasyDrawAudioProcessorEditor() override = default;
    void paint(juce::Graphics&) override;
    void resized() override;
    void timerCallback() override;
private:
    EasyDrawAudioProcessor& processor;
    juce::ComboBox effectBox;
    juce::Slider mix, amount, time, pitch, feedback;
    juce::Label title, subtitle;
    using ChoiceAttachment = juce::AudioProcessorValueTreeState::ComboBoxAttachment;
    using SliderAttachment = juce::AudioProcessorValueTreeState::SliderAttachment;
    std::unique_ptr<ChoiceAttachment> effectAttachment;
    std::unique_ptr<SliderAttachment> mixAttachment, amountAttachment, timeAttachment, pitchAttachment, feedbackAttachment;
    void styleSlider(juce::Slider&, const juce::String&);
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(EasyDrawAudioProcessorEditor)
};
