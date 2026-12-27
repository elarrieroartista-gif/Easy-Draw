#pragma once
#include <JuceHeader.h>
#include <array>
#include <atomic>

class EasyDrawAudioProcessor : public juce::AudioProcessor
{
public:
    EasyDrawAudioProcessor();
    ~EasyDrawAudioProcessor() override = default;
    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }
    const juce::String getName() const override { return JucePlugin_Name; }
    bool acceptsMidi() const override { return false; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 25.0; }
    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram (int) override {}
    const juce::String getProgramName (int) override { return {}; }
    void changeProgramName (int, const juce::String&) override {}
    void getStateInformation (juce::MemoryBlock&) override;
    void setStateInformation (const void*, int) override;
    using APVTS = juce::AudioProcessorValueTreeState;
    APVTS parameters;
    static APVTS::ParameterLayout createParameterLayout();
private:
    double currentSampleRate = 44100.0;
    juce::AudioBuffer<float> delayBuffer, reverseBuffer, pitchBuffer;
    int delayWrite = 0, reverseWrite = 0, stutterCounter = 0;
    int segmentPosition = 0, activeSegmentLength = 64, segmentStartWrite = 0;
    int lastCapturedSegmentLength = 0, playbackSegmentLength = 0;
    int pitchWrite = 0;
    float lowState[2] { 0.0f, 0.0f };
    float highState[2] { 0.0f, 0.0f };
    double lfoPhase = 0.0, pitchPhase = 0.0;
    juce::SmoothedValue<float, juce::ValueSmoothingTypes::Linear> mixSmooth, amountSmooth, timeSmooth, pitchSmooth, feedbackSmooth;
    std::array<std::atomic<float>, 128> waveformHistory {};
    std::atomic<int> waveformWriteIndex { 0 };
public:
    float getWaveformSample (int index) const noexcept { return waveformHistory[(size_t) juce::jlimit (0, 127, index)].load (std::memory_order_relaxed); }
    int getWaveformWriteIndex() const noexcept { return waveformWriteIndex.load (std::memory_order_relaxed); }
private:
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (EasyDrawAudioProcessor)
};
