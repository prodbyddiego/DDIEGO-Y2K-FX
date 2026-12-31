#include "PluginEditor.h"

#include <array>
#include <cmath>

namespace
{
constexpr float designWidth = 420.0f;
constexpr float designHeight = 700.0f;
constexpr float transitionDurationMs = 150.0f;
constexpr float padCentreX = 210.0f;
constexpr float padCentreY = 526.0f;
constexpr int visiblePresetRows = 5;
constexpr float presetRowHeight = 38.0f;

const juce::Colour ink { 0xff10212b };
const juce::Colour lcdText { 0xffe7f6fb };
const juce::Colour lcdMuted { 0xff8daab7 };

struct MenuEntry
{
    const char* title;
    const char* count;
    const char* description;
    const char* stage;
};

constexpr std::array<MenuEntry, 5> menuEntries {{
    { "Preset EQ", "20 SUONI", "Preset completi e sei curve EQ", "20 FACTORY · 4 UTENTE" },
    { "Effetti", "05 MODULI", "Controlli automatizzabili e in tempo reale", "TUTTI DISPONIBILI" },
    { "Casuale", "IDEA RAPIDE", "Combinazioni curate, sempre annullabili", "GENERA · ANNULLA" },
    { "In riproduzione", "PLAYER", "Forma d'onda e stato della sessione", "BPM · EFFETTI ATTIVI" },
    { "Temi", "04 FINITURE", "Quattro finiture selezionabili e salvate", "ARGENTO · NERO · BLU · ROSA" }
}};

constexpr std::array<const char*, 5> effectNames {{
    "Batteria Scarica", "Looper", "Stanza Accanto", "Auricolari", "Base"
}};

juce::Rectangle<float> designBounds(float x, float y, float width, float height)
{
    return { x, y, width, height };
}
}

DDIEGO_Y2K_FXAudioProcessorEditor::DDIEGO_Y2K_FXAudioProcessorEditor(
    DDIEGO_Y2K_FXAudioProcessor& p)
    : AudioProcessorEditor(&p), processor(p)
{
    setSize(static_cast<int>(designWidth), static_cast<int>(designHeight));
    setResizable(true, true);
    setResizeLimits(300, 500, 720, 1200);
    if (auto* constrainer = getConstrainer())
        constrainer->setFixedAspectRatio(designWidth / designHeight);
    setWantsKeyboardFocus(true);
    selectedThemeIndex = processor.getThemeIndex();
    processor.addBypassListener(this);
    processor.addBatteryListener(this);
    startTimerHz(30);
}

DDIEGO_Y2K_FXAudioProcessorEditor::~DDIEGO_Y2K_FXAudioProcessorEditor()
{
    if (activeGestureEffectIndex >= 0 && activeGestureControlIndex >= 0)
        processor.endEffectControlGesture(
            static_cast<DDIEGO_Y2K_FXAudioProcessor::EffectModule>(
                activeGestureEffectIndex),
            activeGestureControlIndex);
    processor.removeBypassListener(this);
    processor.removeBatteryListener(this);
    cancelPendingUpdate();
    stopTimer();
}

void DDIEGO_Y2K_FXAudioProcessorEditor::paint(juce::Graphics& g)
{
    g.fillAll(juce::Colour(0xff141b20));
    g.addTransform(juce::AffineTransform(scale, 0.0f, offsetX,
                                         0.0f, scale, offsetY));

    drawDevice(g);

    const auto elapsed = juce::Time::getMillisecondCounterHiRes() - transitionStartMs;
    const auto linearProgress = transitionActive
        ? juce::jlimit(0.0f, 1.0f, static_cast<float>(elapsed / transitionDurationMs))
        : 1.0f;
    const auto progress = 1.0f - std::pow(1.0f - linearProgress, 3.0f);

    g.saveState();
    g.reduceClipRegion(juce::Rectangle<int>(39, 40, 342, 300));
    if (transitionActive)
    {
        const auto travel = 344.0f * progress;
        drawScreen(g, previousScreen, -transitionDirection * travel);
        drawScreen(g, currentScreen, transitionDirection * (344.0f - travel));
    }
    else
    {
        drawScreen(g, currentScreen, 0.0f);
    }
    g.restoreState();

    g.saveState();
    g.reduceClipRegion(juce::Rectangle<int>(39, 40, 342, 300));
    juce::Path glassReflection;
    glassReflection.startNewSubPath(48.0f, 43.0f);
    glassReflection.cubicTo(115.0f, 36.0f, 196.0f, 40.0f, 276.0f, 45.0f);
    glassReflection.lineTo(242.0f, 57.0f);
    glassReflection.cubicTo(166.0f, 51.0f, 106.0f, 53.0f, 45.0f, 61.0f);
    glassReflection.closeSubPath();
    g.setColour(juce::Colour(0xffffffff).withAlpha(0.055f));
    g.fillPath(glassReflection);
    g.restoreState();

    drawPad(g);

    g.setColour(juce::Colour(0xff525b61).withAlpha(0.72f));
    g.setFont(juce::Font(8.0f, juce::Font::bold));
    g.drawText("DDIEGO  /  Y2K FX", 119, 681, 182, 12, juce::Justification::centred);
}

void DDIEGO_Y2K_FXAudioProcessorEditor::resized()
{
    updateScale();
}

void DDIEGO_Y2K_FXAudioProcessorEditor::mouseDown(const juce::MouseEvent& event)
{
    grabKeyboardFocus();
    const auto point = toDesignPoint(event.getPosition());

    if (const auto row = effectControlRowAt(point); row >= 0)
    {
        selectedEffectControlIndex = row;
        const auto effect = static_cast<DDIEGO_Y2K_FXAudioProcessor::EffectModule>(
            selectedEffectIndex);
        if (row == 0)
        {
            processor.setEffectEnabled(effect, !processor.isEffectEnabled(effect));
        }
        else if (processor.isEffectControlToggle(effect, row - 1))
        {
            const auto value = processor.getEffectControlValue(effect, row - 1);
            processor.beginEffectControlGesture(effect, row - 1);
            processor.setEffectControlValue(effect, row - 1, value >= 0.5f ? 0.0f : 1.0f);
            processor.endEffectControlGesture(effect, row - 1);
        }
        else if (processor.isEffectControlChoice(effect, row - 1))
        {
            changeEffectControlValue(1.0f);
        }
        else if (point.x >= 198.0f && point.x <= 308.0f)
        {
            controlValueDragging = true;
            activeGestureEffectIndex = selectedEffectIndex;
            activeGestureControlIndex = row - 1;
            processor.beginEffectControlGesture(effect, row - 1);
            changeEffectControlValue((point.x - 200.0f) / 108.0f
                                     - processor.getEffectControlValue(effect, row - 1));
        }
        repaint();
        return;
    }

    if (const auto row = effectRowAt(point); row >= 0)
    {
        selectedEffectIndex = row;
        repaint();
        return;
    }

    if (const auto row = presetRowAt(point); row >= 0)
    {
        selectedPresetIndex = row;
        repaint();
        return;
    }

    if (const auto theme = themeSwatchAt(point); theme >= 0)
    {
        selectTheme(theme);
        return;
    }

    if (currentScreen == Screen::random)
    {
        if (designBounds(63.0f, 247.0f, 132.0f, 36.0f).contains(point.x, point.y))
        {
            processor.randomizeSound();
            repaint();
            return;
        }
        if (designBounds(217.0f, 247.0f, 132.0f, 36.0f).contains(point.x, point.y))
        {
            processor.undoRandomization();
            repaint();
            return;
        }
    }

    if (const auto row = menuRowAt(point); row >= 0)
    {
        selectedMenuIndex = row;
        repaint();
        return;
    }

    pressedAction = padActionAt(point);
    if (pressedAction != PadAction::none)
    {
        activate(pressedAction);
        repaint();
        return;
    }

    const auto dx = point.x - padCentreX;
    const auto dy = point.y - padCentreY;
    const auto radius = std::sqrt(dx * dx + dy * dy);
    if (radius > 50.0f && radius < 130.0f)
    {
        dialDragging = true;
        lastDialAngle = std::atan2(dy, dx);
        dialAngleRemainder = 0.0f;
        if (currentScreen == Screen::effectControls && selectedEffectControlIndex > 0)
        {
            activeGestureEffectIndex = selectedEffectIndex;
            activeGestureControlIndex = selectedEffectControlIndex - 1;
            processor.beginEffectControlGesture(
                static_cast<DDIEGO_Y2K_FXAudioProcessor::EffectModule>(selectedEffectIndex),
                activeGestureControlIndex);
        }
    }
}

void DDIEGO_Y2K_FXAudioProcessorEditor::mouseDoubleClick(const juce::MouseEvent& event)
{
    const auto point = toDesignPoint(event.getPosition());
    if (menuRowAt(point) >= 0 || effectRowAt(point) >= 0 || presetRowAt(point) >= 0)
        enterSelection();
}

