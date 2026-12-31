#pragma once

#include <JuceHeader.h>

#include <vector>

class BatteryDegradation
{
public:
    BatteryDegradation() = default;
    void prepare(double sampleRate, int channels);
    void process(juce::AudioBuffer<float>& buffer,
                 bool enabled,
                 float mix,
                 float slowdown,
                 float pitchInstability,
                 float bitCrush,
                 bool forceDry);

private:
    using SmoothedFloat = juce::SmoothedValue<float, juce::ValueSmoothingTypes::Linear>;

    float readDelayedSample(int channel, float delaySamples) const noexcept;

    double sampleRate = 44100.0;
    int grainLengthSamples = 1764;
    int writePosition = 0;
    std::vector<std::vector<float>> delayBuffers;
    float grainPhase = 0.0f;
    float instabilityPhaseA = 0.0f;
    float instabilityPhaseB = 0.0f;

    SmoothedFloat mixSmoother;
    SmoothedFloat slowdownSmoother;
    SmoothedFloat instabilitySmoother;
    SmoothedFloat bitCrushSmoother;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(BatteryDegradation)
};
