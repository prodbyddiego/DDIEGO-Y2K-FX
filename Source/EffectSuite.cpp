#include "EffectSuite.h"

#include <cmath>

namespace
{
constexpr int reverbLineCount = 4;
constexpr double maxLoopSeconds = 30.0;
constexpr double maxDelaySeconds = 1.25;
constexpr double chorusBufferSeconds = 0.04;
constexpr std::array<double, reverbLineCount> roomDelaySeconds {{
    0.0297, 0.0371, 0.0411, 0.0437
}};
constexpr std::array<std::array<float, 3>, 6> eqGainsDb {{
    {{ 0.0f,  0.0f,  0.0f }},
    {{ 5.0f,  0.0f, -1.0f }},
    {{-2.0f,  3.0f,  1.0f }},
    {{ 2.0f, -1.0f, -5.0f }},
    {{-1.0f,  0.0f,  4.0f }},
    {{ 2.0f,  1.0f, -2.0f }}
}};

float clamp01(float value) noexcept
{
    return juce::jlimit(0.0f, 1.0f, value);
}

int wrapPosition(int position, int length) noexcept
{
    if (length <= 0)
        return 0;
    position %= length;
    return position < 0 ? position + length : position;
}
}

void EffectSuite::ReverbNetwork::prepare(double newSampleRate)
{
    constexpr std::array<int, reverbLineCount> offsets {{ 0, 17, 31, 47 }};
    for (int line = 0; line < reverbLineCount; ++line)
    {
        const auto baseLength = juce::jmax(
            32, juce::roundToInt(static_cast<float>(roomDelaySeconds[static_cast<size_t>(line)]
                                                     * newSampleRate)));
        for (int channel = 0; channel < 2; ++channel)
        {
            const auto stereoOffset = channel == 0 ? 0 : offsets[static_cast<size_t>(line)];
            buffers[static_cast<size_t>(line)][static_cast<size_t>(channel)].assign(
                static_cast<size_t>(baseLength + stereoOffset), 0.0f);
        }
    }
    positions.fill(0);
    for (auto& line : dampedSamples)
        line.fill(0.0f);
}

float EffectSuite::ReverbNetwork::processSample(int channel, float input,
                                                 float feedback, float damping) noexcept
{
    float sum = 0.0f;
    for (int line = 0; line < reverbLineCount; ++line)
    {
        auto& buffer = buffers[static_cast<size_t>(line)][static_cast<size_t>(channel)];
        auto& position = positions[static_cast<size_t>(line)];
        auto& damped = dampedSamples[static_cast<size_t>(line)][static_cast<size_t>(channel)];
        const auto delayed = buffer[static_cast<size_t>(position % static_cast<int>(buffer.size()))];
        damped += (delayed - damped) * (1.0f - damping);
        buffer[static_cast<size_t>(position % static_cast<int>(buffer.size()))]
            = input + damped * feedback;
        sum += delayed;
    }
    return sum * 0.25f;
}

void EffectSuite::ReverbNetwork::advance() noexcept
{
    for (int line = 0; line < reverbLineCount; ++line)
    {
        const auto length = static_cast<int>(buffers[static_cast<size_t>(line)][0].size());
        positions[static_cast<size_t>(line)] =
            (positions[static_cast<size_t>(line)] + 1) % length;
    }
}