void DDIEGO_Y2K_FXAudioProcessorEditor::mouseDrag(const juce::MouseEvent& event)
{
    const auto point = toDesignPoint(event.getPosition());
    if (controlValueDragging)
    {
        const auto effect = static_cast<DDIEGO_Y2K_FXAudioProcessor::EffectModule>(
            activeGestureEffectIndex);
        changeEffectControlValue((point.x - 200.0f) / 108.0f
                                 - processor.getEffectControlValue(
                                     effect, activeGestureControlIndex));
        return;
    }

    if (!dialDragging)
        return;

    const auto angle = std::atan2(point.y - padCentreY, point.x - padCentreX);
    auto delta = angle - lastDialAngle;
    if (delta > juce::MathConstants<float>::pi)
        delta -= juce::MathConstants<float>::twoPi;
    else if (delta < -juce::MathConstants<float>::pi)
        delta += juce::MathConstants<float>::twoPi;
    lastDialAngle = angle;
    dialAngleRemainder += delta;

    constexpr float stepAngle = 0.48f;
    while (dialAngleRemainder >= stepAngle)
    {
        if (currentScreen == Screen::effectControls)
            changeEffectControlValue(0.01f);
        else if (currentScreen == Screen::themes)
            changeSelection(1);
        else
            changeSelection(1);
        dialAngleRemainder -= stepAngle;
    }
    while (dialAngleRemainder <= -stepAngle)
    {
        if (currentScreen == Screen::effectControls)
            changeEffectControlValue(-0.01f);
        else if (currentScreen == Screen::themes)
            changeSelection(-1);
        else
            changeSelection(-1);
        dialAngleRemainder += stepAngle;
    }
}

void DDIEGO_Y2K_FXAudioProcessorEditor::mouseUp(const juce::MouseEvent&)
{
    if (activeGestureEffectIndex >= 0 && activeGestureControlIndex >= 0)
        processor.endEffectControlGesture(
            static_cast<DDIEGO_Y2K_FXAudioProcessor::EffectModule>(
                activeGestureEffectIndex),
            activeGestureControlIndex);
    activeGestureEffectIndex = -1;
    activeGestureControlIndex = -1;
    dialDragging = false;
    controlValueDragging = false;
    pressedAction = PadAction::none;
    repaint();
}

void DDIEGO_Y2K_FXAudioProcessorEditor::mouseWheelMove(
    const juce::MouseEvent& event, const juce::MouseWheelDetails& wheel)
{
    grabKeyboardFocus();
    if (std::abs(wheel.deltaY) > 0.001f)
    {
        if (currentScreen == Screen::effectControls)
            changeEffectControlValue((wheel.deltaY > 0.0f ? 1.0f : -1.0f) * 0.02f);
        else if (currentScreen == Screen::eq)
            changeSelection(wheel.deltaY > 0.0f ? -1 : 1);
        else if (currentScreen == Screen::themes)
            changeSelection(wheel.deltaY > 0.0f ? -1 : 1);
        else if (currentScreen == Screen::menu || currentScreen == Screen::effects)
            changeSelection(wheel.deltaY > 0.0f ? -1 : 1);
    }
    juce::ignoreUnused(event);
}

bool DDIEGO_Y2K_FXAudioProcessorEditor::keyPressed(const juce::KeyPress& key)
{
    const auto code = key.getKeyCode();
    if (code == juce::KeyPress::upKey)
    {
        if (currentScreen == Screen::menu || currentScreen == Screen::effects
            || currentScreen == Screen::effectControls || currentScreen == Screen::eq
            || currentScreen == Screen::themes)
            changeSelection(-1);
        else
            return false;
    }
    else if (code == juce::KeyPress::downKey)
    {
        if (currentScreen == Screen::menu || currentScreen == Screen::effects
            || currentScreen == Screen::effectControls || currentScreen == Screen::eq
            || currentScreen == Screen::themes)
            changeSelection(1);
        else
            return false;
    }
    else if (code == juce::KeyPress::leftKey)
    {
        if (currentScreen == Screen::effectControls)
            changeEffectControlValue(-0.02f);
        else if (currentScreen == Screen::eq)
            processor.setEqProfile(processor.getEqProfile() - 1);
        else if (currentScreen == Screen::themes)
            changeSelection(-1);
        else if (currentScreen == Screen::menu || currentScreen == Screen::effects)
            changeSelection(-1);
        else
            return false;
    }
    else if (code == juce::KeyPress::rightKey)
    {
        if (currentScreen == Screen::effectControls)
            changeEffectControlValue(0.02f);
        else if (currentScreen == Screen::eq)
            processor.setEqProfile(processor.getEqProfile() + 1);
        else if (currentScreen == Screen::themes)
            changeSelection(1);
        else if (currentScreen == Screen::menu || currentScreen == Screen::effects)
            changeSelection(1);
        else
            return false;
    }
    else if (code == juce::KeyPress::escapeKey || code == juce::KeyPress::backspaceKey)
        goBack();
    else if (code == juce::KeyPress::returnKey || code == juce::KeyPress::spaceKey)
        activate(PadAction::okay);
    else if (key.getTextCharacter() == 'm' || key.getTextCharacter() == 'M')
        activate(PadAction::menu);
    else if (key.getTextCharacter() == 'p' || key.getTextCharacter() == 'P')
        activate(PadAction::play);
    else if (key.getTextCharacter() == 'f' || key.getTextCharacter() == 'F')
    {
        if (currentScreen == Screen::eq)
            processor.setPresetFavorite(selectedPresetIndex,
                !processor.isPresetFavorite(selectedPresetIndex));
        else
            return false;
    }
    else if (key.getTextCharacter() == 's' || key.getTextCharacter() == 'S')
    {
        if (currentScreen != Screen::eq)
            return false;
        int slot = selectedPresetIndex >= DDIEGO_Y2K_FXAudioProcessor::factoryPresetCount
            ? selectedPresetIndex - DDIEGO_Y2K_FXAudioProcessor::factoryPresetCount : -1;
        if (slot < 0)
            for (int i = 0; i < DDIEGO_Y2K_FXAudioProcessor::userPresetCount; ++i)
                if (!processor.isUserPresetSaved(i))
                {
                    slot = i;
                    break;
                }
        if (slot >= 0)
        {
            processor.saveUserPreset(slot);
            selectedPresetIndex = DDIEGO_Y2K_FXAudioProcessor::factoryPresetCount + slot;
        }
        else
            return false;
    }
    else if (key.getTextCharacter() == 'q' || key.getTextCharacter() == 'Q')
    {
        if (currentScreen == Screen::eq)
            processor.setEqProfile((processor.getEqProfile() + 1) % 6);
        else
            return false;
    }
    else if (key.getTextCharacter() == 'u' || key.getTextCharacter() == 'U')
    {
        if (currentScreen == Screen::random)
            processor.undoRandomization();
        else
            return false;
    }
    else
        return false;

    return true;
}

void DDIEGO_Y2K_FXAudioProcessorEditor::timerCallback()
{
    repaint();
    if (transitionActive)
    {
        if (juce::Time::getMillisecondCounterHiRes() - transitionStartMs >= transitionDurationMs)
        {
            transitionActive = false;
            startTimerHz(30);
        }
    }
}

void DDIEGO_Y2K_FXAudioProcessorEditor::parameterChanged(const juce::String&, float)
{
    triggerAsyncUpdate();
}

void DDIEGO_Y2K_FXAudioProcessorEditor::handleAsyncUpdate()
{
    repaint();
}

