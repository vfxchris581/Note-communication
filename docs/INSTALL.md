# Installation

## macOS (10.15 or later, Apple Silicon and Intel)

1. Open `NoteCommunication-x.y.z-macOS.dmg`.
2. **Plug-in:** drag *Note Communication.vst3* onto *VST3 Plug-Ins* (`/Library/Audio/Plug-Ins/VST3`, asks for your password), or copy it to `~/Library/Audio/Plug-Ins/VST3` for your user only.
3. **Standalone app (optional):** drag *Note Communication.app* onto *Applications*.
4. Rescan plug-ins in your DAW. Note Communication appears as an instrument (category *Drum / Generator*).

Unsigned builds: see [SIGNING.md](SIGNING.md) for the first-launch prompt.

## Windows 10 / 11 (64-bit)

1. Run `NoteCommunication-x.y.z-Windows-Setup.exe`.
2. Choose *VST3 plug-in and standalone application* or *VST3 plug-in only*. The plug-in goes to `C:\Program Files\Common Files\VST3\Note Communication.vst3`, the application to `C:\Program Files\Note Communication`.
3. Rescan plug-ins in your DAW.

Uninstall from *Settings > Apps*. Your maps, presets and kits in `%APPDATA%\Note Communication` are kept.

## Next steps

Route the plug-in's MIDI output to your drum instrument: [DAW_GUIDE.md](DAW_GUIDE.md). Choose your library's map on the *MIDI Routing* or *MIDI Mapping* page.