void EffectSuite::prepare(double newSampleRate, int newChannels)
{
    sampleRate = juce::jmax(1.0, newSampleRate);
    channels = juce::jlimit(1, 2, newChannels);

    const auto loopCapacity = juce::jmax(
        128, juce::roundToInt(static_cast<float>(sampleRate * maxLoopSeconds)));
    const auto delayCapacity = juce::jmax(
        128, juce::roundToInt(static_cast<float>(sampleRate * maxDelaySeconds)));
    const auto chorusCapacity = juce::jmax(
        128, juce::roundToInt(static_cast<float>(sampleRate * chorusBufferSeconds)));
    loopBuffers.assign(static_cast<size_t>(channels),
                       std::vector<float>(static_cast<size_t>(loopCapacity), 0.0f));
    baseDelayBuffers.assign(static_cast<size_t>(channels),
                            std::vector<float>(static_cast<size_t>(delayCapacity), 0.0f));
    chorusBuffers.assign(static_cast<size_t>(channels),
                         std::vector<float>(static_cast<size_t>(chorusCapacity), 0.0f));

    roomReverb.prepare(sampleRate);
    baseReverb.prepare(sampleRate);
    loopLengthSamples = 0;
    loopWritePosition = 0;
    loopReadPosition = 0.0;
    scheduledCaptureSamples = 0.0;
    loopCaptureScheduled = false;
    loopCapturing = false;
    loopReady = false;
    lastLoopLengthChoice = -1;
    baseDelayPosition = 0;
    chorusPosition = 0;
    chorusPhase = 0.0;
    eqLowState.fill(0.0f);
    eqMidState.fill(0.0f);
    roomLowpassState.fill(0.0f);
    headphoneLowpassState.fill(0.0f);
    headphoneHighpassInput.fill(0.0f);
    headphoneHighpassState.fill(0.0f);
    baseLowpassState.fill(0.0f);
    baseChorusState.fill(0.0f);

    const auto smoothers = {
        &eqLowGain, &eqMidGain, &eqHighGain, &looperMix,
        &roomMix, &roomTone, &roomReverbAmount, &roomDistance,
        &headphonesMix, &headphonesBandLimit, &headphonesSaturation, &headphonesWidth,
        &baseMix, &baseReverbAmount, &baseDelayAmount, &baseChorusAmount,
        &baseFilter, &baseVolume
    };
    for (auto* smoother : smoothers)
    {
        smoother->reset(sampleRate, 0.02);
        smoother->setCurrentAndTargetValue(0.0f);
    }
    eqLowGain.setCurrentAndTargetValue(1.0f);
    eqMidGain.setCurrentAndTargetValue(1.0f);
    eqHighGain.setCurrentAndTargetValue(1.0f);
    headphonesWidth.setCurrentAndTargetValue(0.5f);
    baseFilter.setCurrentAndTargetValue(0.5f);
    baseVolume.setCurrentAndTargetValue(0.5f);
}

void EffectSuite::process(juce::AudioBuffer<float>& buffer, const Controls& controls,
                          const Transport& transport, bool forceDry)
{
    const auto mixTarget = [forceDry](bool enabled, float value)
    {
        return forceDry || !enabled ? 0.0f : clamp01(value);
    };

    const auto profile = juce::jlimit(0, static_cast<int>(eqGainsDb.size()) - 1,
                                      controls.eqProfile);
    const auto& gains = eqGainsDb[static_cast<size_t>(profile)];
    const auto toGain = [](float db) { return std::pow(10.0f, db / 20.0f); };
    eqLowGain.setTargetValue(controls.eqEnabled && !forceDry ? toGain(gains[0]) : 1.0f);
    eqMidGain.setTargetValue(controls.eqEnabled && !forceDry ? toGain(gains[1]) : 1.0f);
    eqHighGain.setTargetValue(controls.eqEnabled && !forceDry ? toGain(gains[2]) : 1.0f);

    looperMix.setTargetValue(mixTarget(controls.looperEnabled, controls.looperMix));
    roomMix.setTargetValue(mixTarget(controls.roomEnabled, controls.roomMix));
    roomTone.setTargetValue(clamp01(controls.roomTone));
    roomReverbAmount.setTargetValue(clamp01(controls.roomReverb));
    roomDistance.setTargetValue(clamp01(controls.roomDistance));
    headphonesMix.setTargetValue(mixTarget(controls.headphonesEnabled, controls.headphonesMix));
    headphonesBandLimit.setTargetValue(clamp01(controls.headphonesBandLimit));
    headphonesSaturation.setTargetValue(clamp01(controls.headphonesSaturation));
    headphonesWidth.setTargetValue(clamp01(controls.headphonesWidth));
    baseMix.setTargetValue(mixTarget(controls.baseEnabled, controls.baseMix));
    baseReverbAmount.setTargetValue(clamp01(controls.baseReverb));
    baseDelayAmount.setTargetValue(clamp01(controls.baseDelay));
    baseChorusAmount.setTargetValue(clamp01(controls.baseChorus));
    baseFilter.setTargetValue(clamp01(controls.baseFilter));
    baseVolume.setTargetValue(clamp01(controls.baseVolume));

    if (!forceDry)
    {
        if (controls.eqEnabled || eqLowGain.isSmoothing()
            || eqMidGain.isSmoothing() || eqHighGain.isSmoothing())
            processEq(buffer, profile);

        if (controls.looperEnabled || looperMix.isSmoothing())
            processLooper(buffer, controls, transport);
        if (controls.roomEnabled || roomMix.isSmoothing())
            processRoom(buffer, controls);
        if (controls.headphonesEnabled || headphonesMix.isSmoothing())
            processHeadphones(buffer, controls);
        if (controls.baseEnabled || baseMix.isSmoothing())
            processBase(buffer, controls);
    }
}