void DDIEGO_Y2K_FXAudioProcessorEditor::drawDevice(juce::Graphics& g)
{
    const auto theme = processor.getThemeIndex();
    const auto body = designBounds(12.0f, 8.0f, 396.0f, 684.0f);
    juce::Path bodyPath;
    bodyPath.addRoundedRectangle(body, 32.0f);
    juce::DropShadow(juce::Colour(0xb0000000), 18, { 0, 9 })
        .drawForPath(g, bodyPath);

    const auto bodyTop = theme == 1 ? juce::Colour(0xff515a62)
                       : theme == 2 ? juce::Colour(0xffc1dbe4)
                       : theme == 3 ? juce::Colour(0xfff1dce3)
                       : juce::Colour(0xfff1f3f2);
    const auto bodyBottom = theme == 1 ? juce::Colour(0xff20262c)
                          : theme == 2 ? juce::Colour(0xff63859a)
                          : theme == 3 ? juce::Colour(0xffa8798b)
                          : juce::Colour(0xff818a8e);
    g.setGradientFill(juce::ColourGradient(bodyTop, 50.0f, 12.0f,
                                            bodyBottom, 380.0f, 692.0f, false));
    g.fillRoundedRectangle(body, 32.0f);

    g.setColour(juce::Colour(0xffffffff).withAlpha(0.70f));
    g.drawRoundedRectangle(body.reduced(1.5f), 31.0f, 1.0f);
    g.setColour((theme == 1 ? juce::Colour(0xff111820) : juce::Colour(0xff566168))
                    .withAlpha(0.62f));
    g.drawRoundedRectangle(body.reduced(5.0f), 27.0f, 1.0f);

    for (const auto screw : { juce::Point<float>(28.0f, 25.0f), juce::Point<float>(392.0f, 25.0f),
                              juce::Point<float>(28.0f, 674.0f), juce::Point<float>(392.0f, 674.0f) })
    {
        g.setColour(juce::Colour(0xff626c71).withAlpha(0.75f));
        g.fillEllipse(screw.x - 3.0f, screw.y - 3.0f, 6.0f, 6.0f);
        g.setColour(juce::Colour(0xffdce1e1).withAlpha(0.72f));
        g.drawLine(screw.x - 1.4f, screw.y, screw.x + 1.4f, screw.y, 0.7f);
    }

    const auto bezel = designBounds(30.0f, 32.0f, 360.0f, 316.0f);
    juce::Path bezelPath;
    bezelPath.addRoundedRectangle(bezel, 24.0f);
    juce::DropShadow(juce::Colour(0x80000000), 7, { 0, 3 })
        .drawForPath(g, bezelPath);
    g.setGradientFill(juce::ColourGradient(juce::Colour(0xff333b40), 42.0f, 33.0f,
                                            juce::Colour(0xff101619), 367.0f, 344.0f,
                                            false));
    g.fillRoundedRectangle(bezel, 24.0f);
    g.setColour(juce::Colour(0xff3c454a));
    g.drawRoundedRectangle(bezel.reduced(4.0f), 20.0f, 1.0f);

    const auto glass = designBounds(38.0f, 40.0f, 344.0f, 300.0f);
    g.setColour(juce::Colour(0xff07141b));
    g.fillRoundedRectangle(glass, 15.0f);

    g.setColour(juce::Colour(0xff657078).withAlpha(0.50f));
    g.drawLine(54.0f, 363.0f, 366.0f, 363.0f, 1.0f);
    g.setColour(juce::Colour(0xffffffff).withAlpha(0.55f));
    g.drawLine(54.0f, 365.0f, 366.0f, 365.0f, 1.0f);
}

void DDIEGO_Y2K_FXAudioProcessorEditor::drawPad(juce::Graphics& g)
{
    const auto outer = designBounds(77.0f, 393.0f, 266.0f, 266.0f);
    juce::Path outerPath;
    outerPath.addEllipse(outer);
    juce::DropShadow(juce::Colour(0x80000000), 11, { 0, 6 })
        .drawForPath(g, outerPath);

    g.setGradientFill(juce::ColourGradient(juce::Colour(0xfff5f6f4), 154.0f, 405.0f,
                                            juce::Colour(0xff8d979b), 286.0f, 652.0f,
                                            false));
    g.fillEllipse(outer);
    g.setColour(juce::Colour(0xfffafafa).withAlpha(0.85f));
    g.drawEllipse(outer.reduced(1.0f), 1.5f);
    g.setColour(juce::Colour(0xff59646a).withAlpha(0.70f));
    g.drawEllipse(outer.reduced(7.0f), 1.0f);

    const auto pad = designBounds(92.0f, 408.0f, 236.0f, 236.0f);
    g.setGradientFill(juce::ColourGradient(juce::Colour(0xffe5e9e8), 150.0f, 416.0f,
                                            juce::Colour(0xff9da7a9), 285.0f, 645.0f,
                                            false));
    g.fillEllipse(pad);
    g.setColour(juce::Colour(0xff667177).withAlpha(0.78f));
    g.drawEllipse(pad, 1.0f);

    auto drawKey = [this, &g](juce::Rectangle<float> bounds,
                              PadAction action, const char* label)
    {
        const auto isPressed = pressedAction == action;
        const auto faceTop = isPressed ? juce::Colour(0xffa8b2b5) : juce::Colour(0xfff4f5f3);
        const auto faceBottom = isPressed ? juce::Colour(0xffd0d5d4) : juce::Colour(0xffc9d0d0);
        g.setColour(juce::Colour(0x66000000));
        g.fillRoundedRectangle(bounds.translated(0.0f, 2.0f), 9.0f);
        g.setGradientFill(juce::ColourGradient(faceTop, bounds.getX(), bounds.getY(),
                                                faceBottom, bounds.getX(), bounds.getBottom(),
                                                false));
        g.fillRoundedRectangle(bounds, 9.0f);
        g.setColour(juce::Colour(0xffffffff).withAlpha(0.75f));
        g.drawRoundedRectangle(bounds.reduced(0.7f), 8.5f, 1.0f);
        g.setColour(ink.withAlpha(0.80f));
        g.setFont(juce::Font(9.0f, juce::Font::bold));
        g.drawText(label, bounds.toNearestInt(), juce::Justification::centred);
    };

    drawKey(designBounds(174.0f, 417.0f, 72.0f, 34.0f), PadAction::menu, "MENU");
    drawKey(designBounds(91.0f, 506.0f, 63.0f, 40.0f), PadAction::previous, "");
    drawKey(designBounds(266.0f, 506.0f, 63.0f, 40.0f), PadAction::next, "");
    drawKey(designBounds(174.0f, 601.0f, 72.0f, 34.0f), PadAction::play, "");

    auto drawDirection = [&g](float x, float y, bool right)
    {
        const auto direction = right ? 1.0f : -1.0f;
        const auto tipX = x + direction * 5.0f;
        juce::Path arrow;
        arrow.startNewSubPath(tipX, y);
        arrow.lineTo(x - direction * 3.0f, y - 6.0f);
        arrow.lineTo(x - direction * 3.0f, y + 6.0f);
        arrow.closeSubPath();
        g.setColour(ink.withAlpha(0.82f));
        g.fillPath(arrow);
        g.drawLine(x - direction * 7.0f, y - 5.0f, x - direction * 7.0f, y + 5.0f, 1.7f);
    };
    drawDirection(122.0f, 526.0f, false);
    drawDirection(298.0f, 526.0f, true);

    const auto isBypassed = processor.isGloballyBypassed();
    if (isBypassed)
    {
        juce::Path play;
        play.addTriangle(198.0f, 610.0f, 198.0f, 626.0f, 212.0f, 618.0f);
        g.setColour(ink.withAlpha(0.84f));
        g.fillPath(play);
    }
    else
    {
        g.setColour(ink.withAlpha(0.84f));
        g.fillRect(195.0f, 611.0f, 5.0f, 14.0f);
        g.fillRect(207.0f, 611.0f, 5.0f, 14.0f);
    }

    const auto centrePressed = pressedAction == PadAction::okay;
    g.setColour(juce::Colour(0x68000000));
    g.fillEllipse(174.0f, 491.0f, 72.0f, 72.0f);
    g.setGradientFill(juce::ColourGradient(
        centrePressed ? juce::Colour(0xff83d9f7) : juce::Colour(0xffd9f2fb), 185.0f, 496.0f,
        centrePressed ? juce::Colour(0xff5db7db) : juce::Colour(0xff9dd8ec), 232.0f, 559.0f,
        false));
    g.fillEllipse(174.0f, 489.0f, 72.0f, 72.0f);
    g.setColour(juce::Colour(0xffffffff).withAlpha(0.75f));
    g.drawEllipse(174.8f, 489.8f, 70.4f, 70.4f, 1.0f);
    g.setColour(ink.withAlpha(0.90f));
    g.setFont(juce::Font(10.0f, juce::Font::bold));
    g.drawText("OK", 174, 489, 72, 72, juce::Justification::centred);

    g.setColour(juce::Colour(0xff546168).withAlpha(0.84f));
    g.fillEllipse(205.0f, 378.0f, 10.0f, 4.0f);
    g.fillEllipse(205.0f, 665.0f, 10.0f, 4.0f);
}

void DDIEGO_Y2K_FXAudioProcessorEditor::drawScreen(
    juce::Graphics& g, Screen screen, float horizontalOffset)
{
    g.saveState();
    g.addTransform(juce::AffineTransform::translation(horizontalOffset, 0.0f));

    g.setGradientFill(juce::ColourGradient(juce::Colour(0xff10232e), 40.0f, 43.0f,
                                            juce::Colour(0xff07131b), 370.0f, 342.0f,
                                            false));
    g.fillRoundedRectangle(38.0f, 40.0f, 344.0f, 300.0f, 15.0f);
    g.setColour(juce::Colour(0xffb8ebf9).withAlpha(0.16f));
    g.drawRoundedRectangle(38.5f, 40.5f, 343.0f, 299.0f, 14.5f, 1.0f);

    drawStatusBar(g);
    if (screen == Screen::menu)
        drawMenuScreen(g);
    else if (screen == Screen::effects)
        drawEffectsListScreen(g);
    else if (screen == Screen::effectControls)
        drawEffectControlScreen(g);
    else
        drawDetailScreen(g, screen);

    g.setColour(juce::Colour(0xffc5e8f4).withAlpha(0.34f));
    g.drawLine(49.0f, 320.0f, 371.0f, 320.0f, 1.0f);
    g.setColour(lcdMuted);
    g.setFont(juce::Font(8.0f, juce::Font::bold));
    const auto footer = screen == Screen::menu ? "SU / GIU · SELEZIONA · OK"
                      : screen == Screen::effects ? "SU / GIU · SCEGLI · OK"
                      : screen == Screen::effectControls ? "ROTELLA / FRECCE · REGOLA · MENU"
                      : screen == Screen::eq ? "SU / GIU · OK APPLICA · F PREFERITO · Q EQ"
                      : screen == Screen::random ? "OK GENERA · U ANNULLA"
                      : screen == Screen::themes ? "SU / GIU · SCEGLI FINITURA"
                      : "MENU · INDIETRO";
    g.drawText(footer, 52, 324, 312, 12, juce::Justification::centred);
    g.restoreState();
}

