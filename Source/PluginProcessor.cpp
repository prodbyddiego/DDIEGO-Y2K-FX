#include "PluginProcessor.h"
#include "PluginEditor.h"

#include <array>
#include <cmath>

namespace
{
using Processor = DDIEGO_Y2K_FXAudioProcessor;
using PresetSnapshot = std::array<float, 30>;

float clamp01(float value) noexcept
{
    return juce::jlimit(0.0f, 1.0f, value);
}

constexpr std::array<const char*, 30> presetParameterIds {{
    "batteryEnabled", "batteryMix", "batterySlowdown", "batteryPitchInstability", "batteryBitCrush",
    "looperEnabled", "looperMix", "looperLength", "looperReverse", "looperHalfSpeed",
    "roomEnabled", "roomMix", "roomTone", "roomReverb", "roomDistance",
    "headphonesEnabled", "headphonesMix", "headphonesBandLimit", "headphonesSaturation", "headphonesWidth",
    "baseEnabled", "baseMix", "baseReverb", "baseDelay", "baseChorus", "baseFilter", "baseVolume",
    "eqEnabled", "eqProfile", "theme"
}};

struct PresetRecipe
{
    const char* name;
    int eqProfile;
    int firstEffect;
    std::array<float, 6> firstValues;
    int secondEffect;
    std::array<float, 6> secondValues;
};

constexpr std::array<PresetRecipe, Processor::factoryPresetCount> presetRecipes {{
    { "Nostalgia", 5, 0, {{ 0.72f, 0.40f, 0.18f, 0.56f, 0.28f, 0.0f }},
      2, {{ 0.42f, 0.45f, 0.58f, 0.38f, 0.0f, 0.0f }} },
    { "Cameretta", 5, 2, {{ 0.48f, 0.50f, 0.48f, 0.28f, 0.0f, 0.0f }},
      4, {{ 0.34f, 0.22f, 0.08f, 0.16f, 0.68f, 0.55f }} },
    { "Nastro Stanco", 3, 0, {{ 0.72f, 0.78f, 0.35f, 0.58f, 0.0f, 0.0f }},
      1, {{ 0.30f, 0.00f, 0.0f, 1.0f, 0.0f, 0.0f }} },
    { "Sott'acqua", 3, 2, {{ 0.55f, 0.22f, 0.82f, 0.62f, 0.0f, 0.0f }},
      3, {{ 0.28f, 0.48f, 0.20f, 0.32f, 0.0f, 0.0f }} },
    { "Neon Soft", 4, 4, {{ 0.45f, 0.18f, 0.10f, 0.28f, 0.78f, 0.50f }},
      3, {{ 0.24f, 0.16f, 0.12f, 0.68f, 0.0f, 0.0f }} },
    { "Pianoforte Caldo", 5, 2, {{ 0.38f, 0.68f, 0.28f, 0.18f, 0.0f, 0.0f }},
      4, {{ 0.20f, 0.32f, 0.0f, 0.0f, 0.76f, 0.55f }} },
    { "Chitarra FM", 4, 3, {{ 0.34f, 0.34f, 0.28f, 0.60f, 0.0f, 0.0f }},
      4, {{ 0.27f, 0.14f, 0.12f, 0.30f, 0.70f, 0.55f }} },
    { "Voce Vicina", 2, 2, {{ 0.44f, 0.72f, 0.24f, 0.20f, 0.0f, 0.0f }},
      4, {{ 0.24f, 0.24f, 0.12f, 0.08f, 0.80f, 0.54f }} },
    { "Tape Walk", 3, 0, {{ 0.68f, 0.28f, 0.56f, 0.82f, 0.0f, 0.0f }},
      3, {{ 0.26f, 0.56f, 0.46f, 0.45f, 0.0f, 0.0f }} },
    { "Demo 2003", 4, 1, {{ 0.46f, 0.33f, 0.00f, 0.0f, 0.0f, 0.0f }},
      4, {{ 0.28f, 0.18f, 0.36f, 0.12f, 0.72f, 0.56f }} },
    { "Notte Blu", 5, 2, {{ 0.46f, 0.38f, 0.64f, 0.42f, 0.0f, 0.0f }},
      1, {{ 0.18f, 0.33f, 0.0f, 0.0f, 0.0f, 0.0f }} },
    { "Camera Rosa", 2, 3, {{ 0.42f, 0.28f, 0.38f, 0.70f, 0.0f, 0.0f }},
      2, {{ 0.24f, 0.60f, 0.30f, 0.24f, 0.0f, 0.0f }} },
    { "Bit Garden", 3, 0, {{ 0.72f, 0.22f, 0.12f, 0.88f, 0.0f, 0.0f }},
      4, {{ 0.22f, 0.10f, 0.16f, 0.26f, 0.66f, 0.54f }} },
    { "Stereo Rosa", 4, 3, {{ 0.40f, 0.18f, 0.08f, 0.92f, 0.0f, 0.0f }},
      4, {{ 0.24f, 0.16f, 0.22f, 0.32f, 0.78f, 0.54f }} },
    { "Lo-Fi Vocal", 2, 0, {{ 0.58f, 0.45f, 0.28f, 0.68f, 0.0f, 0.0f }},
      2, {{ 0.32f, 0.82f, 0.22f, 0.48f, 0.0f, 0.0f }} },
    { "Metro Loop", 4, 1, {{ 0.58f, 0.00f, 0.0f, 1.0f, 0.0f, 0.0f }},
      3, {{ 0.26f, 0.28f, 0.22f, 0.58f, 0.0f, 0.0f }} },
    { "Walkman", 5, 0, {{ 0.62f, 0.58f, 0.18f, 0.34f, 0.0f, 0.0f }},
      4, {{ 0.28f, 0.26f, 0.12f, 0.20f, 0.58f, 0.55f }} },
    { "Guitar Pop", 4, 4, {{ 0.36f, 0.12f, 0.18f, 0.48f, 0.84f, 0.55f }},
      2, {{ 0.24f, 0.48f, 0.22f, 0.18f, 0.0f, 0.0f }} },
    { "Voce Pulita", 2, 3, {{ 0.30f, 0.18f, 0.04f, 0.38f, 0.0f, 0.0f }},
      2, {{ 0.26f, 0.76f, 0.18f, 0.12f, 0.0f, 0.0f }} },
    { "Pixel Stars", 3, 0, {{ 0.62f, 0.68f, 0.18f, 0.78f, 0.0f, 0.0f }},
      1, {{ 0.26f, 0.66f, 0.0f, 1.0f, 0.0f, 0.0f }} }
}};

constexpr std::array<const char*, 6> eqProfileNames {{
    "Flat", "Bass Boost", "Voce", "Lo-Fi", "Brillante", "Caldo"
}};

constexpr std::array<const char*, 4> themeNames {{
    "Argento", "Nero", "Blu traslucido", "Rosa"
}};

juce::String presetChildName(int slot)
{
    return "USER_PRESET_" + juce::String(slot);
}

juce::Identifier snapshotProperty(int index)
{
    return juce::Identifier("p" + juce::String(index));
}
}