void EffectSuite::processEq(juce::AudioBuffer<float>& buffer, int)
{
    const auto lowAlpha = 1.0f - std::exp(
        -juce::MathConstants<float>::twoPi * 250.0f / static_cast<float>(sampleRate));
    const auto midAlpha = 1.0f - std::exp(
        -juce::MathConstants<float>::twoPi * 3200.0f / static_cast<float>(sampleRate));
    const auto channelsToProcess = juce::jmin(buffer.getNumChannels(), channels);

    for (int sample = 0; sample < buffer.getNumSamples(); ++sample)
    {
        const auto lowGain = eqLowGain.getNextValue();
        const auto midGain = eqMidGain.getNextValue();
        const auto highGain = eqHighGain.getNextValue();
        for (int channel = 0; channel < channelsToProcess; ++channel)
        {
            auto* data = buffer.getWritePointer(channel);
            const auto input = data[sample];
            auto& lowState = eqLowState[static_cast<size_t>(channel)];
            auto& midState = eqMidState[static_cast<size_t>(channel)];
            lowState += (input - lowState) * lowAlpha;
            const auto remainder = input - lowState;
            midState += (remainder - midState) * midAlpha;
            const auto high = remainder - midState;
            data[sample] = lowState * lowGain + midState * midGain + high * highGain;
        }
    }
}

