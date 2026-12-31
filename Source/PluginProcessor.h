#pragma once
#include <JuceHeader.h>
#include "BatteryDegradation.h"
#include "EffectSuite.h"
#include "GranularEngine.h"
#include "ChopperEngine.h"

#include <array>
#include <atomic>
#include <cstdint>

class DDIEGO_Y2K_FXAudioProcessor : public juce::AudioProcessor
{
public:
    enum class BatteryControl
    {
        mix,
        slowdown,
        pitchInstability,
        bitCrush
    };

    enum class EffectModule
    {
        battery,
        looper,
        room,
        headphones,
        base
    };

    static constexpr int factoryPresetCount = 20;
    static constexpr int userPresetCount = 4;

    DDIEGO_Y2K_FXAudioProcessor();
    ~DDIEGO_Y2K_FXAudioProcessor() override = default;

    void prepareToPlay(double sampleRate, int samplesPerBlock) override;
    void releaseResources() override;
    bool isBusesLayoutSupported(const BusesLayout& layouts) const override;
    void processBlock(juce::AudioBuffer<float>&, juce::MidiBuffer&) override;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return JucePlugin_Name; }
    bool acceptsMidi() const override { return true; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 16.0; }

    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram(int) override {}
    const juce::String getProgramName(int) override { return {}; }
    void changeProgramName(int, const juce::String&) override {}

    bool isGloballyBypassed() const noexcept;
    void setGloballyBypassed(bool shouldBypass);
    void addBypassListener(juce::AudioProcessorValueTreeState::Listener*);
    void removeBypassListener(juce::AudioProcessorValueTreeState::Listener*);
    bool isBatteryEnabled() const noexcept;
    void setBatteryEnabled(bool shouldEnable);
    float getBatteryControl(BatteryControl) const noexcept;
    void setBatteryControl(BatteryControl, float normalizedValue);
    void beginBatteryControlGesture(BatteryControl);
    void endBatteryControlGesture(BatteryControl);
    void addBatteryListener(juce::AudioProcessorValueTreeState::Listener*);
    void removeBatteryListener(juce::AudioProcessorValueTreeState::Listener*);

    int getEffectControlCount(EffectModule) const noexcept;
    juce::String getEffectControlName(EffectModule, int controlIndex) const;
    juce::String getEffectControlText(EffectModule, int controlIndex) const;
    bool isEffectControlToggle(EffectModule, int controlIndex) const noexcept;
    bool isEffectControlChoice(EffectModule, int controlIndex) const noexcept;
    float getEffectControlValue(EffectModule, int controlIndex) const noexcept;
    void setEffectControlValue(EffectModule, int controlIndex, float normalizedValue);
    bool isEffectEnabled(EffectModule) const noexcept;
    void setEffectEnabled(EffectModule, bool enabled);
    void beginEffectControlGesture(EffectModule, int controlIndex);
    void endEffectControlGesture(EffectModule, int controlIndex);
    EffectSuite::Controls getEffectSuiteControls() const;

    int getEqProfile() const noexcept;
    bool isEqEnabled() const noexcept;
    void setEqProfile(int profile);
    void setEqEnabled(bool enabled);
    int getThemeIndex() const noexcept;
    void setThemeIndex(int theme);

    bool applyPreset(int index);
    void saveUserPreset(int slot);
    bool isUserPresetSaved(int slot) const;
    juce::String getPresetName(int index) const;
    int getCurrentPresetIndex() const noexcept;
    juce::String getCurrentPresetName() const;
    bool isPresetFavorite(int index) const;
    void setPresetFavorite(int index, bool favorite);
    void randomizeSound();
    bool undoRandomization();
    bool canUndoRandomization() const;
    void markPresetModified();

    float getCurrentBpm() const noexcept;
    uint32_t getActiveEffectsMask() const noexcept;
    float getWaveformSample(int index) const noexcept;

    void getStateInformation(juce::MemoryBlock&) override;
    void setStateInformation(const void*, int) override;

private:
    static constexpr size_t presetParameterCount = 30;
    using PresetSnapshot = std::array<float, presetParameterCount>;

    static juce::AudioProcessorValueTreeState::ParameterLayout createParameterLayout();
    const char* getEffectControlId(EffectModule, int controlIndex) const noexcept;
    const char* getEffectEnabledId(EffectModule) const noexcept;
    void setNormalizedParameter(const char* parameterId, float value, bool notifyHost);
    PresetSnapshot capturePresetSnapshot() const;
    void applyPresetSnapshot(const PresetSnapshot&);
    void setCurrentPresetIndex(int index);

    juce::AudioProcessorValueTreeState parameters;
    BatteryDegradation batteryDegradation;
    EffectSuite effectSuite;
    GranularEngine granular;
    ChopperEngine chopper;
    mutable juce::CriticalSection presetLock;
    juce::ValueTree userData { "USER_DATA" };
    PresetSnapshot randomUndoSnapshot {};
    bool randomUndoAvailable = false;
    int randomUndoPresetIndex = -1;
    std::atomic<int> currentPresetIndex { -1 };
    std::atomic<float> currentBpm { 0.0f };
    std::atomic<uint32_t> activeEffectsMask { 0 };
    std::array<std::atomic<float>, 32> waveformSamples {};
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(DDIEGO_Y2K_FXAudioProcessor)
};