void DDIEGO_Y2K_FXAudioProcessorEditor::drawStatusBar(juce::Graphics& g)
{
    const auto lcdBlue = themeAccent();
    g.setColour(lcdText);
    g.setFont(juce::Font(10.0f, juce::Font::bold));
    g.drawText("DDIEGO  /  Y2K FX", 51, 49, 170, 17, juce::Justification::left);

    g.setColour(lcdBlue);
    if (processor.isGloballyBypassed())
    {
        g.drawLine(238.0f, 53.0f, 238.0f, 62.0f, 2.2f);
        g.drawLine(244.0f, 53.0f, 244.0f, 62.0f, 2.2f);
        g.setColour(lcdMuted);
        g.setFont(juce::Font(7.0f, juce::Font::bold));
        g.drawText("BYPASS", 249, 51, 43, 14, juce::Justification::left);
    }
    else
    {
        juce::Path play;
        play.addTriangle(236.0f, 52.0f, 236.0f, 63.0f, 246.0f, 57.5f);
        g.fillPath(play);
        g.setColour(lcdMuted);
        g.setFont(juce::Font(7.0f, juce::Font::bold));
        g.drawText("ATTIVO", 249, 51, 43, 14, juce::Justification::left);
    }

    const auto enabled = processor.isBatteryEnabled() && !processor.isGloballyBypassed();
    const auto intensity = enabled
        ? processor.getBatteryControl(DDIEGO_Y2K_FXAudioProcessor::BatteryControl::mix)
            * juce::jmax(
                processor.getBatteryControl(DDIEGO_Y2K_FXAudioProcessor::BatteryControl::slowdown),
                juce::jmax(
                    processor.getBatteryControl(DDIEGO_Y2K_FXAudioProcessor::BatteryControl::pitchInstability),
                    processor.getBatteryControl(DDIEGO_Y2K_FXAudioProcessor::BatteryControl::bitCrush)))
        : 0.0f;
    const auto batterySegments = juce::roundToInt(3.0f * (1.0f - intensity));

    g.setColour(juce::Colour(0xffbfdce5).withAlpha(0.8f));
    g.drawRoundedRectangle(330.0f, 52.0f, 25.0f, 12.0f, 2.0f, 1.0f);
    g.fillRect(355.0f, 55.5f, 2.5f, 5.0f);
    for (int i = 0; i < 3; ++i)
    {
        g.setColour(juce::Colour(0xff536b76).withAlpha(0.85f));
        g.fillRoundedRectangle(333.0f + i * 6.2f, 55.0f, 4.2f, 6.0f, 1.0f);
        if (i < batterySegments)
        {
            g.setColour(batterySegments == 1 ? juce::Colour(0xffffb859) : lcdBlue);
            g.fillRoundedRectangle(333.0f + i * 6.2f, 55.0f, 4.2f, 6.0f, 1.0f);
        }
    }

    g.setColour(juce::Colour(0xff7aa1b0).withAlpha(0.42f));
    g.drawLine(50.0f, 73.0f, 370.0f, 73.0f, 1.0f);
}

void DDIEGO_Y2K_FXAudioProcessorEditor::drawMenuScreen(juce::Graphics& g)
{
    const auto lcdBlue = themeAccent();
    g.setColour(lcdMuted);
    g.setFont(juce::Font(7.0f, juce::Font::bold));
    g.drawText("LIBRERIA", 53, 78, 141, 12, juce::Justification::left);
    g.drawText("ANTEPRIMA", 216, 78, 148, 12, juce::Justification::left);

    for (int i = 0; i < static_cast<int>(menuEntries.size()); ++i)
    {
        const auto rowY = 92.0f + i * 39.0f;
        const auto selected = i == selectedMenuIndex;
        const auto row = designBounds(47.0f, rowY, 157.0f, 33.0f);

        if (selected)
        {
            g.setGradientFill(juce::ColourGradient(juce::Colour(0xff166183), row.getX(), row.getY(),
                                                    juce::Colour(0xff0c3850), row.getRight(), row.getBottom(),
                                                    false));
            g.fillRoundedRectangle(row, 6.0f);
            g.setColour(lcdBlue.withAlpha(0.48f));
            g.drawRoundedRectangle(row.reduced(0.5f), 5.5f, 1.0f);
        }
        else
        {
            g.setColour(juce::Colour(0xff8ab8c6).withAlpha(0.08f));
            g.fillRoundedRectangle(row, 6.0f);
        }

        g.setColour(selected ? lcdText : juce::Colour(0xffb9d0d8));
        g.setFont(juce::Font(selected ? 10.5f : 10.0f, selected ? juce::Font::bold : juce::Font::plain));
        g.drawFittedText(menuEntries[static_cast<size_t>(i)].title,
                         juce::Rectangle<int>(56, static_cast<int>(rowY + 2.0f), 129, 29),
                         juce::Justification::centredLeft, 1);
        if (selected)
        {
            g.setColour(lcdBlue);
            juce::Path arrow;
            arrow.addTriangle(194.0f, rowY + 12.0f, 194.0f, rowY + 21.0f, 200.0f, rowY + 16.5f);
            g.fillPath(arrow);
        }
    }

    const auto& item = menuEntries[static_cast<size_t>(selectedMenuIndex)];
    const auto panel = designBounds(213.0f, 91.0f, 158.0f, 222.0f);
    g.setColour(juce::Colour(0xff7eb3c3).withAlpha(0.09f));
    g.fillRoundedRectangle(panel, 9.0f);
    g.setColour(juce::Colour(0xff9acbd8).withAlpha(0.22f));
    g.drawRoundedRectangle(panel, 9.0f, 1.0f);

    g.setColour(lcdBlue);
    g.setFont(juce::Font(8.0f, juce::Font::bold));
    g.drawText(item.count, 224, 102, 136, 15, juce::Justification::left);
    g.setColour(lcdText);
    g.setFont(juce::Font(18.0f, juce::Font::bold));
    g.drawFittedText(item.title, juce::Rectangle<int>(223, 122, 137, 48),
                     juce::Justification::topLeft, 2);

    g.setColour(juce::Colour(0xffcce1e7));
    g.setFont(juce::Font(9.0f));
    g.drawFittedText(item.description, juce::Rectangle<int>(224, 177, 133, 41),
                     juce::Justification::topLeft, 3);

    g.setColour(juce::Colour(0xff73bdd8).withAlpha(0.40f));
    g.drawLine(224.0f, 226.0f, 359.0f, 226.0f, 1.0f);
    g.setColour(lcdMuted);
    g.setFont(juce::Font(7.0f, juce::Font::bold));
    g.drawText(item.stage, 224, 234, 136, 15, juce::Justification::left);
    g.setColour(juce::Colour(0xff9ebac2));
    g.setFont(juce::Font(8.0f));
    g.drawFittedText("OK PER APRIRE", juce::Rectangle<int>(224, 272, 136, 18),
                     juce::Justification::left, 1);
}

void DDIEGO_Y2K_FXAudioProcessorEditor::drawDetailScreen(juce::Graphics& g, Screen screen)
{
    if (screen == Screen::eq)
    {
        drawPresetScreen(g);
        return;
    }
    if (screen == Screen::random)
    {
        drawRandomScreen(g);
        return;
    }
    if (screen == Screen::playing)
    {
        drawPlayingScreen(g);
        return;
    }
    if (screen == Screen::themes)
    {
        drawThemesScreen(g);
        return;
    }

    g.setColour(lcdText);
    g.setFont(juce::Font(11.0f, juce::Font::bold));
    g.drawText("Y2K FX", 55, 79, 296, 23, juce::Justification::left);
}

