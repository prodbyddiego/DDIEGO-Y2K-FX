# DDIEGO Y2K FX

Original JUCE multi-effect plug-in with a turn-of-the-century portable-player interface.

## Features

- Five effect modules: Batteria Scarica, Looper, Stanza Accanto, Auricolari, and Base.
- Six EQ profiles, 20 factory sound recipes, four user preset slots, favorites, and undoable randomization.
- Four saved interface finishes and a live playback page with DAW tempo and output waveform.
- Automatable effect parameters and project-state persistence.
- Proportional 420 × 700 editor with mouse, keyboard, wheel, and circular-pad navigation.

The plug-in processes incoming audio; it does not synthesize instruments or include factory samples.

## Formats and builds

GitHub Actions builds VST3 on Windows and VST3/AU on macOS. Run the **Build VST3 and AU** workflow manually from the Actions tab or push to `main`, `master`, or `prodbyddiego-retro-melody-player`. Build outputs are published as downloadable workflow artifacts.

Local builds use CMake and JUCE 8.0.12, fetched by CMake. On macOS, the project enables both VST3 and AU; on other platforms it enables VST3.