DDIEGO_Y2K_FXAudioProcessor::DDIEGO_Y2K_FXAudioProcessor()
    : AudioProcessor(BusesProperties()
        .withInput("Input", juce::AudioChannelSet::stereo(), true)
        .withOutput("Output", juce::AudioChannelSet::stereo(), true)),
      parameters(*this, nullptr, "PARAMETERS", createParameterLayout())
{
    for (auto& sample : waveformSamples)
        sample.store(0.0f);
}

void DDIEGO_Y2K_FXAudioProcessor::prepareToPlay(double sampleRate, int samplesPerBlock)
{
    batteryDegradation.prepare(sampleRate, getTotalNumOutputChannels());
    effectSuite.prepare(sampleRate, getTotalNumOutputChannels());
    granular.prepare(sampleRate, samplesPerBlock, getTotalNumInputChannels());
    chopper.prepare(sampleRate, samplesPerBlock, getTotalNumInputChannels());
}

void DDIEGO_Y2K_FXAudioProcessor::releaseResources()
{
}

bool DDIEGO_Y2K_FXAudioProcessor::isBusesLayoutSupported(const BusesLayout& layouts) const
{
    const auto main = layouts.getMainOutputChannelSet();
    return main == juce::AudioChannelSet::mono()
        || main == juce::AudioChannelSet::stereo();
}

void DDIEGO_Y2K_FXAudioProcessor::processBlock(juce::AudioBuffer<float>& buffer,
                                               juce::MidiBuffer& midiMessages)
{
    juce::ScopedNoDenormals noDenormals;
    const auto globallyBypassed = isGloballyBypassed();

    EffectSuite::Transport transport;
    if (auto* playHead = getPlayHead())
    {
        if (const auto position = playHead->getPosition())
        {
            if (const auto bpm = position->getBpm())
            {
                transport.bpm = *bpm;
                transport.hasBpm = true;
            }
            if (const auto ppq = position->getPpqPosition())
            {
                transport.ppqPosition = *ppq;
                transport.hasPpqPosition = true;
            }
            if (const auto timeSignature = position->getTimeSignature())
            {
                transport.numerator = timeSignature->numerator;
                transport.denominator = timeSignature->denominator;
            }
            transport.playing = position->getIsPlaying();
        }
    }
    currentBpm.store(transport.hasBpm ? static_cast<float>(transport.bpm) : 0.0f);

    const auto controls = getEffectSuiteControls();
    effectSuite.process(buffer, controls, transport, globallyBypassed);

    batteryDegradation.process(buffer, isBatteryEnabled(),
                               getBatteryControl(BatteryControl::mix),
                               getBatteryControl(BatteryControl::slowdown),
                               getBatteryControl(BatteryControl::pitchInstability),
                               getBatteryControl(BatteryControl::bitCrush),
                               globallyBypassed);

    const auto enabledMask =
        (isEqEnabled() ? 1u : 0u)
        | (isEffectEnabled(EffectModule::battery) ? 1u << 1 : 0u)
        | (isEffectEnabled(EffectModule::looper) ? 1u << 2 : 0u)
        | (isEffectEnabled(EffectModule::room) ? 1u << 3 : 0u)
        | (isEffectEnabled(EffectModule::headphones) ? 1u << 4 : 0u)
        | (isEffectEnabled(EffectModule::base) ? 1u << 5 : 0u);
    activeEffectsMask.store(globallyBypassed ? 0u : enabledMask);

    if (globallyBypassed)
        return;

    chopper.process(buffer, midiMessages);

    const auto sampleCount = buffer.getNumSamples();
    if (sampleCount > 0)
    {
        constexpr int waveformCount = 32;
        for (int point = 0; point < waveformCount; ++point)
        {
            const auto start = point * sampleCount / waveformCount;
            const auto end = juce::jmax(start + 1, (point + 1) * sampleCount / waveformCount);
            float sumSquares = 0.0f;
            int count = 0;
            for (int channel = 0; channel < buffer.getNumChannels(); ++channel)
            {
                const auto* data = buffer.getReadPointer(channel);
                for (int sample = start; sample < juce::jmin(end, sampleCount); ++sample)
                {
                    sumSquares += data[sample] * data[sample];
                    ++count;
                }
            }
            if (count > 0)
                waveformSamples[static_cast<size_t>(point)].store(
                    std::sqrt(sumSquares / static_cast<float>(count)));
        }
    }
}