void DDIEGO_Y2K_FXAudioProcessorEditor::drawEffectsListScreen(juce::Graphics& g)
{
    const auto lcdBlue = themeAccent();
    g.setColour(lcdMuted);
    g.setFont(juce::Font(7.0f, juce::Font::bold));
    g.drawText("MODULI", 53, 78, 141, 12, juce::Justification::left);
    g.drawText("05 / 05 DISPONIBILI", 216, 78, 148, 12, juce::Justification::left);

    for (int i = 0; i < static_cast<int>(effectNames.size()); ++i)
    {
        const auto rowY = 92.0f + i * 39.0f;
        const auto selected = i == selectedEffectIndex;
        const auto row = designBounds(47.0f, rowY, 157.0f, 33.0f);
        if (selected)
        {
            g.setGradientFill(juce::ColourGradient(juce::Colour(0xff166183), row.getX(), row.getY(),
                                                    juce::Colour(0xff0c3850), row.getRight(), row.getBottom(),
                                                    false));
            g.fillRoundedRectangle(row, 6.0f);
            g.setColour(lcdBlue.withAlpha(0.48f));
            g.drawRoundedRectangle(row.reduced(0.5f), 5.5f, 1.0f);
        }
        else
        {
            g.setColour(juce::Colour(0xff8ab8c6).withAlpha(0.08f));
            g.fillRoundedRectangle(row, 6.0f);
        }

        const auto active = processor.isEffectEnabled(
            static_cast<DDIEGO_Y2K_FXAudioProcessor::EffectModule>(i));
        g.setColour(active ? (selected ? lcdText : juce::Colour(0xffb9d0d8))
                           : juce::Colour(0xff8399a1));
        g.setFont(juce::Font(selected ? 9.0f : 8.5f, selected ? juce::Font::bold : juce::Font::plain));
        g.drawFittedText(effectNames[static_cast<size_t>(i)],
                         juce::Rectangle<int>(55, static_cast<int>(rowY + 2.0f), 139, 29),
                         juce::Justification::centredLeft, 1);
        if (selected)
        {
            g.setColour(lcdBlue);
            juce::Path arrow;
            arrow.addTriangle(195.0f, rowY + 12.0f, 195.0f, rowY + 21.0f, 201.0f, rowY + 16.5f);
            g.fillPath(arrow);
        }
    }

    const auto panel = designBounds(213.0f, 91.0f, 158.0f, 222.0f);
    g.setColour(juce::Colour(0xff7eb3c3).withAlpha(0.09f));
    g.fillRoundedRectangle(panel, 9.0f);
    g.setColour(juce::Colour(0xff9acbd8).withAlpha(0.22f));
    g.drawRoundedRectangle(panel, 9.0f, 1.0f);

    const auto selectedModule = static_cast<DDIEGO_Y2K_FXAudioProcessor::EffectModule>(
        selectedEffectIndex);
    const auto selectedIsActive = processor.isEffectEnabled(selectedModule);
    g.setColour(selectedIsActive ? lcdBlue : lcdMuted);
    g.setFont(juce::Font(7.5f, juce::Font::bold));
    g.drawText(selectedIsActive ? "ATTIVO" : "PRONTO · OFF",
               224, 102, 136, 15, juce::Justification::left);
    g.setColour(selectedIsActive ? lcdText : juce::Colour(0xffb9c9ce));
    g.setFont(juce::Font(16.0f, juce::Font::bold));
    g.drawFittedText(effectNames[static_cast<size_t>(selectedEffectIndex)],
                     juce::Rectangle<int>(223, 124, 137, 52),
                     juce::Justification::topLeft, 2);
    g.setColour(juce::Colour(0xffcce1e7));
    g.setFont(juce::Font(8.5f));
    constexpr std::array<const char*, 5> summaries {{
        "Rallentamento, pitch instabile e bitcrush.",
        "Loop sincronizzato alla DAW, reverse e mezza velocita.",
        "Filtro, riverbero e distanza.",
        "Banda ridotta, saturazione e ampiezza stereo.",
        "Riverbero, delay, chorus, filtro e volume."
    }};
    const auto summary = summaries[static_cast<size_t>(selectedEffectIndex)];
    g.drawFittedText(summary, juce::Rectangle<int>(224, 181, 133, 46),
                     juce::Justification::topLeft, 3);
    g.setColour(juce::Colour(0xff73bdd8).withAlpha(0.40f));
    g.drawLine(224.0f, 235.0f, 359.0f, 235.0f, 1.0f);
    g.setColour(selectedIsActive ? lcdBlue : lcdMuted);
    g.setFont(juce::Font(7.0f, juce::Font::bold));
    g.drawFittedText("OK PER I CONTROLLI",
                     juce::Rectangle<int>(224, 247, 136, 24),
                     juce::Justification::left, 1);
}

void DDIEGO_Y2K_FXAudioProcessorEditor::drawEffectControlScreen(juce::Graphics& g)
{
    const auto lcdBlue = themeAccent();
    const auto effect = static_cast<DDIEGO_Y2K_FXAudioProcessor::EffectModule>(
        selectedEffectIndex);
    const auto enabled = processor.isEffectEnabled(effect);
    const auto rowCount = processor.getEffectControlCount(effect) + 1;
    g.setColour(lcdBlue);
    g.setFont(juce::Font(8.0f, juce::Font::bold));
    g.drawText(effectNames[static_cast<size_t>(selectedEffectIndex)], 53, 79, 210, 14,
               juce::Justification::left);
    g.setColour(lcdMuted);
    g.setFont(juce::Font(7.0f, juce::Font::bold));
    g.drawText("MODULO " + juce::String(selectedEffectIndex + 1) + " / 05",
               251, 79, 108, 14, juce::Justification::right);

    for (int rowIndex = 0; rowIndex < rowCount; ++rowIndex)
    {
        const auto rowY = 94.0f + rowIndex * 31.0f;
        const auto row = designBounds(51.0f, rowY, 318.0f, 28.0f);
        const auto selected = rowIndex == selectedEffectControlIndex;
        if (selected)
        {
            g.setGradientFill(juce::ColourGradient(juce::Colour(0xff155c78), row.getX(), row.getY(),
                                                    juce::Colour(0xff0c3548), row.getRight(), row.getBottom(),
                                                    false));
            g.fillRoundedRectangle(row, 6.0f);
            g.setColour(lcdBlue.withAlpha(0.40f));
            g.drawRoundedRectangle(row.reduced(0.5f), 5.5f, 1.0f);
        }
        else
        {
            g.setColour(juce::Colour(0xff8ab8c6).withAlpha(0.08f));
            g.fillRoundedRectangle(row, 6.0f);
        }

        if (rowIndex == 0)
        {
            g.setColour(lcdText);
            g.setFont(juce::Font(8.5f, juce::Font::bold));
            g.drawText("Effetto", 61, static_cast<int>(rowY), 130, 28,
                       juce::Justification::centredLeft);
            const auto toggle = designBounds(292.0f, rowY + 3.0f, 66.0f, 22.0f);
            g.setColour(enabled ? lcdBlue.withAlpha(0.34f)
                                : juce::Colour(0xff71848c).withAlpha(0.24f));
            g.fillRoundedRectangle(toggle, 11.0f);
            g.setColour(enabled ? lcdBlue : lcdMuted);
            g.drawRoundedRectangle(toggle, 11.0f, 1.0f);
            g.setFont(juce::Font(7.0f, juce::Font::bold));
            g.drawText(enabled ? "ON" : "OFF", toggle.toNearestInt(),
                       juce::Justification::centred);
            continue;
        }

        const auto controlIndex = rowIndex - 1;
        const auto value = processor.getEffectControlValue(effect, controlIndex);
        g.setColour(enabled ? lcdText : juce::Colour(0xffa3bbc3));
        g.setFont(juce::Font(8.0f, selected ? juce::Font::bold : juce::Font::plain));
        g.drawFittedText(processor.getEffectControlName(effect, controlIndex),
                         juce::Rectangle<int>(61, static_cast<int>(rowY), 132, 28),
                         juce::Justification::centredLeft, 1);

        if (processor.isEffectControlToggle(effect, controlIndex))
        {
            const auto toggle = designBounds(292.0f, rowY + 3.0f, 66.0f, 22.0f);
            g.setColour(value >= 0.5f ? lcdBlue.withAlpha(0.34f)
                                      : juce::Colour(0xff71848c).withAlpha(0.24f));
            g.fillRoundedRectangle(toggle, 11.0f);
            g.setColour(value >= 0.5f ? lcdBlue : lcdMuted);
            g.drawRoundedRectangle(toggle, 11.0f, 1.0f);
            g.setColour(lcdText);
            g.setFont(juce::Font(7.0f, juce::Font::bold));
            g.drawText(processor.getEffectControlText(effect, controlIndex),
                       toggle.toNearestInt(), juce::Justification::centred);
        }
        else if (processor.isEffectControlChoice(effect, controlIndex))
        {
            g.setColour(lcdBlue);
            g.setFont(juce::Font(8.0f, juce::Font::bold));
            g.drawText(processor.getEffectControlText(effect, controlIndex),
                       199, static_cast<int>(rowY), 159, 28,
                       juce::Justification::centredRight);
        }
        else
        {
            const auto track = designBounds(200.0f, rowY + 11.0f, 108.0f, 6.0f);
            g.setColour(juce::Colour(0xff57717c).withAlpha(0.65f));
            g.fillRoundedRectangle(track, 3.0f);
            g.setColour(lcdBlue.withAlpha(enabled ? 0.95f : 0.46f));
            g.fillRoundedRectangle(track.withWidth(track.getWidth() * value), 3.0f);
            const auto knobX = track.getX() + track.getWidth() * value;
            g.setColour(lcdText);
            g.fillEllipse(knobX - 4.0f, rowY + 7.0f, 8.0f, 14.0f);
            g.setColour(lcdBlue);
            g.drawEllipse(knobX - 4.0f, rowY + 7.0f, 8.0f, 14.0f, 1.0f);
            g.setColour(lcdText);
            g.setFont(juce::Font(7.5f, juce::Font::bold));
            g.drawText(processor.getEffectControlText(effect, controlIndex),
                       311, static_cast<int>(rowY), 47, 28,
                       juce::Justification::centredRight);
        }
    }
}

