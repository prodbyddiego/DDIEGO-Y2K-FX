#pragma once

#include <JuceHeader.h>

#include <array>
#include <vector>

class EffectSuite
{
public:
    EffectSuite() = default;

    struct Controls
    {
        bool eqEnabled = false;
        int eqProfile = 0;

        bool looperEnabled = false;
        float looperMix = 0.0f;
        float looperLength = 0.0f;
        bool looperReverse = false;
        bool looperHalfSpeed = false;

        bool roomEnabled = false;
        float roomMix = 0.0f;
        float roomTone = 0.0f;
        float roomReverb = 0.0f;
        float roomDistance = 0.0f;

        bool headphonesEnabled = false;
        float headphonesMix = 0.0f;
        float headphonesBandLimit = 0.0f;
        float headphonesSaturation = 0.0f;
        float headphonesWidth = 0.5f;

        bool baseEnabled = false;
        float baseMix = 0.0f;
        float baseReverb = 0.0f;
        float baseDelay = 0.0f;
        float baseChorus = 0.0f;
        float baseFilter = 0.5f;
        float baseVolume = 0.5f;
    };

    struct Transport
    {
        double bpm = 120.0;
        double ppqPosition = 0.0;
        int numerator = 4;
        int denominator = 4;
        bool playing = false;
        bool hasBpm = false;
        bool hasPpqPosition = false;
    };

    void prepare(double sampleRate, int channels);
    void process(juce::AudioBuffer<float>&, const Controls&, const Transport&, bool forceDry);

private:
    using SmoothedFloat = juce::SmoothedValue<float, juce::ValueSmoothingTypes::Linear>;

    struct ReverbNetwork
    {
        void prepare(double sampleRate);
        float processSample(int channel, float input, float feedback, float damping) noexcept;
        void advance() noexcept;

        std::array<std::array<std::vector<float>, 2>, 4> buffers;
        std::array<int, 4> positions {};
        std::array<std::array<float, 2>, 4> dampedSamples {};
    };

    void processEq(juce::AudioBuffer<float>&, int profile);
    void processLooper(juce::AudioBuffer<float>&, const Controls&, const Transport&);
    void processRoom(juce::AudioBuffer<float>&, const Controls&);
    void processHeadphones(juce::AudioBuffer<float>&, const Controls&);
    void processBase(juce::AudioBuffer<float>&, const Controls&);
    float readLoopSample(int channel, float position) const noexcept;
    float smootherValue(SmoothedFloat& smoother) noexcept;

    double sampleRate = 44100.0;
    int channels = 2;
    int loopLengthSamples = 0;
    int loopWritePosition = 0;
    double loopReadPosition = 0.0;
    double scheduledCaptureSamples = 0.0;
    bool loopCaptureScheduled = false;
    bool loopCapturing = false;
    bool loopReady = false;
    int lastLoopLengthChoice = -1;
    std::vector<std::vector<float>> loopBuffers;
    std::vector<std::vector<float>> baseDelayBuffers;
    std::vector<std::vector<float>> chorusBuffers;
    int baseDelayPosition = 0;
    int chorusPosition = 0;
    double chorusPhase = 0.0;

    std::array<float, 2> eqLowState {};
    std::array<float, 2> eqMidState {};
    std::array<float, 2> roomLowpassState {};
    std::array<float, 2> headphoneLowpassState {};
    std::array<float, 2> headphoneHighpassInput {};
    std::array<float, 2> headphoneHighpassState {};
    std::array<float, 2> baseLowpassState {};
    std::array<float, 2> baseChorusState {};
    ReverbNetwork roomReverb;
    ReverbNetwork baseReverb;

    SmoothedFloat eqLowGain;
    SmoothedFloat eqMidGain;
    SmoothedFloat eqHighGain;
    SmoothedFloat looperMix;
    SmoothedFloat roomMix;
    SmoothedFloat roomTone;
    SmoothedFloat roomReverbAmount;
    SmoothedFloat roomDistance;
    SmoothedFloat headphonesMix;
    SmoothedFloat headphonesBandLimit;
    SmoothedFloat headphonesSaturation;
    SmoothedFloat headphonesWidth;
    SmoothedFloat baseMix;
    SmoothedFloat baseReverbAmount;
    SmoothedFloat baseDelayAmount;
    SmoothedFloat baseChorusAmount;
    SmoothedFloat baseFilter;
    SmoothedFloat baseVolume;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(EffectSuite)
};
