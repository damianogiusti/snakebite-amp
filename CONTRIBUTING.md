# Contributing

## Architecture

Dependencies point inwards. The domain knows nothing about JUCE, files, windows or browsers.

| Folder | What it holds | May depend on |
|---|---|---|
| `engine/` | The sound: circuits, tubes, power amp, cabinets, effects, room, tuner | the C++ standard library |
| `core/` | Signal chain, parameter list, factory presets, preset rules | `engine/` |
| `plugin/` | JUCE adapters: host, window, files, language, standalone app | `core/`, `engine/`, JUCE |
| `web/` | Browser adapters: bridge, audio worklet, page, local storage | `core/`, `engine/`, the browser |
| `landing/` | The presentation page. Its formulas and values repeat the engine's: change them together | the browser |
| `tests/` | `PresetLibraryTest`, `SignalChainTest` and `EngineTest` need no JUCE; `PluginTest` drives the real plugin | everything |
| `tools/`, `art/` | Bench measurements; renderer of the window's pictures | `engine/` |

CI builds `engine/` and `core/` without JUCE, natively and as WebAssembly. An `#include <juce_...>` there breaks it.

The plugin and the page are two front ends of the same domain. Any other brings samples and parameter values to `amp::SignalChain`,
builds its controls from `parameters()`, and stores presets through its own `PresetStore`.

## SOLID, in this code

- **Single responsibility.** One reason to change per class. `PresetLibrary` holds the rules,
  `FilePresetStore` and `BrowserPresetStore` the storage, `PresetBank` the link to the plugin's parameters.
- **Open/closed.** Add a preset, knob or pedal text to the tables in `core/Catalog.h`, and storage as a new
  `PresetStore`, without touching the code that uses them.
- **Liskov substitution.** Every `PresetStore` keeps the promises written in `PresetStore.h`:
  names that differ only in case are one preset, `write` replaces, `erase` succeeds when there is nothing to erase.
- **Interface segregation.** Interfaces stay small and are named after what the caller needs.
- **Dependency inversion.** The domain declares the interface, the outer layer implements it and passes it in
  through the constructor. No singletons, no environment variables or paths inside `core/` and `engine/`.

Add an interface when there is a second implementation or a test that needs one, not before.

## Clean code

- Names say what a thing is for. No abbreviations except the usual ones of audio and electronics.
- Functions do one thing at one level of detail. If a block needs a heading comment, it is a function.
- Comments give the reason, the source or the unit. They never repeat the code.
- Named constants instead of bare numbers, unless the number is a component value explained beside it.
- Errors in the domain are typed values (`PresetError`); wording and translation belong to the front end.
- No dead code, no commented-out code, no "just in case" options.
- Format with `clang-format` (the style is in `.clang-format`).

## Audio thread

`SignalChain::process`, `setParameters` and everything they call must not allocate, lock, touch files or log.
Hand data over with atomics; do heavy work on another thread, as `Engine::loadImpulse` does.

## What must not change by accident

- **The sound.** It was approved by ear. A refactor must leave the fingerprint identical (see below).
  A change of sound is its own commit, says so, and needs a listening test.
- **Saved sessions and presets.** Never rename a parameter id, reorder `parameters()` or change a range.
  The knob shown as Angry keeps the id `cream` for this reason.
- **Texts.** Neutral and short, like a manual, always in Italian and English. Panel names stay in English.
- **Names.** Do not mention artists in the interface or in promotion. See the trademark note in the README.

## Tests

Engine and rules, no JUCE needed:

    cmake -S . -B build-core -DSNAKEBITE_PLUGIN=OFF
    cmake --build build-core -j 8
    ctest --test-dir build-core --output-on-failure

The plugin (macOS, Apple silicon):

    git submodule update --init
    cmake -S . -B build-plugin
    cmake --build build-plugin -j 8

Before and after a refactor, on the same machine, the output must be the same:

    FINGERPRINT=1 "$(find build-plugin/SnakebiteTest_artefacts -name SnakebiteTest -type f)" - - - -

`tests/plugin.sh` also compares against an approved render, with recordings that are not in the repository.

A bug fix comes with a test that failed before it.

## Commits

Small and complete: each one builds and passes the tests. The subject says what changes, in the imperative;
the body says why. Work on a branch and open a pull request against `main`.

Never commit recordings, impulse responses, schematics or anything else whose licence does not allow it.
By contributing you agree that your work is licensed under the project's [licence](LICENSE), Apache 2.0 with the
Commons Clause. Code under the GPL or AGPL can't be added: those licences don't allow the clause.

## Known debts

Code from before these rules, to be improved when it is touched:

- `plugin/Editor.cpp` holds every view in one file and lays them out with bare coordinates.
- `tests/PluginTest.cpp` is one long function.
- `engine/Amp.h` mixes the lead channel, resampling and cabinet switching.