void DDIEGO_Y2K_FXAudioProcessorEditor::drawPresetScreen(juce::Graphics& g)
{
    const auto lcdBlue = themeAccent();
    constexpr int presetCount = DDIEGO_Y2K_FXAudioProcessor::factoryPresetCount
                              + DDIEGO_Y2K_FXAudioProcessor::userPresetCount;
    const auto first = juce::jlimit(0, presetCount - visiblePresetRows,
                                    selectedPresetIndex - visiblePresetRows / 2);
    g.setColour(lcdMuted);
    g.setFont(juce::Font(7.0f, juce::Font::bold));
    g.drawText("PRESET", 53, 78, 140, 12, juce::Justification::left);
    g.drawText("EQ · CURVA", 216, 78, 148, 12, juce::Justification::left);

    for (int rowIndex = 0; rowIndex < visiblePresetRows; ++rowIndex)
    {
        const auto preset = first + rowIndex;
        const auto rowY = 94.0f + rowIndex * presetRowHeight;
        const auto row = designBounds(47.0f, rowY, 157.0f, 33.0f);
        const auto selected = preset == selectedPresetIndex;
        if (selected)
        {
            g.setGradientFill(juce::ColourGradient(juce::Colour(0xff166183), row.getX(), row.getY(),
                                                    juce::Colour(0xff0c3850), row.getRight(), row.getBottom(),
                                                    false));
            g.fillRoundedRectangle(row, 6.0f);
            g.setColour(lcdBlue.withAlpha(0.48f));
            g.drawRoundedRectangle(row.reduced(0.5f), 5.5f, 1.0f);
        }
        else
        {
            g.setColour(juce::Colour(0xff8ab8c6).withAlpha(0.08f));
            g.fillRoundedRectangle(row, 6.0f);
        }
        const auto favorite = processor.isPresetFavorite(preset);
        g.setColour(selected ? lcdText : juce::Colour(0xffb9d0d8));
        g.setFont(juce::Font(selected ? 8.7f : 8.2f,
                             selected ? juce::Font::bold : juce::Font::plain));
        g.drawFittedText(processor.getPresetName(preset),
                         juce::Rectangle<int>(55, static_cast<int>(rowY + 1.0f), 127, 31),
                         juce::Justification::centredLeft, 1);
        if (favorite)
        {
            g.setColour(lcdBlue);
            g.setFont(juce::Font(8.0f, juce::Font::bold));
            g.drawText("*", 184, static_cast<int>(rowY), 14, 33,
                       juce::Justification::centred);
        }
    }

    const auto panel = designBounds(213.0f, 91.0f, 158.0f, 222.0f);
    g.setColour(juce::Colour(0xff7eb3c3).withAlpha(0.09f));
    g.fillRoundedRectangle(panel, 9.0f);
    g.setColour(juce::Colour(0xff9acbd8).withAlpha(0.22f));
    g.drawRoundedRectangle(panel, 9.0f, 1.0f);
    const auto isUserSlot = selectedPresetIndex >= DDIEGO_Y2K_FXAudioProcessor::factoryPresetCount;
    const auto userSlot = selectedPresetIndex - DDIEGO_Y2K_FXAudioProcessor::factoryPresetCount;
    const auto slotSaved = isUserSlot && processor.isUserPresetSaved(userSlot);
    g.setColour(lcdBlue);
    g.setFont(juce::Font(7.5f, juce::Font::bold));
    g.drawText(isUserSlot ? (slotSaved ? "PRESET UTENTE" : "SLOT UTENTE")
                          : "20 PRESET FACTORY",
               222, 101, 139, 14, juce::Justification::left);
    g.setColour(lcdText);
    g.setFont(juce::Font(14.0f, juce::Font::bold));
    g.drawFittedText(processor.getPresetName(selectedPresetIndex),
                     juce::Rectangle<int>(222, 117, 140, 38),
                     juce::Justification::topLeft, 2);

    const auto profileIndex = processor.getEqProfile();
    constexpr std::array<std::array<float, 3>, 6> gains {{
        {{ 0.0f, 0.0f, 0.0f }}, {{ 5.0f, 0.0f, -1.0f }},
        {{-2.0f, 3.0f, 1.0f }}, {{ 2.0f, -1.0f, -5.0f }},
        {{-1.0f, 0.0f, 4.0f }}, {{ 2.0f, 1.0f, -2.0f }}
    }};
    constexpr std::array<const char*, 6> profileNames {{
        "Flat", "Bass Boost", "Voce", "Lo-Fi", "Brillante", "Caldo"
    }};
    const auto graph = designBounds(221.0f, 159.0f, 141.0f, 80.0f);
    g.setColour(juce::Colour(0xff7db8c9).withAlpha(0.30f));
    for (int line = 0; line < 4; ++line)
        g.drawLine(graph.getX(), graph.getY() + line * 20.0f,
                   graph.getRight(), graph.getY() + line * 20.0f, 1.0f);
    const auto& profile = gains[static_cast<size_t>(profileIndex)];
    juce::Path curve;
    for (int point = 0; point <= 32; ++point)
    {
        const auto x = static_cast<float>(point) / 32.0f;
        const auto low = profile[0] * std::exp(-x * 8.0f);
        const auto midDistance = (x - 0.5f) / 0.2f;
        const auto mid = profile[1] * std::exp(-midDistance * midDistance);
        const auto high = profile[2] * std::exp(-(1.0f - x) * 8.0f);
        const auto y = graph.getCentreY() - (low + mid + high) * 5.0f;
        if (point == 0)
            curve.startNewSubPath(graph.getX() + x * graph.getWidth(), y);
        else
            curve.lineTo(graph.getX() + x * graph.getWidth(), y);
    }
    g.setColour(processor.isEqEnabled() ? lcdBlue : lcdMuted);
    g.strokePath(curve, juce::PathStrokeType(2.0f));
    g.setColour(lcdText);
    g.setFont(juce::Font(8.0f, juce::Font::bold));
    g.drawText(profileNames[static_cast<size_t>(profileIndex)],
               222, 245, 138, 14, juce::Justification::left);
    g.setColour(lcdMuted);
    g.setFont(juce::Font(7.0f));
    g.drawText(processor.isEqEnabled() ? "EQ ATTIVO · Q CAMBIA PROFILO"
                                      : "EQ SPENTO · OK APPLICA PRESET",
               222, 263, 139, 13, juce::Justification::left);
    g.drawText(slotSaved || !isUserSlot ? "OK APPLICA · F PREFERITO"
                                      : "S SALVA QUI · F PREFERITO",
               222, 284, 139, 13, juce::Justification::left);
}

void DDIEGO_Y2K_FXAudioProcessorEditor::drawRandomScreen(juce::Graphics& g)
{
    const auto lcdBlue = themeAccent();
    g.setColour(lcdBlue);
    g.setFont(juce::Font(8.0f, juce::Font::bold));
    g.drawText("CASUALE", 53, 79, 178, 14, juce::Justification::left);
    g.setColour(lcdText);
    g.setFont(juce::Font(18.0f, juce::Font::bold));
    g.drawFittedText(processor.getCurrentPresetName(),
                     juce::Rectangle<int>(53, 101, 304, 36),
                     juce::Justification::centred, 1);

    const auto panel = designBounds(72.0f, 147.0f, 276.0f, 65.0f);
    g.setColour(juce::Colour(0xff7eb3c3).withAlpha(0.10f));
    g.fillRoundedRectangle(panel, 10.0f);
    g.setColour(juce::Colour(0xff9acbd8).withAlpha(0.22f));
    g.drawRoundedRectangle(panel, 10.0f, 1.0f);
    for (int i = 0; i < 20; ++i)
    {
        const auto x = 88.0f + i * 13.5f;
        const auto height = 14.0f + static_cast<float>((i * 17 + selectedPresetIndex * 7) % 36);
        g.setColour(lcdBlue.withAlpha(i % 3 == 0 ? 0.95f : 0.55f));
        g.fillRoundedRectangle(x, panel.getCentreY() - height * 0.5f,
                               5.0f, height, 2.0f);
    }
    g.setColour(lcdMuted);
    g.setFont(juce::Font(8.0f));
    g.drawFittedText("Preset curati con mix e volume contenuti.",
                     juce::Rectangle<int>(68, 215, 284, 20),
                     juce::Justification::centred, 1);

    const auto generateButton = designBounds(63.0f, 247.0f, 132.0f, 36.0f);
    const auto undoButton = designBounds(217.0f, 247.0f, 132.0f, 36.0f);
    g.setColour(lcdBlue.withAlpha(0.18f));
    g.fillRoundedRectangle(generateButton, 7.0f);
    g.setColour(lcdBlue);
    g.drawRoundedRectangle(generateButton, 7.0f, 1.0f);
    g.setColour(lcdText);
    g.setFont(juce::Font(8.5f, juce::Font::bold));
    g.drawText("GENERA · OK", generateButton.toNearestInt(), juce::Justification::centred);
    g.setColour(processor.canUndoRandomization() ? lcdBlue.withAlpha(0.18f)
                                                : juce::Colour(0xff5f747c).withAlpha(0.18f));
    g.fillRoundedRectangle(undoButton, 7.0f);
    g.setColour(processor.canUndoRandomization() ? lcdBlue : lcdMuted);
    g.drawRoundedRectangle(undoButton, 7.0f, 1.0f);
    g.setColour(processor.canUndoRandomization() ? lcdText : lcdMuted);
    g.drawText("ANNULLA · U", undoButton.toNearestInt(), juce::Justification::centred);
}