void EffectSuite::processLooper(juce::AudioBuffer<float>& buffer, const Controls& controls,
                                const Transport& transport)
{
    const auto channelsToProcess = juce::jmin(buffer.getNumChannels(), channels);
    if (!controls.looperEnabled && !looperMix.isSmoothing())
    {
        loopCaptureScheduled = false;
        loopCapturing = false;
        loopReady = false;
        loopLengthSamples = 0;
        return;
    }

    constexpr std::array<float, 4> bars {{ 0.25f, 0.5f, 1.0f, 2.0f }};
    const auto choice = juce::jlimit(0, 3, juce::roundToInt(clamp01(controls.looperLength) * 3.0f));
    const auto beatsPerBar = static_cast<double>(juce::jmax(1, transport.numerator))
                           * 4.0 / static_cast<double>(juce::jmax(1, transport.denominator));
    const auto loopBeats = beatsPerBar * bars[static_cast<size_t>(choice)];
    const auto bpm = juce::jlimit(20.0, 400.0, transport.bpm);
    const auto desiredLength = juce::jlimit(
        64, static_cast<int>(loopBuffers.front().size()),
        juce::roundToInt(static_cast<float>(sampleRate * 60.0 / bpm * loopBeats)));

    const auto tempoChanged = loopLengthSamples > 0
        && std::abs(desiredLength - loopLengthSamples) > static_cast<int>(sampleRate * 0.025);
    if (choice != lastLoopLengthChoice || tempoChanged)
    {
        lastLoopLengthChoice = choice;
        loopLengthSamples = desiredLength;
        loopWritePosition = 0;
        loopReadPosition = 0.0;
        loopCaptureScheduled = false;
        loopCapturing = false;
        loopReady = false;
    }
    else if (loopLengthSamples == 0)
    {
        loopLengthSamples = desiredLength;
    }

    if (controls.looperEnabled && !loopCaptureScheduled && !loopCapturing && !loopReady)
    {
        if (transport.playing && transport.hasPpqPosition)
        {
            auto phase = std::fmod(transport.ppqPosition, loopBeats);
            if (phase < 0.0)
                phase += loopBeats;
            const auto remainingBeats = phase < 0.0001 ? 0.0 : loopBeats - phase;
            scheduledCaptureSamples = remainingBeats * 60.0 / bpm * sampleRate;
        }
        else
        {
            scheduledCaptureSamples = 0.0;
        }
        loopCaptureScheduled = scheduledCaptureSamples > 0.0;
        loopCapturing = !loopCaptureScheduled;
        loopWritePosition = 0;
    }

    const auto speed = controls.looperHalfSpeed ? 0.5 : 1.0;
    const auto direction = controls.looperReverse ? -1.0 : 1.0;
    const auto fadeLength = juce::jmin(juce::jmax(8, juce::roundToInt(sampleRate * 0.005)),
                                       juce::jmax(8, loopLengthSamples / 8));
    const auto enabledForPlayback = controls.looperEnabled || looperMix.isSmoothing();

    for (int sample = 0; sample < buffer.getNumSamples(); ++sample)
    {
        const auto mix = looperMix.getNextValue();
        std::array<float, 2> dry {};
        for (int channel = 0; channel < channelsToProcess; ++channel)
        {
            auto* data = buffer.getWritePointer(channel);
            dry[static_cast<size_t>(channel)] = data[sample];
        }

        if (controls.looperEnabled && loopCaptureScheduled)
        {
            scheduledCaptureSamples -= 1.0;
            if (scheduledCaptureSamples <= 0.0)
            {
                loopCaptureScheduled = false;
                loopCapturing = true;
                loopWritePosition = 0;
            }
        }

        if (controls.looperEnabled && loopCapturing)
        {
            for (int channel = 0; channel < channelsToProcess; ++channel)
                loopBuffers[static_cast<size_t>(channel)][static_cast<size_t>(loopWritePosition)]
                    = dry[static_cast<size_t>(channel)];

            if (++loopWritePosition >= loopLengthSamples)
            {
                loopCapturing = false;
                loopReady = true;
                loopReadPosition = direction < 0.0 ? loopLengthSamples - 1.0 : 0.0;
            }
        }

        if (enabledForPlayback && loopReady && mix > 0.0001f)
        {
            for (int channel = 0; channel < channelsToProcess; ++channel)
            {
                auto wet = readLoopSample(channel, static_cast<float>(loopReadPosition));
                if (fadeLength < loopLengthSamples)
                {
                    const auto edgeDistance = direction > 0.0
                        ? std::min(loopReadPosition, loopLengthSamples - loopReadPosition)
                        : std::min(loopReadPosition, loopLengthSamples - loopReadPosition);
                    if (edgeDistance < fadeLength)
                    {
                        const auto alternatePosition = direction > 0.0
                            ? (loopReadPosition < fadeLength
                                ? loopLengthSamples - fadeLength + loopReadPosition
                                : loopReadPosition - loopLengthSamples + fadeLength)
                            : (loopReadPosition < fadeLength
                                ? loopLengthSamples - fadeLength + loopReadPosition
                                : loopReadPosition - loopLengthSamples + fadeLength);
                        const auto edgeBlend = juce::jlimit(
                            0.0f, 1.0f, static_cast<float>(edgeDistance / fadeLength));
                        const auto alternate = readLoopSample(channel, alternatePosition);
                        wet = direction > 0.0
                            ? (loopReadPosition < fadeLength
                                ? alternate * (1.0f - edgeBlend) + wet * edgeBlend
                                : wet * (1.0f - edgeBlend) + alternate * edgeBlend)
                            : (loopReadPosition < fadeLength
                                ? wet * (1.0f - edgeBlend) + alternate * edgeBlend
                                : alternate * (1.0f - edgeBlend) + wet * edgeBlend);
                    }
                }

                auto* data = buffer.getWritePointer(channel);
                data[sample] = dry[static_cast<size_t>(channel)]
                             + (wet - dry[static_cast<size_t>(channel)]) * mix;
            }

            loopReadPosition += direction * speed;
            if (loopReadPosition >= loopLengthSamples)
                loopReadPosition -= loopLengthSamples;
            else if (loopReadPosition < 0.0)
                loopReadPosition += loopLengthSamples;
        }
    }
}