juce::AudioProcessorEditor* DDIEGO_Y2K_FXAudioProcessor::createEditor()
{
    return new DDIEGO_Y2K_FXAudioProcessorEditor(*this);
}

juce::AudioProcessorValueTreeState::ParameterLayout
DDIEGO_Y2K_FXAudioProcessor::createParameterLayout()
{
    juce::AudioProcessorValueTreeState::ParameterLayout layout;
    layout.add(std::make_unique<juce::AudioParameterBool>(
        juce::ParameterID { "globalBypass", 1 }, "Global Bypass", false));
    layout.add(std::make_unique<juce::AudioParameterBool>(
        juce::ParameterID { "batteryEnabled", 1 }, "Batteria Scarica", false));

    const juce::NormalisableRange<float> percentRange { 0.0f, 100.0f, 0.1f };
    const auto percentLabel = juce::AudioParameterFloatAttributes().withLabel("%");
    const auto addPercent = [&layout, &percentRange, &percentLabel](
        const char* id, const char* name, float defaultValue)
    {
        layout.add(std::make_unique<juce::AudioParameterFloat>(
            juce::ParameterID { id, 1 }, name, percentRange, defaultValue, percentLabel));
    };
    const auto addBool = [&layout](const char* id, const char* name, bool defaultValue)
    {
        layout.add(std::make_unique<juce::AudioParameterBool>(
            juce::ParameterID { id, 1 }, name, defaultValue));
    };
    const auto addChoice = [&layout](const char* id, const char* name,
                                     juce::StringArray choices, int defaultIndex)
    {
        layout.add(std::make_unique<juce::AudioParameterChoice>(
            juce::ParameterID { id, 1 }, name, choices, defaultIndex));
    };

    addPercent("batteryMix", "Batteria Scarica - Mix", 70.0f);
    addPercent("batterySlowdown", "Batteria Scarica - Rallentamento", 45.0f);
    addPercent("batteryPitchInstability", "Batteria Scarica - Pitch Instabile", 25.0f);
    addPercent("batteryBitCrush", "Batteria Scarica - Bitcrush", 35.0f);

    addBool("looperEnabled", "Looper - On", false);
    addPercent("looperMix", "Looper - Mix", 50.0f);
    addChoice("looperLength", "Looper - Lunghezza",
              { "1/4 battuta", "1/2 battuta", "1 battuta", "2 battute" }, 2);
    addBool("looperReverse", "Looper - Reverse", false);
    addBool("looperHalfSpeed", "Looper - Mezza velocita", false);

    addBool("roomEnabled", "Stanza Accanto - On", false);
    addPercent("roomMix", "Stanza Accanto - Mix", 45.0f);
    addPercent("roomTone", "Stanza Accanto - Tono", 50.0f);
    addPercent("roomReverb", "Stanza Accanto - Riverbero", 35.0f);
    addPercent("roomDistance", "Stanza Accanto - Distanza", 25.0f);

    addBool("headphonesEnabled", "Auricolari - On", false);
    addPercent("headphonesMix", "Auricolari - Mix", 40.0f);
    addPercent("headphonesBandLimit", "Auricolari - Banda", 40.0f);
    addPercent("headphonesSaturation", "Auricolari - Saturazione", 15.0f);
    addPercent("headphonesWidth", "Auricolari - Larghezza", 55.0f);

    addBool("baseEnabled", "Base - On", false);
    addPercent("baseMix", "Base - Mix", 45.0f);
    addPercent("baseReverb", "Base - Riverbero", 25.0f);
    addPercent("baseDelay", "Base - Delay", 18.0f);
    addPercent("baseChorus", "Base - Chorus", 16.0f);
    addPercent("baseFilter", "Base - Filtro", 75.0f);
    addPercent("baseVolume", "Base - Volume", 50.0f);

    addBool("eqEnabled", "EQ - On", true);
    addChoice("eqProfile", "EQ - Profilo",
              { "Flat", "Bass Boost", "Voce", "Lo-Fi", "Brillante", "Caldo" }, 0);
    addChoice("theme", "Tema", { "Argento", "Nero", "Blu traslucido", "Rosa" }, 0);
    return layout;
}

