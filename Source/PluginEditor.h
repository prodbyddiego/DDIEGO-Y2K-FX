#pragma once

#include <JuceHeader.h>
#include "PluginProcessor.h"

class DDIEGO_Y2K_FXAudioProcessorEditor : public juce::AudioProcessorEditor,
                                          private juce::Timer,
                                          private juce::AudioProcessorValueTreeState::Listener,
                                          private juce::AsyncUpdater
{
public:
    explicit DDIEGO_Y2K_FXAudioProcessorEditor(DDIEGO_Y2K_FXAudioProcessor&);
    ~DDIEGO_Y2K_FXAudioProcessorEditor() override;

    void paint(juce::Graphics&) override;
    void resized() override;
    void mouseDown(const juce::MouseEvent&) override;
    void mouseDoubleClick(const juce::MouseEvent&) override;
    void mouseDrag(const juce::MouseEvent&) override;
    void mouseUp(const juce::MouseEvent&) override;
    void mouseWheelMove(const juce::MouseEvent&, const juce::MouseWheelDetails&) override;
    bool keyPressed(const juce::KeyPress&) override;

private:
    enum class Screen
    {
        menu,
        eq,
        effects,
        random,
        playing,
        themes,
        effectControls
    };

    enum class PadAction
    {
        none,
        menu,
        previous,
        next,
        play,
        okay
    };

    void timerCallback() override;
    void parameterChanged(const juce::String&, float) override;
    void handleAsyncUpdate() override;
    void drawDevice(juce::Graphics&);
    void drawPad(juce::Graphics&);
    void drawScreen(juce::Graphics&, Screen, float horizontalOffset);
    void drawMenuScreen(juce::Graphics&);
    void drawDetailScreen(juce::Graphics&, Screen);
    void drawEffectsListScreen(juce::Graphics&);
    void drawEffectControlScreen(juce::Graphics&);
    void drawPresetScreen(juce::Graphics&);
    void drawRandomScreen(juce::Graphics&);
    void drawPlayingScreen(juce::Graphics&);
    void drawThemesScreen(juce::Graphics&);
    void drawStatusBar(juce::Graphics&);
    void startScreenTransition(Screen, float direction);
    void changeSelection(int delta);
    void changeEffectControlValue(float delta);
    void selectTheme(int index);
    void enterSelection();
    void goBack();
    void activate(PadAction);
    juce::Colour themeAccent() const;
    void updateScale();
    juce::Point<float> toDesignPoint(juce::Point<int>) const;
    int menuRowAt(juce::Point<float>) const;
    int effectRowAt(juce::Point<float>) const;
    int effectControlRowAt(juce::Point<float>) const;
    int presetRowAt(juce::Point<float>) const;
    int themeSwatchAt(juce::Point<float>) const;
    PadAction padActionAt(juce::Point<float>) const;

    DDIEGO_Y2K_FXAudioProcessor& processor;

    Screen currentScreen = Screen::menu;
    Screen previousScreen = Screen::menu;
    int selectedMenuIndex = 0;
    int selectedEffectIndex = 0;
    int selectedEffectControlIndex = 0;
    int activeGestureEffectIndex = -1;
    int activeGestureControlIndex = -1;
    int selectedPresetIndex = 0;
    int selectedThemeIndex = 0;
    PadAction pressedAction = PadAction::none;
    bool transitionActive = false;
    bool controlValueDragging = false;
    float transitionDirection = 1.0f;
    double transitionStartMs = 0.0;
    float scale = 1.0f;
    float offsetX = 0.0f;
    float offsetY = 0.0f;
    bool dialDragging = false;
    float lastDialAngle = 0.0f;
    float dialAngleRemainder = 0.0f;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(DDIEGO_Y2K_FXAudioProcessorEditor)
};
