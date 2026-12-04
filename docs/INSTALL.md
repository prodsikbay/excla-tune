# Installing EXCLA TUNE

## Mac (Logic Pro, FL Studio, Ableton Live, GarageBand, Studio One, Reaper and others)

1. Double-click **EXCLA TUNE.pkg** and follow the installer.
   - Test builds are not yet signed by Apple. If macOS says it can't check the installer,
     open **System Settings → Privacy & Security**, scroll down and click **Open Anyway**, then run it again.
   - Signed builds (once the Apple Developer account is set up) install with no warning.
2. The installer puts the plugin in the standard folders:
   - Audio Unit: `/Library/Audio/Plug-Ins/Components/EXCLA TUNE.component` (Logic Pro, GarageBand)
   - VST3: `/Library/Audio/Plug-Ins/VST3/EXCLA TUNE.vst3` (FL Studio, Ableton Live, Studio One, Cubase, Reaper, Bitwig)

### Logic Pro
- Restart Logic. It checks new plugins on launch.
- On a vocal track, click an **Audio FX** slot → **Audio Units → EXCLA AUDIO → EXCLA TUNE**.
- If it doesn't show: **Logic Pro → Settings → Plug-in Manager**, select EXCLA TUNE and click **Reset & Rescan Selection**.
- MIDI target pitch (optional): EXCLA TUNE is a MIDI-controlled effect. Pick the MIDI track that should drive it from the
  side-chain/MIDI menu at the top of the plugin window, then switch on **TARGET PITCH**.

### FL Studio
- **Options → Manage plugins → Find installed plugins**. EXCLA TUNE appears under Effects.

### Ableton Live
- **Settings → Plug-Ins**, turn on **Use VST3 Plug-In System Folders**, then **Rescan**.

## Windows
- Copy the **EXCLA TUNE.vst3** folder into `C:\Program Files\Common Files\VST3`, then rescan plugins in your DAW.

## Pro Tools
- Not yet. Pro Tools needs the AAX format, which has to be signed through Avid and PACE.

## Quick start
- Default settings are a good starting point. For the hard, robotic effect, open the menu (☰) → **Presets → Hard Tune**.
- Pick the song's key with the **A–G** buttons and the **Scale** menu, or leave it on Chromatic.
- Click a key on the keyboard to stop correcting to that note. Right-click a key to leave it uncorrected (bypass).
- Click the **i** button in the plugin for a guide to every control.