bool DDIEGO_Y2K_FXAudioProcessor::isGloballyBypassed() const noexcept
{
    return parameters.getRawParameterValue("globalBypass")->load() >= 0.5f;
}

void DDIEGO_Y2K_FXAudioProcessor::setGloballyBypassed(bool shouldBypass)
{
    if (auto* parameter = parameters.getParameter("globalBypass"))
    {
        parameter->beginChangeGesture();
        parameter->setValueNotifyingHost(shouldBypass ? 1.0f : 0.0f);
        parameter->endChangeGesture();
    }
}

void DDIEGO_Y2K_FXAudioProcessor::addBypassListener(
    juce::AudioProcessorValueTreeState::Listener* listener)
{
    parameters.addParameterListener("globalBypass", listener);
}

void DDIEGO_Y2K_FXAudioProcessor::removeBypassListener(
    juce::AudioProcessorValueTreeState::Listener* listener)
{
    parameters.removeParameterListener("globalBypass", listener);
}

bool DDIEGO_Y2K_FXAudioProcessor::isBatteryEnabled() const noexcept
{
    return isEffectEnabled(EffectModule::battery);
}

void DDIEGO_Y2K_FXAudioProcessor::setBatteryEnabled(bool shouldEnable)
{
    setEffectEnabled(EffectModule::battery, shouldEnable);
}

float DDIEGO_Y2K_FXAudioProcessor::getBatteryControl(BatteryControl control) const noexcept
{
    const auto index = static_cast<int>(control);
    const auto* value = parameters.getRawParameterValue(getEffectControlId(EffectModule::battery, index));
    return value != nullptr ? juce::jlimit(0.0f, 1.0f, value->load() / 100.0f) : 0.0f;
}

void DDIEGO_Y2K_FXAudioProcessor::setBatteryControl(BatteryControl control,
                                                     float normalizedValue)
{
    setEffectControlValue(EffectModule::battery, static_cast<int>(control), normalizedValue);
}

void DDIEGO_Y2K_FXAudioProcessor::beginBatteryControlGesture(BatteryControl control)
{
    beginEffectControlGesture(EffectModule::battery, static_cast<int>(control));
}

void DDIEGO_Y2K_FXAudioProcessor::endBatteryControlGesture(BatteryControl control)
{
    endEffectControlGesture(EffectModule::battery, static_cast<int>(control));
}

void DDIEGO_Y2K_FXAudioProcessor::addBatteryListener(
    juce::AudioProcessorValueTreeState::Listener* listener)
{
    for (const auto* id : {
             "batteryEnabled", "batteryMix", "batterySlowdown", "batteryPitchInstability",
             "batteryBitCrush", "looperEnabled", "looperMix", "looperLength",
             "looperReverse", "looperHalfSpeed", "roomEnabled", "roomMix", "roomTone",
             "roomReverb", "roomDistance", "headphonesEnabled", "headphonesMix",
             "headphonesBandLimit", "headphonesSaturation", "headphonesWidth",
             "baseEnabled", "baseMix", "baseReverb", "baseDelay", "baseChorus",
             "baseFilter", "baseVolume", "eqEnabled", "eqProfile", "theme" })
        parameters.addParameterListener(id, listener);
}

void DDIEGO_Y2K_FXAudioProcessor::removeBatteryListener(
    juce::AudioProcessorValueTreeState::Listener* listener)
{
    for (const auto* id : {
             "batteryEnabled", "batteryMix", "batterySlowdown", "batteryPitchInstability",
             "batteryBitCrush", "looperEnabled", "looperMix", "looperLength",
             "looperReverse", "looperHalfSpeed", "roomEnabled", "roomMix", "roomTone",
             "roomReverb", "roomDistance", "headphonesEnabled", "headphonesMix",
             "headphonesBandLimit", "headphonesSaturation", "headphonesWidth",
             "baseEnabled", "baseMix", "baseReverb", "baseDelay", "baseChorus",
             "baseFilter", "baseVolume", "eqEnabled", "eqProfile", "theme" })
        parameters.removeParameterListener(id, listener);
}

int DDIEGO_Y2K_FXAudioProcessor::getEffectControlCount(EffectModule effect) const noexcept
{
    switch (effect)
    {
        case EffectModule::battery:    return 4;
        case EffectModule::looper:     return 4;
        case EffectModule::room:       return 4;
        case EffectModule::headphones: return 4;
        case EffectModule::base:       return 6;
    }
    return 0;
}

