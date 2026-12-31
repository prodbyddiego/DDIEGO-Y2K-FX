#include "BatteryDegradation.h"

#include <cmath>

void BatteryDegradation::prepare(double newSampleRate, int channels)
{
    sampleRate = juce::jmax(1.0, newSampleRate);
    grainLengthSamples = juce::jmax(64, juce::roundToInt(static_cast<float>(sampleRate * 0.04)));

    const auto maxDelay = juce::roundToInt(grainLengthSamples * 0.45f
                                           + static_cast<float>(sampleRate * 0.0015)) + 4;
    const auto bufferLength = juce::jmax(128, maxDelay + 2);
    delayBuffers.assign(static_cast<size_t>(juce::jmax(1, channels)),
                        std::vector<float>(static_cast<size_t>(bufferLength), 0.0f));

    writePosition = 0;
    grainPhase = 0.0f;
    instabilityPhaseA = 0.0f;
    instabilityPhaseB = 0.0f;

    mixSmoother.reset(sampleRate, 0.02);
    slowdownSmoother.reset(sampleRate, 0.02);
    instabilitySmoother.reset(sampleRate, 0.02);
    bitCrushSmoother.reset(sampleRate, 0.02);
    mixSmoother.setCurrentAndTargetValue(0.0f);
    slowdownSmoother.setCurrentAndTargetValue(0.0f);
    instabilitySmoother.setCurrentAndTargetValue(0.0f);
    bitCrushSmoother.setCurrentAndTargetValue(0.0f);
}

void BatteryDegradation::process(juce::AudioBuffer<float>& buffer,
                                 bool enabled,
                                 float mix,
                                 float slowdown,
                                 float pitchInstability,
                                 float bitCrush,
                                 bool forceDry)
{
    const auto wetAmount = enabled && !forceDry ? juce::jlimit(0.0f, 1.0f, mix) : 0.0f;
    if (forceDry)
        mixSmoother.setCurrentAndTargetValue(0.0f);
    else
        mixSmoother.setTargetValue(wetAmount);
    slowdownSmoother.setTargetValue(juce::jlimit(0.0f, 1.0f, slowdown));
    instabilitySmoother.setTargetValue(juce::jlimit(0.0f, 1.0f, pitchInstability));
    bitCrushSmoother.setTargetValue(juce::jlimit(0.0f, 1.0f, bitCrush));

    const auto channelsToProcess = juce::jmin(buffer.getNumChannels(),
                                               static_cast<int>(delayBuffers.size()));
    const auto samples = buffer.getNumSamples();

    for (int sample = 0; sample < samples; ++sample)
    {
        const auto currentMix = mixSmoother.getNextValue();
        const auto currentSlowdown = slowdownSmoother.getNextValue();
        const auto currentInstability = instabilitySmoother.getNextValue();
        const auto currentBitCrush = bitCrushSmoother.getNextValue();
        const auto processWet = currentMix > 0.0001f;

        float delaySpan = 0.0f;
        float instabilityDelay = 0.0f;
        float phaseA = 0.0f;
        float phaseB = 0.0f;
        float weightA = 0.0f;
        float weightB = 0.0f;
        float quantisationScale = 1.0f;

        if (processWet)
        {
            const auto speed = 1.0f - 0.45f * currentSlowdown;
            delaySpan = static_cast<float>(grainLengthSamples) * (1.0f - speed);
            const auto wobble = 0.5f + 0.35f * std::sin(instabilityPhaseA)
                                      + 0.15f * std::sin(instabilityPhaseB);
            instabilityDelay = currentInstability
                            * static_cast<float>(sampleRate * 0.0015)
                            * juce::jlimit(0.0f, 1.0f, wobble);
            phaseA = grainPhase;
            phaseB = phaseA + 0.5f;
            if (phaseB >= 1.0f)
                phaseB -= 1.0f;
            weightA = 0.5f - 0.5f * std::cos(juce::MathConstants<float>::twoPi * phaseA);
            weightB = 1.0f - weightA;
            quantisationScale = std::exp2(15.0f - 10.0f * currentBitCrush);
        }

        for (int channel = 0; channel < channelsToProcess; ++channel)
        {
            auto* channelData = buffer.getWritePointer(channel);
            const auto dry = channelData[sample];
            auto& delayBuffer = delayBuffers[static_cast<size_t>(channel)];
            delayBuffer[static_cast<size_t>(writePosition)] = dry;

            if (!processWet)
                continue;

            const auto delayA = delaySpan * phaseA + instabilityDelay;
            const auto delayB = delaySpan * phaseB + instabilityDelay;
            const auto grainA = readDelayedSample(channel, delayA);
            const auto grainB = readDelayedSample(channel, delayB);
            const auto wet = grainA * weightA + grainB * weightB;
            const auto crushed = std::round(wet * quantisationScale) / quantisationScale;
            channelData[sample] = dry + (crushed - dry) * currentMix;
        }

        if (++writePosition >= static_cast<int>(delayBuffers.front().size()))
            writePosition = 0;

        grainPhase += 1.0f / static_cast<float>(grainLengthSamples);
        if (grainPhase >= 1.0f)
            grainPhase -= 1.0f;

        instabilityPhaseA += juce::MathConstants<float>::twoPi * 0.37f
                           / static_cast<float>(sampleRate);
        instabilityPhaseB += juce::MathConstants<float>::twoPi * 0.83f
                           / static_cast<float>(sampleRate);
        if (instabilityPhaseA >= juce::MathConstants<float>::twoPi)
            instabilityPhaseA -= juce::MathConstants<float>::twoPi;
        if (instabilityPhaseB >= juce::MathConstants<float>::twoPi)
            instabilityPhaseB -= juce::MathConstants<float>::twoPi;
    }
}

float BatteryDegradation::readDelayedSample(int channel, float delaySamples) const noexcept
{
    const auto& delayBuffer = delayBuffers[static_cast<size_t>(channel)];
    const auto bufferLength = static_cast<int>(delayBuffer.size());
    auto readPosition = static_cast<float>(writePosition) - delaySamples;
    if (readPosition < 0.0f)
        readPosition += static_cast<float>(bufferLength);

    const auto indexA = static_cast<int>(readPosition);
    const auto indexB = indexA + 1 == bufferLength ? 0 : indexA + 1;
    const auto fraction = readPosition - static_cast<float>(indexA);
    const auto sampleA = delayBuffer[static_cast<size_t>(indexA)];
    const auto sampleB = delayBuffer[static_cast<size_t>(indexB)];
    return sampleA + (sampleB - sampleA) * fraction;
}