void EffectSuite::processRoom(juce::AudioBuffer<float>& buffer, const Controls&)
{
    const auto channelsToProcess = juce::jmin(buffer.getNumChannels(), channels);
    for (int sample = 0; sample < buffer.getNumSamples(); ++sample)
    {
        const auto mix = roomMix.getNextValue();
        const auto tone = roomTone.getNextValue();
        const auto reverbAmount = roomReverbAmount.getNextValue();
        const auto distance = roomDistance.getNextValue();
        const auto lowpassAmount = 0.025f + 0.60f * tone;
        const auto feedback = 0.35f + 0.48f * reverbAmount;
        const auto damping = 0.10f + 0.78f * (1.0f - tone);
        const auto distanceGain = 1.0f - 0.62f * distance;

        for (int channel = 0; channel < channelsToProcess; ++channel)
        {
            auto* data = buffer.getWritePointer(channel);
            const auto dry = data[sample];
            auto& lowpass = roomLowpassState[static_cast<size_t>(channel)];
            lowpass += (dry - lowpass) * lowpassAmount;
            const auto reverb = roomReverb.processSample(channel, lowpass, feedback, damping);
            const auto wet = (lowpass * (1.0f - 0.35f * reverbAmount)
                             + reverb * (1.0f + 0.8f * reverbAmount)) * distanceGain;
            data[sample] = dry + (wet - dry) * mix;
        }
        roomReverb.advance();
    }
}

void EffectSuite::processHeadphones(juce::AudioBuffer<float>& buffer, const Controls&)
{
    const auto channelsToProcess = juce::jmin(buffer.getNumChannels(), channels);
    for (int sample = 0; sample < buffer.getNumSamples(); ++sample)
    {
        const auto mix = headphonesMix.getNextValue();
        const auto bandLimit = headphonesBandLimit.getNextValue();
        const auto saturation = headphonesSaturation.getNextValue();
        const auto width = headphonesWidth.getNextValue() * 2.0f;
        const auto highpassCoefficient = 0.995f - 0.045f * bandLimit;
        const auto lowpassAmount = 0.58f - 0.50f * bandLimit;
        std::array<float, 2> wet {};

        for (int channel = 0; channel < channelsToProcess; ++channel)
        {
            auto* data = buffer.getWritePointer(channel);
            const auto dry = data[sample];
            auto& previousInput = headphoneHighpassInput[static_cast<size_t>(channel)];
            auto& highpass = headphoneHighpassState[static_cast<size_t>(channel)];
            highpass = highpassCoefficient * (highpass + dry - previousInput);
            previousInput = dry;
            auto& lowpass = headphoneLowpassState[static_cast<size_t>(channel)];
            lowpass += (highpass - lowpass) * lowpassAmount;

            auto shaped = lowpass;
            if (saturation > 0.001f)
            {
                const auto drive = 1.0f + 6.0f * saturation;
                const auto saturated = std::tanh(lowpass * drive) / std::tanh(drive);
                shaped += (saturated - shaped) * saturation;
            }
            wet[static_cast<size_t>(channel)] = shaped;
        }

        if (channelsToProcess == 2)
        {
            const auto mid = 0.5f * (wet[0] + wet[1]);
            const auto side = 0.5f * (wet[0] - wet[1]) * width;
            wet[0] = mid + side;
            wet[1] = mid - side;
        }

        for (int channel = 0; channel < channelsToProcess; ++channel)
        {
            auto* data = buffer.getWritePointer(channel);
            const auto dry = data[sample];
            data[sample] = dry + (wet[static_cast<size_t>(channel)] - dry) * mix;
        }
    }
}