juce::String DDIEGO_Y2K_FXAudioProcessor::getEffectControlName(
    EffectModule effect, int controlIndex) const
{
    static const std::array<std::array<const char*, 6>, 5> names {{
        {{ "Mix", "Rallentamento", "Pitch instabile", "Bitcrush", "", "" }},
        {{ "Mix", "Lunghezza", "Reverse", "Mezza velocita", "", "" }},
        {{ "Mix", "Tono", "Riverbero", "Distanza", "", "" }},
        {{ "Mix", "Banda", "Saturazione", "Larghezza stereo", "", "" }},
        {{ "Mix", "Riverbero", "Delay", "Chorus", "Filtro", "Volume" }}
    }};
    const auto effectIndex = static_cast<size_t>(effect);
    if (effectIndex >= names.size() || controlIndex < 0 || controlIndex >= getEffectControlCount(effect))
        return {};
    return names[effectIndex][static_cast<size_t>(controlIndex)];
}

juce::String DDIEGO_Y2K_FXAudioProcessor::getEffectControlText(
    EffectModule effect, int controlIndex) const
{
    const auto value = getEffectControlValue(effect, controlIndex);
    if (isEffectControlToggle(effect, controlIndex))
        return value >= 0.5f ? "ON" : "OFF";

    if (isEffectControlChoice(effect, controlIndex))
    {
        static const juce::StringArray lengths {
            "1/4 battuta", "1/2 battuta", "1 battuta", "2 battute"
        };
        return lengths[juce::jlimit(0, lengths.size() - 1,
                                    juce::roundToInt(value * static_cast<float>(lengths.size() - 1)))];
    }

    return juce::String(juce::roundToInt(value * 100.0f)) + "%";
}

bool DDIEGO_Y2K_FXAudioProcessor::isEffectControlToggle(
    EffectModule effect, int controlIndex) const noexcept
{
    return effect == EffectModule::looper && (controlIndex == 2 || controlIndex == 3);
}

bool DDIEGO_Y2K_FXAudioProcessor::isEffectControlChoice(
    EffectModule effect, int controlIndex) const noexcept
{
    return effect == EffectModule::looper && controlIndex == 1;
}

const char* DDIEGO_Y2K_FXAudioProcessor::getEffectControlId(
    EffectModule effect, int controlIndex) const noexcept
{
    static const std::array<std::array<const char*, 6>, 5> ids {{
        {{ "batteryMix", "batterySlowdown", "batteryPitchInstability", "batteryBitCrush", "", "" }},
        {{ "looperMix", "looperLength", "looperReverse", "looperHalfSpeed", "", "" }},
        {{ "roomMix", "roomTone", "roomReverb", "roomDistance", "", "" }},
        {{ "headphonesMix", "headphonesBandLimit", "headphonesSaturation", "headphonesWidth", "", "" }},
        {{ "baseMix", "baseReverb", "baseDelay", "baseChorus", "baseFilter", "baseVolume" }}
    }};
    const auto effectIndex = static_cast<size_t>(effect);
    if (effectIndex >= ids.size() || controlIndex < 0 || controlIndex >= getEffectControlCount(effect))
        return "";
    return ids[effectIndex][static_cast<size_t>(controlIndex)];
}

const char* DDIEGO_Y2K_FXAudioProcessor::getEffectEnabledId(EffectModule effect) const noexcept
{
    switch (effect)
    {
        case EffectModule::battery:    return "batteryEnabled";
        case EffectModule::looper:     return "looperEnabled";
        case EffectModule::room:       return "roomEnabled";
        case EffectModule::headphones: return "headphonesEnabled";
        case EffectModule::base:       return "baseEnabled";
    }
    return "batteryEnabled";
}

float DDIEGO_Y2K_FXAudioProcessor::getEffectControlValue(
    EffectModule effect, int controlIndex) const noexcept
{
    const auto* parameter = parameters.getParameter(getEffectControlId(effect, controlIndex));
    return parameter != nullptr ? parameter->getValue() : 0.0f;
}

void DDIEGO_Y2K_FXAudioProcessor::setEffectControlValue(
    EffectModule effect, int controlIndex, float normalizedValue)
{
    setNormalizedParameter(getEffectControlId(effect, controlIndex), normalizedValue, true);
    markPresetModified();
}

bool DDIEGO_Y2K_FXAudioProcessor::isEffectEnabled(EffectModule effect) const noexcept
{
    return parameters.getRawParameterValue(getEffectEnabledId(effect))->load() >= 0.5f;
}

void DDIEGO_Y2K_FXAudioProcessor::setEffectEnabled(EffectModule effect, bool enabled)
{
    if (auto* parameter = parameters.getParameter(getEffectEnabledId(effect)))
    {
        parameter->beginChangeGesture();
        parameter->setValueNotifyingHost(enabled ? 1.0f : 0.0f);
        parameter->endChangeGesture();
    }
    markPresetModified();
}

void DDIEGO_Y2K_FXAudioProcessor::beginEffectControlGesture(
    EffectModule effect, int controlIndex)
{
    if (auto* parameter = parameters.getParameter(getEffectControlId(effect, controlIndex)))
        parameter->beginChangeGesture();
}

