# Changelog

## Swarana 1.1.1
- New tanpura icon for the Standalone app, AU, VST3 and installers
- Advanced settings page redesigned: same size as the main page, scrollable, folk-art styling, readable (black) value boxes
- Removed the stray red marker over the preset name
- No sound at launch until the sampled tanpura has finished loading (fixes the startup "toop")
- Build: macOS 10.13+ deployment target (Monterey tested), personal paths stripped from binaries
- Plugin manufacturer code is now `Sanj` (AU: `aumu Tanp Sanj`)

## Swarana 1.1.0
- Hindustani and Carnatic naming modes (preset browser toggle + Advanced page): Prati Madhyamam, Shuddha Rishabham, 1.5 Kattai ...

## Swarana 1.0.0
- Sampled tanpura engine (75 samples, Low/Mid/High registers) with modelled fallback
- Folk-art UI, resizable window, click the tanpura to stop/start
- 114 tuning presets with new preset browser
- AU, VST3, Standalone (macOS universal); VST3 + Standalone (Windows x64)