void EffectSuite::processBase(juce::AudioBuffer<float>& buffer, const Controls&)
{
    const auto channelsToProcess = juce::jmin(buffer.getNumChannels(), channels);
    const auto chorusCapacity = static_cast<int>(chorusBuffers.front().size());
    const auto delayCapacity = static_cast<int>(baseDelayBuffers.front().size());
    const auto fixedDelay = juce::jlimit(1, delayCapacity - 1,
                                         juce::roundToInt(sampleRate * 0.28));

    for (int sample = 0; sample < buffer.getNumSamples(); ++sample)
    {
        const auto mix = baseMix.getNextValue();
        const auto reverbAmount = baseReverbAmount.getNextValue();
        const auto delayAmount = baseDelayAmount.getNextValue();
        const auto chorusAmount = baseChorusAmount.getNextValue();
        const auto filter = baseFilter.getNextValue();
        const auto volume = 0.25f + 1.25f * baseVolume.getNextValue();
        const auto lowpassAmount = 0.035f + 0.62f * filter;
        const auto chorusDelayMs = 15.0 + 6.0 * std::sin(chorusPhase);

        for (int channel = 0; channel < channelsToProcess; ++channel)
        {
            auto* data = buffer.getWritePointer(channel);
            const auto dry = data[sample];
            auto& lowpass = baseLowpassState[static_cast<size_t>(channel)];
            lowpass += (dry - lowpass) * lowpassAmount;

            auto& delayBuffer = baseDelayBuffers[static_cast<size_t>(channel)];
            const auto delayReadPosition = wrapPosition(baseDelayPosition - fixedDelay, delayCapacity);
            const auto delayed = delayBuffer[static_cast<size_t>(delayReadPosition)];
            delayBuffer[static_cast<size_t>(baseDelayPosition)] = lowpass + delayed * (0.35f * delayAmount);

            auto& chorusBuffer = chorusBuffers[static_cast<size_t>(channel)];
            chorusBuffer[static_cast<size_t>(chorusPosition)] = lowpass;
            const auto chorusSamples = juce::jlimit(
                1, chorusCapacity - 1,
                juce::roundToInt(static_cast<float>(sampleRate * chorusDelayMs * 0.001)));
            const auto chorusReadPosition = wrapPosition(chorusPosition - chorusSamples, chorusCapacity);
            const auto chorused = 0.5f * (lowpass + chorusBuffer[static_cast<size_t>(chorusReadPosition)]);
            const auto reverberated = baseReverb.processSample(
                channel, lowpass, 0.35f + 0.46f * reverbAmount, 0.34f);

            const auto wet = (lowpass * (1.0f - 0.25f * reverbAmount - 0.25f * delayAmount
                                          - 0.20f * chorusAmount)
                              + reverberated * reverbAmount
                              + delayed * (0.75f * delayAmount)
                              + chorused * (0.50f * chorusAmount)) * volume;
            data[sample] = dry + (wet - dry) * mix;
        }

        baseReverb.advance();
        if (++baseDelayPosition >= delayCapacity)
            baseDelayPosition = 0;
        if (++chorusPosition >= chorusCapacity)
            chorusPosition = 0;
        chorusPhase += juce::MathConstants<double>::twoPi * 0.23 / sampleRate;
        if (chorusPhase >= juce::MathConstants<double>::twoPi)
            chorusPhase -= juce::MathConstants<double>::twoPi;
    }
}

float EffectSuite::readLoopSample(int channel, float position) const noexcept
{
    const auto& loop = loopBuffers[static_cast<size_t>(channel)];
    const auto firstIndex = wrapPosition(static_cast<int>(position), loopLengthSamples);
    const auto secondIndex = firstIndex + 1 == loopLengthSamples ? 0 : firstIndex + 1;
    const auto fraction = position - std::floor(position);
    const auto first = loop[static_cast<size_t>(firstIndex)];
    const auto second = loop[static_cast<size_t>(secondIndex)];
    return first + (second - first) * fraction;
}

float EffectSuite::smootherValue(SmoothedFloat& smoother) noexcept
{
    return smoother.getNextValue();
}