void DDIEGO_Y2K_FXAudioProcessor::endEffectControlGesture(
    EffectModule effect, int controlIndex)
{
    if (auto* parameter = parameters.getParameter(getEffectControlId(effect, controlIndex)))
        parameter->endChangeGesture();
}

EffectSuite::Controls DDIEGO_Y2K_FXAudioProcessor::getEffectSuiteControls() const
{
    const auto value = [this](const char* id)
    {
        const auto* parameter = parameters.getRawParameterValue(id);
        return parameter != nullptr ? parameter->load() : 0.0f;
    };
    const auto normalized = [this](const char* id)
    {
        const auto* parameter = parameters.getParameter(id);
        return parameter != nullptr ? parameter->getValue() : 0.0f;
    };

    EffectSuite::Controls controls;
    controls.eqEnabled = value("eqEnabled") >= 0.5f;
    controls.eqProfile = juce::roundToInt(normalized("eqProfile") * 5.0f);
    controls.looperEnabled = isEffectEnabled(EffectModule::looper);
    controls.looperMix = normalized("looperMix");
    controls.looperLength = normalized("looperLength");
    controls.looperReverse = value("looperReverse") >= 0.5f;
    controls.looperHalfSpeed = value("looperHalfSpeed") >= 0.5f;
    controls.roomEnabled = isEffectEnabled(EffectModule::room);
    controls.roomMix = normalized("roomMix");
    controls.roomTone = normalized("roomTone");
    controls.roomReverb = normalized("roomReverb");
    controls.roomDistance = normalized("roomDistance");
    controls.headphonesEnabled = isEffectEnabled(EffectModule::headphones);
    controls.headphonesMix = normalized("headphonesMix");
    controls.headphonesBandLimit = normalized("headphonesBandLimit");
    controls.headphonesSaturation = normalized("headphonesSaturation");
    controls.headphonesWidth = normalized("headphonesWidth");
    controls.baseEnabled = isEffectEnabled(EffectModule::base);
    controls.baseMix = normalized("baseMix");
    controls.baseReverb = normalized("baseReverb");
    controls.baseDelay = normalized("baseDelay");
    controls.baseChorus = normalized("baseChorus");
    controls.baseFilter = normalized("baseFilter");
    controls.baseVolume = normalized("baseVolume");
    return controls;
}

int DDIEGO_Y2K_FXAudioProcessor::getEqProfile() const noexcept
{
    return juce::roundToInt(parameters.getParameter("eqProfile")->getValue() * 5.0f);
}

bool DDIEGO_Y2K_FXAudioProcessor::isEqEnabled() const noexcept
{
    return parameters.getRawParameterValue("eqEnabled")->load() >= 0.5f;
}

void DDIEGO_Y2K_FXAudioProcessor::setEqProfile(int profile)
{
    const auto selectedProfile = juce::jlimit(0, 5, profile);
    if (auto* parameter = parameters.getParameter("eqProfile"))
    {
        parameter->beginChangeGesture();
        parameter->setValueNotifyingHost(static_cast<float>(selectedProfile) / 5.0f);
        parameter->endChangeGesture();
    }
    if (selectedProfile > 0 && !isEqEnabled())
        setEqEnabled(true);
    markPresetModified();
}

void DDIEGO_Y2K_FXAudioProcessor::setEqEnabled(bool enabled)
{
    if (auto* parameter = parameters.getParameter("eqEnabled"))
    {
        parameter->beginChangeGesture();
        parameter->setValueNotifyingHost(enabled ? 1.0f : 0.0f);
        parameter->endChangeGesture();
    }
    markPresetModified();
}

int DDIEGO_Y2K_FXAudioProcessor::getThemeIndex() const noexcept
{
    return juce::roundToInt(parameters.getParameter("theme")->getValue() * 3.0f);
}

void DDIEGO_Y2K_FXAudioProcessor::setThemeIndex(int theme)
{
    if (auto* parameter = parameters.getParameter("theme"))
    {
        parameter->beginChangeGesture();
        parameter->setValueNotifyingHost(
            static_cast<float>(juce::jlimit(0, 3, theme)) / 3.0f);
        parameter->endChangeGesture();
    }
}

void DDIEGO_Y2K_FXAudioProcessor::setNormalizedParameter(
    const char* parameterId, float value, bool notifyHost)
{
    if (auto* parameter = parameters.getParameter(parameterId))
    {
        if (notifyHost)
            parameter->setValueNotifyingHost(clamp01(value));
        else
            parameter->setValue(clamp01(value));
    }
}

DDIEGO_Y2K_FXAudioProcessor::PresetSnapshot
DDIEGO_Y2K_FXAudioProcessor::capturePresetSnapshot() const
{
    PresetSnapshot snapshot {};
    for (size_t i = 0; i < presetParameterIds.size(); ++i)
    {
        if (const auto* parameter = parameters.getParameter(presetParameterIds[i]))
            snapshot[i] = parameter->getValue();
    }
    return snapshot;
}