void DDIEGO_Y2K_FXAudioProcessorEditor::drawPlayingScreen(juce::Graphics& g)
{
    const auto lcdBlue = themeAccent();
    g.setColour(lcdBlue);
    g.setFont(juce::Font(8.0f, juce::Font::bold));
    g.drawText("IN RIPRODUZIONE", 53, 79, 180, 14, juce::Justification::left);
    g.setColour(lcdText);
    g.setFont(juce::Font(16.0f, juce::Font::bold));
    g.drawFittedText(processor.getCurrentPresetName(),
                     juce::Rectangle<int>(53, 97, 304, 30),
                     juce::Justification::left, 1);

    const auto waveform = designBounds(53.0f, 139.0f, 304.0f, 88.0f);
    g.setColour(juce::Colour(0xff7eb3c3).withAlpha(0.09f));
    g.fillRoundedRectangle(waveform, 9.0f);
    g.setColour(juce::Colour(0xff7db8c9).withAlpha(0.28f));
    g.drawLine(waveform.getX() + 8.0f, waveform.getCentreY(),
               waveform.getRight() - 8.0f, waveform.getCentreY(), 1.0f);
    juce::Path signal;
    for (int i = 0; i < 32; ++i)
    {
        const auto x = waveform.getX() + 8.0f
                     + static_cast<float>(i) * (waveform.getWidth() - 16.0f) / 31.0f;
        const auto amplitude = juce::jlimit(0.02f, 1.0f, processor.getWaveformSample(i));
        const auto y = waveform.getCentreY() - amplitude * 34.0f;
        if (i == 0)
            signal.startNewSubPath(x, y);
        else
            signal.lineTo(x, y);
    }
    g.setColour(lcdBlue);
    g.strokePath(signal, juce::PathStrokeType(1.8f));

    const auto bpm = processor.getCurrentBpm();
    g.setColour(lcdText);
    g.setFont(juce::Font(13.0f, juce::Font::bold));
    g.drawText(bpm > 0.0f ? juce::String(juce::roundToInt(bpm)) + " BPM"
                          : "-- BPM DAW",
               53, 237, 114, 20, juce::Justification::left);
    g.setColour(lcdMuted);
    g.setFont(juce::Font(7.0f, juce::Font::bold));
    g.drawText("EFFETTI ATTIVI", 53, 266, 120, 13, juce::Justification::left);
    const auto mask = processor.getActiveEffectsMask();
    constexpr std::array<const char*, 6> labels {{
        "EQ", "BATTERIA", "LOOPER", "STANZA", "AURICOLARI", "BASE"
    }};
    constexpr std::array<int, 6> labelWidths {{ 24, 57, 44, 38, 63, 30 }};
    int x = 53;
    for (int i = 0; i < static_cast<int>(labels.size()); ++i)
    {
        if ((mask & (1u << i)) == 0)
            continue;
        const auto width = labelWidths[static_cast<size_t>(i)];
        const auto chip = designBounds(static_cast<float>(x), 286.0f,
                                        static_cast<float>(width), 20.0f);
        g.setColour(lcdBlue.withAlpha(0.17f));
        g.fillRoundedRectangle(chip, 7.0f);
        g.setColour(lcdBlue.withAlpha(0.75f));
        g.drawRoundedRectangle(chip, 7.0f, 1.0f);
        g.setColour(lcdText);
        g.setFont(juce::Font(6.5f, juce::Font::bold));
        g.drawText(labels[static_cast<size_t>(i)], chip.toNearestInt(),
                   juce::Justification::centred);
        x += width + 5;
        if (x > 352)
            break;
    }
}

void DDIEGO_Y2K_FXAudioProcessorEditor::drawThemesScreen(juce::Graphics& g)
{
    const auto lcdBlue = themeAccent();
    constexpr std::array<const char*, 4> names {{
        "Argento", "Nero", "Blu traslucido", "Rosa"
    }};
    const std::array<juce::Colour, 4> swatches {{
        juce::Colour(0xffb8c0c0), juce::Colour(0xff242a30),
        juce::Colour(0xff5da8d1), juce::Colour(0xffd58da9)
    }};
    g.setColour(lcdBlue);
    g.setFont(juce::Font(8.0f, juce::Font::bold));
    g.drawText("FINITURA DEL LETTORE", 53, 79, 260, 14, juce::Justification::left);
    g.setColour(lcdMuted);
    g.setFont(juce::Font(8.0f));
    g.drawText("Il tema scelto viene salvato nel progetto.", 53, 101, 304, 18,
               juce::Justification::left);

    for (int i = 0; i < 4; ++i)
    {
        const auto x = 57.0f + i * 77.0f;
        const auto selected = selectedThemeIndex == i;
        const auto swatch = designBounds(x, 149.0f, 62.0f, 62.0f);
        g.setColour(swatches[static_cast<size_t>(i)]);
        g.fillRoundedRectangle(swatch, 10.0f);
        g.setColour(selected ? lcdBlue : juce::Colour(0xffd6eef5).withAlpha(0.7f));
        g.drawRoundedRectangle(swatch.expanded(selected ? 3.0f : 0.0f), 12.0f,
                               selected ? 2.0f : 1.0f);
        g.setColour(i == 1 ? juce::Colour(0xffe5edf0) : ink.withAlpha(0.85f));
        g.setFont(juce::Font(7.0f, juce::Font::bold));
        g.drawFittedText(names[static_cast<size_t>(i)],
                         juce::Rectangle<int>(static_cast<int>(x - 5.0f), 221, 72, 26),
                         juce::Justification::centred, 2);
    }
    g.setColour(lcdText);
    g.setFont(juce::Font(10.0f, juce::Font::bold));
    g.drawText("ATTUALE: " + juce::String(names[static_cast<size_t>(processor.getThemeIndex())]),
               53, 269, 304, 18, juce::Justification::centred);
}

void DDIEGO_Y2K_FXAudioProcessorEditor::startScreenTransition(Screen next, float direction)
{
    if (next == currentScreen)
        return;

    previousScreen = currentScreen;
    currentScreen = next;
    transitionDirection = direction;
    transitionStartMs = juce::Time::getMillisecondCounterHiRes();
    transitionActive = true;
    startTimerHz(60);
    repaint();
}

void DDIEGO_Y2K_FXAudioProcessorEditor::changeSelection(int delta)
{
    if (currentScreen == Screen::menu)
    {
        selectedMenuIndex = (selectedMenuIndex + delta + static_cast<int>(menuEntries.size()))
                          % static_cast<int>(menuEntries.size());
    }
    else if (currentScreen == Screen::effects)
    {
        selectedEffectIndex = (selectedEffectIndex + delta + static_cast<int>(effectNames.size()))
                            % static_cast<int>(effectNames.size());
    }
    else if (currentScreen == Screen::effectControls)
    {
        const auto effect = static_cast<DDIEGO_Y2K_FXAudioProcessor::EffectModule>(
            selectedEffectIndex);
        const auto rowCount = processor.getEffectControlCount(effect) + 1;
        selectedEffectControlIndex = (selectedEffectControlIndex + delta + rowCount) % rowCount;
    }
    else if (currentScreen == Screen::eq)
    {
        constexpr int presetCount = DDIEGO_Y2K_FXAudioProcessor::factoryPresetCount
                                  + DDIEGO_Y2K_FXAudioProcessor::userPresetCount;
        selectedPresetIndex = (selectedPresetIndex + delta + presetCount) % presetCount;
    }
    else if (currentScreen == Screen::themes)
    {
        selectedThemeIndex = (selectedThemeIndex + delta + 4) % 4;
        selectTheme(selectedThemeIndex);
    }
    repaint();
}

