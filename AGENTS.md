# Instructions for AI agents

Read [CONTRIBUTING.md](CONTRIBUTING.md) before changing anything: architecture, SOLID and clean code rules,
tests. They apply to every change. In short:

1. `engine/` and `core/` never include JUCE, read files or the environment. Put adapters in `plugin/` or `web/`.
2. New behaviour goes in the domain with a test there; the plugin only connects it.
3. Nothing that runs on the audio thread may allocate, lock, log or touch files.
4. Do not change the sound, parameter ids, their order or their ranges unless asked. Prove a refactor with the
   fingerprint, before and after.
5. Every text in the interface exists in Italian and English, neutral in tone. Show new texts and new graphics to
   the maintainer before implementing them.
6. Controls look like physical hardware rendered in 3D (`art/`), never like web widgets.
7. Run the domain tests after each change, and the plugin tests when `plugin/` or `core/` changed.
   Report failures as they are.
8. No recordings, impulse responses, personal paths or personal data in the repository.