void DDIEGO_Y2K_FXAudioProcessor::applyPresetSnapshot(const PresetSnapshot& snapshot)
{
    for (size_t i = 0; i < presetParameterIds.size(); ++i)
    {
        if (auto* parameter = parameters.getParameter(presetParameterIds[i]))
        {
            parameter->beginChangeGesture();
            parameter->setValueNotifyingHost(clamp01(snapshot[i]));
            parameter->endChangeGesture();
        }
    }
}

bool DDIEGO_Y2K_FXAudioProcessor::applyPreset(int index)
{
    PresetSnapshot snapshot {};
    int presetIndex = index;
    if (index >= 0 && index < factoryPresetCount)
    {
        for (size_t i = 0; i < presetParameterIds.size(); ++i)
            if (const auto* parameter = parameters.getParameter(presetParameterIds[i]))
                snapshot[i] = parameter->getDefaultValue();

        const auto& recipe = presetRecipes[static_cast<size_t>(index)];
        const auto setSnapshot = [&snapshot](const char* id, float value)
        {
            for (size_t i = 0; i < presetParameterIds.size(); ++i)
                if (juce::String(presetParameterIds[i]) == id)
                {
                    snapshot[i] = clamp01(value);
                    return;
                }
        };
        const auto applyEffectValues = [&setSnapshot](int effect,
                                                       const std::array<float, 6>& values)
        {
            if (effect < 0 || effect > 4)
                return;
            const std::array<const char*, 5> enabledIds {{
                "batteryEnabled", "looperEnabled", "roomEnabled", "headphonesEnabled", "baseEnabled"
            }};
            setSnapshot(enabledIds[static_cast<size_t>(effect)], 1.0f);
            const auto counts = std::array<int, 5> {{ 4, 4, 4, 4, 6 }};
            const std::array<std::array<const char*, 6>, 5> controlIds {{
                {{ "batteryMix", "batterySlowdown", "batteryPitchInstability", "batteryBitCrush", "", "" }},
                {{ "looperMix", "looperLength", "looperReverse", "looperHalfSpeed", "", "" }},
                {{ "roomMix", "roomTone", "roomReverb", "roomDistance", "", "" }},
                {{ "headphonesMix", "headphonesBandLimit", "headphonesSaturation", "headphonesWidth", "", "" }},
                {{ "baseMix", "baseReverb", "baseDelay", "baseChorus", "baseFilter", "baseVolume" }}
            }};
            for (int i = 0; i < counts[static_cast<size_t>(effect)]; ++i)
                setSnapshot(controlIds[static_cast<size_t>(effect)][static_cast<size_t>(i)],
                            values[static_cast<size_t>(i)]);
        };

        setSnapshot("eqEnabled", recipe.eqProfile == 0 ? 0.0f : 1.0f);
        setSnapshot("eqProfile", static_cast<float>(recipe.eqProfile) / 5.0f);
        setSnapshot("theme", parameters.getParameter("theme")->getValue());
        applyEffectValues(recipe.firstEffect, recipe.firstValues);
        applyEffectValues(recipe.secondEffect, recipe.secondValues);
        applyPresetSnapshot(snapshot);
    }
    else if (index >= factoryPresetCount && index < factoryPresetCount + userPresetCount)
    {
        const auto slot = index - factoryPresetCount;
        juce::ValueTree saved;
        {
            const juce::ScopedLock lock(presetLock);
            saved = userData.getChildWithName(presetChildName(slot));
        }
        if (!saved.isValid())
            return false;

        for (size_t i = 0; i < presetParameterIds.size(); ++i)
        {
            const auto property = snapshotProperty(static_cast<int>(i));
            snapshot[i] = static_cast<float>(saved.getProperty(property, 0.0f));
        }
        applyPresetSnapshot(snapshot);
    }
    else
    {
        return false;
    }

    setCurrentPresetIndex(presetIndex);
    {
        const juce::ScopedLock lock(presetLock);
        randomUndoAvailable = false;
    }
    return true;
}

void DDIEGO_Y2K_FXAudioProcessor::saveUserPreset(int slot)
{
    if (slot < 0 || slot >= userPresetCount)
        return;

    const auto snapshot = capturePresetSnapshot();
    const auto childName = presetChildName(slot);
    juce::ValueTree saved(childName);
    for (size_t i = 0; i < snapshot.size(); ++i)
        saved.setProperty(snapshotProperty(static_cast<int>(i)), snapshot[i], nullptr);

    {
        const juce::ScopedLock lock(presetLock);
        const auto existing = userData.getChildWithName(childName);
        if (existing.isValid())
            userData.removeChild(existing, nullptr);
        userData.addChild(saved, -1, nullptr);
    }
    setCurrentPresetIndex(factoryPresetCount + slot);
}

bool DDIEGO_Y2K_FXAudioProcessor::isUserPresetSaved(int slot) const
{
    if (slot < 0 || slot >= userPresetCount)
        return false;
    const juce::ScopedLock lock(presetLock);
    return userData.getChildWithName(presetChildName(slot)).isValid();
}

