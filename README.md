# EXCLA TUNE

Real-time vocal pitch correction plugin by EXCLA AUDIO. AU (Logic Pro, GarageBand) and VST3 (FL Studio, Ableton Live,
Studio One, Cubase, Reaper, Bitwig) for Mac (Apple Silicon + Intel) and VST3 for Windows. Built with JUCE 9.

## What it does
- Detects the pitch of a monophonic voice and pulls it to the nearest allowed note of a key and scale, in real time.
- **Speed** (0.1–800 ms) and **Note Transition** (0.1–800 ms): how fast notes are corrected and how fast it moves between notes.
  The times are "time to reach the target", so 0.1 ms is the hard, stepped effect and high values sound natural.
- **Tolerance** in cents and time: leave notes alone if they're close enough or short.
- **Correction Amount**, **Vibrato** (keep and scale the singer's own vibrato, 0–200%), **Formant Preserve** with amount.
- **Voice type** limits detection to a vocal range for steadier tracking.
- **Key/scale** (13 scales + User), clickable keyboard: click = don't correct to that note, right-click = bypass the note.
  **Group Octaves** applies edits to every octave.
- **MIDI**: Target Pitch makes incoming MIDI notes the exact targets; Reference Tone plays a guide tone at the held note.
- **Reference (Hz)**: tuning reference for A4 (415.30–466.16 Hz).
- **Send to All / Receive**: share a scale between every EXCLA TUNE in the session.
- Presets: Default, Hard Tune, Tight Modern, Natural, Subtle Polish. Resizable interface (70–150%).

## How it works (Source/dsp/TuneEngine.h)
| Stage | Method |
|---|---|
| Pitch detection | Input decimated to ~11–12 kHz with a 4th-order low-pass, YIN difference function every ~2 ms, octave-error guard, onset-adaptive window, full-rate refinement for sub-cent precision |
| Correction logic | Nearest legal note with hysteresis; Speed and Note Transition as smoothing of the correction; tolerance; vibrato centre tracking; MIDI target |
| Pitch shifting | Variable-rate read from a delay line with pitch-synchronous splices (correlation-aligned jumps of one period, raised-cosine cross-fades), 8-tap windowed-sinc interpolation. Delay floats between ~0.2 ms and one waveform period, the same approach real-time tuners use for low latency |
| Formant preserve | LPC cross-synthesis: the shifted signal is whitened with its own envelope and re-coloured with the input's, time-aligned, level-matched, active only on voiced audio |

Reported latency: 8 samples. The actual delay averages about 2.5 ms on vocals (longest on low notes).

## Measured on the synthetic test reel (tools/analyze.py)
| Test | Input error | Output error (Default) |
|---|---|---|
| Steady notes 8–45 cents off | 8–45 c | 0.0–0.1 c |
| Low notes (E2–D3) | 30 c | under 3 c |
| High notes (A4–A5) | 28 c | under 2 c |
| Slow natural drift | 15 c | 0.4 c |
| Time to lock onto a new note | | 20–40 ms (includes detection) |

No clicks (click-energy ratio vs input ≈ 1.0–1.3), no level change, finite output under randomised settings at
22.05–192 kHz with sanitizers, and the VST3 passes the host stress test (layouts, block sizes, automation, MIDI, state).

## Building
Requirements: CMake 3.22+, a C++17 compiler (Xcode on Mac, Visual Studio 2022 on Windows). JUCE 9.0.6 downloads automatically.

```
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release -DCMAKE_OSX_ARCHITECTURES="arm64;x86_64"
cmake --build build --config Release --target ExclaTune_AU ExclaTune_VST3
```

GitHub Actions (`.github/workflows/build.yml`) builds Mac and Windows on every push, runs `auval` (the same check Logic
uses), the host stress test and pluginval, and uploads installers. Tag a commit `v1.0.0` to publish a release.

### Signed Mac installer
Add these repository secrets and the workflow signs and notarises automatically:
`MACOS_CERT_P12` (base64 Developer ID Application .p12), `MACOS_INSTALLER_CERT_P12` (base64 Developer ID Installer .p12),
`MACOS_CERT_PASSWORD`, `APPLE_ID`, `APPLE_TEAM_ID`, `APPLE_APP_PASSWORD` (app-specific password).

## Developer tools
- `EngineRender` (tools/render.cpp): runs the engine over raw audio with any settings; `tools/analyze.py` measures it.
- `-DEXCLA_DEV_TOOLS=ON` adds `HostCheck` (loads the VST3 like a DAW and stress-tests it) and `UISnapshot` (renders the interface to PNG).

## Licences
- JUCE 9 under the JUCE licence (Starter tier is free below US$20k annual revenue; check the current EULA before selling).
- Montserrat and Inter fonts: SIL Open Font License 1.1 (see Resources/fonts). CMake downloads the font files on first configure, pinned by SHA-256.
