#include "PluginProcessor.h"
#include "PluginEditor.h"

EasyDrawAudioProcessor::EasyDrawAudioProcessor()
    : AudioProcessor (BusesProperties().withInput ("Input", juce::AudioChannelSet::stereo(), true)
                                      .withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      parameters (*this, nullptr, "PARAMETERS", createParameterLayout()) {}

EasyDrawAudioProcessor::APVTS::ParameterLayout EasyDrawAudioProcessor::createParameterLayout()
{
    APVTS::ParameterLayout p;
    p.add (std::make_unique<juce::AudioParameterChoice>("effect", "Effect",
        juce::StringArray { "Throw", "Reverse", "Stutter", "Tape", "Demon", "Doubler", "Phone", "Delay" }, 0));
    p.add (std::make_unique<juce::AudioParameterFloat>("mix", "Mix", juce::NormalisableRange<float>(0, 1, 0.001f), 1));
    p.add (std::make_unique<juce::AudioParameterFloat>("amount", "Amount", juce::NormalisableRange<float>(0, 1, 0.001f), 0.65f));
    p.add (std::make_unique<juce::AudioParameterFloat>("time", "Time", juce::NormalisableRange<float>(0.02f, 1.0f, 0.001f, 0.5f), 0.25f));
    p.add (std::make_unique<juce::AudioParameterFloat>("pitch", "Pitch", juce::NormalisableRange<float>(-12.0f, 12.0f, 0.01f), 0));
    p.add (std::make_unique<juce::AudioParameterFloat>("feedback", "Feedback", juce::NormalisableRange<float>(0, 0.9f, 0.001f), 0.35f));
    return p;
}

void EasyDrawAudioProcessor::prepareToPlay (double sr, int block)
{
    currentSampleRate = juce::jmax (1.0, sr);
    const int delayCapacity = juce::jmax (block * 4, (int) std::ceil (currentSampleRate * 2.5));
    delayBuffer.setSize (2, delayCapacity);
    delayBuffer.clear();

    const int reverseCapacity = juce::jmax (block * 8, (int) std::ceil (currentSampleRate * 2.5));
    reverseBuffer.setSize (2, reverseCapacity);
    reverseBuffer.clear();

    // A dedicated, preallocated buffer keeps the pitch shifter out of the host's audio-thread allocator.
    pitchBuffer.setSize (2, juce::jmax (block * 4, (int) std::ceil (currentSampleRate * 0.36)));
    pitchBuffer.clear();

    delayWrite = reverseWrite = stutterCounter = pitchWrite = 0;
    segmentPosition = 0;
    activeSegmentLength = 64;
    segmentStartWrite = 0;
    lastCapturedSegmentLength = playbackSegmentLength = 0;
    lowState[0] = lowState[1] = 0.0f;
    highState[0] = highState[1] = 0.0f;
    lfoPhase = pitchPhase = 0.0;
    mixSmooth.reset (currentSampleRate, 0.025);
    amountSmooth.reset (currentSampleRate, 0.035);
    timeSmooth.reset (currentSampleRate, 0.050);
    pitchSmooth.reset (currentSampleRate, 0.060);
    feedbackSmooth.reset (currentSampleRate, 0.035);
    mixSmooth.setCurrentAndTargetValue (parameters.getRawParameterValue ("mix")->load());
    amountSmooth.setCurrentAndTargetValue (parameters.getRawParameterValue ("amount")->load());
    timeSmooth.setCurrentAndTargetValue (parameters.getRawParameterValue ("time")->load());
    pitchSmooth.setCurrentAndTargetValue (parameters.getRawParameterValue ("pitch")->load());
    feedbackSmooth.setCurrentAndTargetValue (parameters.getRawParameterValue ("feedback")->load());
    for (auto& sample : waveformHistory) sample.store (0.0f, std::memory_order_relaxed);
    waveformWriteIndex.store (0, std::memory_order_relaxed);
}

void EasyDrawAudioProcessor::releaseResources() {}

void EasyDrawAudioProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
{
    juce::ScopedNoDenormals noDenormals;
    const int channels = juce::jmin (2, buffer.getNumChannels());
    const int numSamples = buffer.getNumSamples();
    if (channels == 0 || delayBuffer.getNumSamples() < 2
        || reverseBuffer.getNumSamples() < 128 || pitchBuffer.getNumSamples() < 128)
        return;

    const int effect = juce::jlimit (0, 7, (int) parameters.getRawParameterValue ("effect")->load());
    mixSmooth.setTargetValue (juce::jlimit (0.0f, 1.0f, parameters.getRawParameterValue ("mix")->load()));
    amountSmooth.setTargetValue (juce::jlimit (0.0f, 1.0f, parameters.getRawParameterValue ("amount")->load()));
    timeSmooth.setTargetValue (juce::jlimit (0.02f, 1.0f, parameters.getRawParameterValue ("time")->load()));
    pitchSmooth.setTargetValue (juce::jlimit (-12.0f, 12.0f, parameters.getRawParameterValue ("pitch")->load()));
    feedbackSmooth.setTargetValue (juce::jlimit (0.0f, 0.9f, parameters.getRawParameterValue ("feedback")->load()));

    const int delaySize = delayBuffer.getNumSamples();
    const int reverseSize = reverseBuffer.getNumSamples();
    const int pitchSize = pitchBuffer.getNumSamples();
    const float twoPi = juce::MathConstants<float>::twoPi;
    const float sampleRate = (float) currentSampleRate;
    const float minPitchDelay = juce::jlimit (4.0f, (float) pitchSize - 8.0f, sampleRate * 0.01f);
    const float maxPitchDelay = juce::jlimit (minPitchDelay + 8.0f, (float) pitchSize - 4.0f, sampleRate * 0.30f);
    const float pitchDelayRange = juce::jmax (8.0f, maxPitchDelay - minPitchDelay);

    auto readInterpolated = [] (const float* data, int size, int writePosition, float delay) -> float
    {
        float position = (float) writePosition - delay;
        while (position < 0.0f)
            position += (float) size;
        while (position >= (float) size)
            position -= (float) size;
        const int indexA = (int) position;
        const int indexB = (indexA + 1) % size;
        const float fraction = position - (float) indexA;
        return data[indexA] + (data[indexB] - data[indexA]) * fraction;
    };

    float blockPeak = 0.0f;
    for (int i = 0; i < numSamples; ++i)
    {
        const float mix = mixSmooth.getNextValue();
        const float amount = amountSmooth.getNextValue();
        const float time = timeSmooth.getNextValue();
        const float pitch = pitchSmooth.getNextValue();
        const float feedback = feedbackSmooth.getNextValue();
        const int delaySamples = juce::jlimit (1, delaySize - 1, (int) (time * sampleRate));
        const int requestedSegmentLength = juce::jlimit (64, reverseSize / 2 - 1, (int) (time * sampleRate));
        const float pitchRatio = std::pow (2.0f, pitch / 12.0f);
        const bool pitchEnabled = std::abs (pitch) > 0.025f;
        const float pitchPhaseIncrement = pitchEnabled ? std::abs (pitchRatio - 1.0f) / pitchDelayRange : 0.0f;
        const float phoneLowCutoff = 1800.0f + amount * 1700.0f;
        const float phoneHighCutoff = 140.0f + amount * 220.0f;
        const float phoneLowAlpha = 1.0f - std::exp (-twoPi * phoneLowCutoff / sampleRate);
        const float phoneHighAlpha = 1.0f - std::exp (-twoPi * phoneHighCutoff / sampleRate);
        const float tapeDrive = 1.0f + amount * 12.0f;
        const float demonDrive = 1.0f + amount * 28.0f;
        if (segmentPosition == 0)
        {
            activeSegmentLength = requestedSegmentLength;
            segmentStartWrite = reverseWrite;
            playbackSegmentLength = lastCapturedSegmentLength;
        }

        const int playbackPosition = playbackSegmentLength > 0
            ? segmentPosition % playbackSegmentLength : 0;
        const int reverseRead = (segmentStartWrite + reverseSize - 1 - playbackPosition + reverseSize) % reverseSize;
        const int stutterRead = (segmentStartWrite + reverseSize - playbackSegmentLength
                                  + playbackPosition + reverseSize) % reverseSize;

        const float lfo = 0.5f + 0.5f * std::sin ((float) lfoPhase);
        const int doublerDelayBase = juce::jlimit (1, delaySize - 1,
            (int) ((0.012f + 0.018f * lfo) * sampleRate));
        const int wowDelay = juce::jlimit (1, delaySize - 1,
            (int) ((0.006f + 0.004f * lfo) * sampleRate));
        const int delayRead = (delayWrite + delaySize - delaySamples) % delaySize;
        const int wowRead = (delayWrite + delaySize - wowDelay) % delaySize;

        for (int ch = 0; ch < channels; ++ch)
        {
            const float dry = buffer.getSample (ch, i);
            blockPeak = juce::jmax (blockPeak, std::abs (dry));
            float* d = delayBuffer.getWritePointer (ch);
            float* r = reverseBuffer.getWritePointer (ch);
            float* p = pitchBuffer.getWritePointer (ch);
            const float delayed = d[delayRead];
            float wet = dry;
            float delayInput = dry;

            switch (effect)
            {
                case 0: // THROW: echo send with a stronger first repeat and controllable feedback.
                    wet = dry + delayed * (0.35f + amount * 0.9f);
                    delayInput = dry + delayed * feedback;
                    break;

                case 1: // REVERSE: play the last complete captured segment backwards.
                    wet = playbackSegmentLength > 0
                        ? dry * (1.0f - amount) + r[reverseRead] * amount : dry;
                    break;

                case 2: // STUTTER: repeat the last complete segment; length changes only at boundaries.
                    wet = playbackSegmentLength > 0
                        ? dry * (1.0f - amount) + r[stutterRead] * amount : dry;
                    break;

                case 3: // TAPE: soft tape saturation plus a subtle modulated playback component.
                {
                    const float saturated = std::tanh (dry * tapeDrive) / std::tanh (tapeDrive);
                    const float wow = d[wowRead];
                    wet = saturated * (1.0f - 0.12f * amount) + wow * (0.12f * amount);
                    break;
                }

                case 4: // DEMON: asymmetric-free hard saturation; pitch is applied globally below.
                    wet = std::tanh (dry * demonDrive);
                    break;

                case 5: // DOUBLER: modulated short delay with a small L/R timing offset.
                {
                    const int channelOffset = ch == 1 ? (int) (0.007f * sampleRate) : 0;
                    const int doublerDelay = juce::jlimit (1, delaySize - 1,
                        doublerDelayBase + channelOffset);
                    const int doublerRead = (delayWrite + delaySize - doublerDelay) % delaySize;
                    wet = dry + d[doublerRead] * amount * 0.65f;
                    break;
                }

                case 6: // PHONE: high-pass / low-pass band limiting, with Amount controlling bandwidth.
                {
                    lowState[ch] += phoneLowAlpha * (dry - lowState[ch]);
                    highState[ch] += phoneHighAlpha * (dry - highState[ch]);
                    wet = lowState[ch] - highState[ch];
                    break;
                }

                case 7: // DELAY: conventional echo with independent wet level and feedback.
                    wet = dry * (1.0f - amount) + delayed * amount;
                    delayInput = dry + delayed * feedback;
                    break;

                default:
                    break;
            }

            // Write before the next sample; pitch taps always read at least 10 ms behind.
            d[delayWrite] = delayInput;
            r[reverseWrite] = dry;
            p[pitchWrite] = wet;

            if (pitchEnabled)
            {
                const float phaseA = (float) pitchPhase;
                float phaseB = phaseA + 0.5f;
                if (phaseB >= 1.0f)
                    phaseB -= 1.0f;

                const float weightA = 0.5f - 0.5f * std::cos (twoPi * phaseA);
                const float weightB = 1.0f - weightA;
                const auto getDelay = [&] (float phase)
                {
                    return pitchRatio >= 1.0f
                        ? maxPitchDelay - phase * pitchDelayRange
                        : minPitchDelay + phase * pitchDelayRange;
                };

                const float shiftedA = readInterpolated (p, pitchSize, pitchWrite, getDelay (phaseA));
                const float shiftedB = readInterpolated (p, pitchSize, pitchWrite, getDelay (phaseB));
                wet = shiftedA * weightA + shiftedB * weightB;
            }

            buffer.setSample (ch, i, dry * (1.0f - mix) + wet * mix);
        }

        delayWrite = (delayWrite + 1) % delaySize;
        reverseWrite = (reverseWrite + 1) % reverseSize;
        pitchWrite = (pitchWrite + 1) % pitchSize;
        ++stutterCounter;

        lfoPhase += twoPi * 0.31 / currentSampleRate;
        if (lfoPhase >= twoPi)
            lfoPhase -= twoPi;

        pitchPhase += pitchPhaseIncrement;
        if (pitchPhase >= 1.0)
            pitchPhase -= std::floor (pitchPhase);

        if (++segmentPosition >= activeSegmentLength)
        {
            lastCapturedSegmentLength = activeSegmentLength;
            segmentPosition = 0;
        }
    }

    for (int ch = channels; ch < buffer.getNumChannels(); ++ch)
        buffer.clear (ch, 0, numSamples);

    const int historyIndex = waveformWriteIndex.load (std::memory_order_relaxed);
    waveformHistory[(size_t) historyIndex].store (blockPeak, std::memory_order_relaxed);
    waveformWriteIndex.store ((historyIndex + 1) & 127, std::memory_order_relaxed);
}

juce::AudioProcessorEditor* EasyDrawAudioProcessor::createEditor()
{
    return new EasyDrawAudioProcessorEditor (*this);
}

void EasyDrawAudioProcessor::getStateInformation (juce::MemoryBlock& dest)
{
    auto state = parameters.copyState();
    std::unique_ptr<juce::XmlElement> xml (state.createXml());
    copyXmlToBinary (*xml, dest);
}

void EasyDrawAudioProcessor::setStateInformation (const void* data, int size)
{
    std::unique_ptr<juce::XmlElement> xml (getXmlFromBinary (data, size));
    if (xml && xml->hasTagName (parameters.state.getType()))
        parameters.replaceState (juce::ValueTree::fromXml (*xml));
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new EasyDrawAudioProcessor();
}