juce::String DDIEGO_Y2K_FXAudioProcessor::getPresetName(int index) const
{
    if (index >= 0 && index < factoryPresetCount)
        return presetRecipes[static_cast<size_t>(index)].name;
    if (index >= factoryPresetCount && index < factoryPresetCount + userPresetCount)
    {
        const auto slot = index - factoryPresetCount;
        return isUserPresetSaved(slot)
            ? "Utente " + juce::String(slot + 1)
            : "Slot utente " + juce::String(slot + 1);
    }
    return "Preset";
}

int DDIEGO_Y2K_FXAudioProcessor::getCurrentPresetIndex() const noexcept
{
    return currentPresetIndex.load();
}

juce::String DDIEGO_Y2K_FXAudioProcessor::getCurrentPresetName() const
{
    const auto index = getCurrentPresetIndex();
    return index < 0 ? "Manuale" : getPresetName(index);
}

bool DDIEGO_Y2K_FXAudioProcessor::isPresetFavorite(int index) const
{
    if (index < 0 || index >= factoryPresetCount + userPresetCount)
        return false;
    const juce::ScopedLock lock(presetLock);
    return static_cast<bool>(userData.getProperty("favorite" + juce::String(index), false));
}

void DDIEGO_Y2K_FXAudioProcessor::setPresetFavorite(int index, bool favorite)
{
    if (index < 0 || index >= factoryPresetCount + userPresetCount)
        return;
    const juce::ScopedLock lock(presetLock);
    userData.setProperty("favorite" + juce::String(index), favorite, nullptr);
}

void DDIEGO_Y2K_FXAudioProcessor::randomizeSound()
{
    {
        const juce::ScopedLock lock(presetLock);
        randomUndoSnapshot = capturePresetSnapshot();
        randomUndoPresetIndex = currentPresetIndex.load();
        randomUndoAvailable = true;
    }

    const auto current = currentPresetIndex.load();
    auto choice = juce::Random::getSystemRandom().nextInt(factoryPresetCount);
    if (choice == current)
        choice = (choice + 1) % factoryPresetCount;
    applyPreset(choice);
    {
        const juce::ScopedLock lock(presetLock);
        randomUndoAvailable = true;
    }
}

bool DDIEGO_Y2K_FXAudioProcessor::undoRandomization()
{
    PresetSnapshot snapshot {};
    int previousPreset = -1;
    {
        const juce::ScopedLock lock(presetLock);
        if (!randomUndoAvailable)
            return false;
        snapshot = randomUndoSnapshot;
        previousPreset = randomUndoPresetIndex;
        randomUndoAvailable = false;
    }
    applyPresetSnapshot(snapshot);
    setCurrentPresetIndex(previousPreset);
    return true;
}

bool DDIEGO_Y2K_FXAudioProcessor::canUndoRandomization() const
{
    const juce::ScopedLock lock(presetLock);
    return randomUndoAvailable;
}

void DDIEGO_Y2K_FXAudioProcessor::markPresetModified()
{
    setCurrentPresetIndex(-1);
}

void DDIEGO_Y2K_FXAudioProcessor::setCurrentPresetIndex(int index)
{
    currentPresetIndex.store(index);
    const juce::ScopedLock lock(presetLock);
    userData.setProperty("currentPreset", index, nullptr);
}

float DDIEGO_Y2K_FXAudioProcessor::getCurrentBpm() const noexcept
{
    return currentBpm.load();
}

uint32_t DDIEGO_Y2K_FXAudioProcessor::getActiveEffectsMask() const noexcept
{
    return activeEffectsMask.load();
}

float DDIEGO_Y2K_FXAudioProcessor::getWaveformSample(int index) const noexcept
{
    if (index < 0 || index >= 32)
        return 0.0f;
    return waveformSamples[static_cast<size_t>(index)].load();
}

void DDIEGO_Y2K_FXAudioProcessor::getStateInformation(juce::MemoryBlock& destData)
{
    auto state = parameters.copyState();
    {
        const juce::ScopedLock lock(presetLock);
        state.addChild(userData.createCopy(), -1, nullptr);
        state.setProperty("activePreset", currentPresetIndex.load(), nullptr);
    }
    if (auto xml = state.createXml())
        copyXmlToBinary(*xml, destData);
}

void DDIEGO_Y2K_FXAudioProcessor::setStateInformation(const void* data, int sizeInBytes)
{
    if (auto xml = getXmlFromBinary(data, sizeInBytes))
    {
        if (!xml->hasTagName(parameters.state.getType()))
            return;

        auto restored = juce::ValueTree::fromXml(*xml);
        const auto savedUserData = restored.getChildWithName("USER_DATA");
        {
            const juce::ScopedLock lock(presetLock);
            userData = savedUserData.isValid()
                ? savedUserData.createCopy() : juce::ValueTree("USER_DATA");
            currentPresetIndex.store(static_cast<int>(userData.getProperty(
                "currentPreset", restored.getProperty("activePreset", -1))));
        }
        if (savedUserData.isValid())
            restored.removeChild(savedUserData, nullptr);
        parameters.replaceState(restored);
    }
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new DDIEGO_Y2K_FXAudioProcessor();
}