void DDIEGO_Y2K_FXAudioProcessorEditor::changeEffectControlValue(float delta)
{
    if (selectedEffectControlIndex == 0)
    {
        if (delta != 0.0f)
        {
            const auto effect = static_cast<DDIEGO_Y2K_FXAudioProcessor::EffectModule>(
                selectedEffectIndex);
            processor.setEffectEnabled(effect, delta > 0.0f);
        }
        repaint();
        return;
    }

    const auto effect = static_cast<DDIEGO_Y2K_FXAudioProcessor::EffectModule>(
        selectedEffectIndex);
    const auto controlIndex = selectedEffectControlIndex - 1;
    if (activeGestureEffectIndex >= 0
        && (activeGestureEffectIndex != selectedEffectIndex
            || activeGestureControlIndex != controlIndex))
    {
        processor.endEffectControlGesture(
            static_cast<DDIEGO_Y2K_FXAudioProcessor::EffectModule>(
                activeGestureEffectIndex),
            activeGestureControlIndex);
        activeGestureEffectIndex = -1;
        activeGestureControlIndex = -1;
    }
    if (activeGestureEffectIndex < 0)
    {
        processor.beginEffectControlGesture(effect, controlIndex);
        activeGestureEffectIndex = selectedEffectIndex;
        activeGestureControlIndex = controlIndex;
    }

    const auto currentValue = processor.getEffectControlValue(effect, controlIndex);
    auto nextValue = currentValue + delta;
    if (processor.isEffectControlToggle(effect, controlIndex))
        nextValue = currentValue >= 0.5f ? 0.0f : 1.0f;
    else if (processor.isEffectControlChoice(effect, controlIndex))
    {
        const auto currentChoice = juce::roundToInt(currentValue * 3.0f);
        const auto nextChoice = (currentChoice + (delta >= 0.0f ? 1 : -1) + 4) % 4;
        nextValue = static_cast<float>(nextChoice) / 3.0f;
    }
    processor.setEffectControlValue(effect, controlIndex, nextValue);
    if (!controlValueDragging && !dialDragging)
    {
        processor.endEffectControlGesture(effect, controlIndex);
        activeGestureEffectIndex = -1;
        activeGestureControlIndex = -1;
    }
    repaint();
}

void DDIEGO_Y2K_FXAudioProcessorEditor::selectTheme(int index)
{
    selectedThemeIndex = juce::jlimit(0, 3, index);
    processor.setThemeIndex(selectedThemeIndex);
    repaint();
}

juce::Colour DDIEGO_Y2K_FXAudioProcessorEditor::themeAccent() const
{
    constexpr std::array<juce::uint32, 4> accentColours {{
        0xff54c9f4, 0xff79c7ee, 0xff65d9ec, 0xfff18bae
    }};
    return juce::Colour(accentColours[static_cast<size_t>(processor.getThemeIndex())]);
}

void DDIEGO_Y2K_FXAudioProcessorEditor::enterSelection()
{
    if (currentScreen == Screen::menu)
        startScreenTransition(static_cast<Screen>(selectedMenuIndex + 1), 1.0f);
    else if (currentScreen == Screen::effects)
    {
        selectedEffectControlIndex = 0;
        startScreenTransition(Screen::effectControls, 1.0f);
    }
    else if (currentScreen == Screen::effectControls
             && selectedEffectControlIndex == 0)
    {
        const auto effect = static_cast<DDIEGO_Y2K_FXAudioProcessor::EffectModule>(
            selectedEffectIndex);
        processor.setEffectEnabled(effect, !processor.isEffectEnabled(effect));
    }
    else if (currentScreen == Screen::eq)
    {
        processor.applyPreset(selectedPresetIndex);
    }
    else if (currentScreen == Screen::random)
    {
        processor.randomizeSound();
    }
}

void DDIEGO_Y2K_FXAudioProcessorEditor::goBack()
{
    if (currentScreen == Screen::effectControls)
        startScreenTransition(Screen::effects, -1.0f);
    else if (currentScreen != Screen::menu)
        startScreenTransition(Screen::menu, -1.0f);
}

void DDIEGO_Y2K_FXAudioProcessorEditor::activate(PadAction action)
{
    switch (action)
    {
        case PadAction::menu:     goBack(); break;
        case PadAction::previous:
            if (currentScreen == Screen::effectControls)
                changeEffectControlValue(-0.01f);
            else
                changeSelection(-1);
            break;
        case PadAction::next:
            if (currentScreen == Screen::effectControls)
                changeEffectControlValue(0.01f);
            else
                changeSelection(1);
            break;
        case PadAction::play:     processor.setGloballyBypassed(!processor.isGloballyBypassed()); repaint(); break;
        case PadAction::okay:     enterSelection(); break;
        case PadAction::none:     break;
    }
}

void DDIEGO_Y2K_FXAudioProcessorEditor::updateScale()
{
    scale = juce::jmin(static_cast<float>(getWidth()) / designWidth,
                       static_cast<float>(getHeight()) / designHeight);
    offsetX = (static_cast<float>(getWidth()) - designWidth * scale) * 0.5f;
    offsetY = (static_cast<float>(getHeight()) - designHeight * scale) * 0.5f;
}

juce::Point<float> DDIEGO_Y2K_FXAudioProcessorEditor::toDesignPoint(
    juce::Point<int> point) const
{
    return { (static_cast<float>(point.x) - offsetX) / scale,
             (static_cast<float>(point.y) - offsetY) / scale };
}

int DDIEGO_Y2K_FXAudioProcessorEditor::menuRowAt(juce::Point<float> point) const
{
    if (currentScreen != Screen::menu || point.x < 47.0f || point.x > 204.0f
        || point.y < 92.0f || point.y >= 92.0f + menuEntries.size() * 39.0f)
        return -1;

    const auto row = static_cast<int>((point.y - 92.0f) / 39.0f);
    return row < static_cast<int>(menuEntries.size()) ? row : -1;
}

int DDIEGO_Y2K_FXAudioProcessorEditor::effectRowAt(juce::Point<float> point) const
{
    if (currentScreen != Screen::effects || point.x < 47.0f || point.x > 204.0f
        || point.y < 92.0f || point.y >= 92.0f + effectNames.size() * 39.0f)
        return -1;

    const auto row = static_cast<int>((point.y - 92.0f) / 39.0f);
    return row < static_cast<int>(effectNames.size()) ? row : -1;
}

int DDIEGO_Y2K_FXAudioProcessorEditor::effectControlRowAt(juce::Point<float> point) const
{
    if (currentScreen != Screen::effectControls || point.x < 51.0f || point.x > 369.0f)
        return -1;

    const auto effect = static_cast<DDIEGO_Y2K_FXAudioProcessor::EffectModule>(
        selectedEffectIndex);
    const auto rowCount = processor.getEffectControlCount(effect) + 1;
    if (point.y < 94.0f || point.y >= 94.0f + rowCount * 31.0f)
        return -1;
    const auto row = static_cast<int>((point.y - 94.0f) / 31.0f);
    return row < rowCount ? row : -1;
}

int DDIEGO_Y2K_FXAudioProcessorEditor::presetRowAt(juce::Point<float> point) const
{
    if (currentScreen != Screen::eq || point.x < 47.0f || point.x > 204.0f
        || point.y < 94.0f || point.y >= 94.0f + visiblePresetRows * presetRowHeight)
        return -1;
    constexpr int presetCount = DDIEGO_Y2K_FXAudioProcessor::factoryPresetCount
                              + DDIEGO_Y2K_FXAudioProcessor::userPresetCount;
    const auto first = juce::jlimit(0, presetCount - visiblePresetRows,
                                    selectedPresetIndex - visiblePresetRows / 2);
    const auto row = static_cast<int>((point.y - 94.0f) / presetRowHeight);
    return juce::jmin(presetCount - 1, first + row);
}

int DDIEGO_Y2K_FXAudioProcessorEditor::themeSwatchAt(juce::Point<float> point) const
{
    if (currentScreen != Screen::themes || point.y < 149.0f || point.y > 211.0f)
        return -1;
    for (int i = 0; i < 4; ++i)
    {
        const auto x = 57.0f + i * 77.0f;
        if (point.x >= x && point.x <= x + 62.0f)
            return i;
    }
    return -1;
}

DDIEGO_Y2K_FXAudioProcessorEditor::PadAction
DDIEGO_Y2K_FXAudioProcessorEditor::padActionAt(juce::Point<float> point) const
{
    if (designBounds(174.0f, 417.0f, 72.0f, 34.0f).contains(point.x, point.y))
        return PadAction::menu;
    if (designBounds(91.0f, 506.0f, 63.0f, 40.0f).contains(point.x, point.y))
        return PadAction::previous;
    if (designBounds(266.0f, 506.0f, 63.0f, 40.0f).contains(point.x, point.y))
        return PadAction::next;
    if (designBounds(174.0f, 601.0f, 72.0f, 34.0f).contains(point.x, point.y))
        return PadAction::play;

    const auto dx = point.x - padCentreX;
    const auto dy = point.y - padCentreY;
    if (dx * dx + dy * dy <= 36.0f * 36.0f)
        return PadAction::okay;
    return PadAction::none;
}
