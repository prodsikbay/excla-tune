# Installing EXCLA AUDIO plugins

Every EXCLA AUDIO plugin installs together: EXCLA TUNE (pitch correction), EXCLA ESSER (de-esser), EXCLA 2A (opto
compressor), EXCLA 76 (FET compressor), EXCLA MB (six-band dynamics), EXCLA EXCITER (vintage aural exciter), EXCLA EQP1A
(program equalizer), EXCLA CHANNEL (channel strip), EXCLA DOUBLER (doubler), EXCLA SATURATOR (console saturation), EXCLA MOVEMENT
(AM / FM / rotation modulator), EXCLA TAPE (tape machine), EXCLA PLATES (plate reverb), EXCLA NICE VOX (vocal smoother), EXCLA DELAY
(tempo delay), EXCLA FLANGER (tape flanger), EXCLA NS1 (noise suppressor), EXCLA MV2 (low / high level compressor), EXCLA VOCAL RIDER (automatic vocal rider), EXCLA EQ (parametric equalizer), EXCLA LIMITER (true peak limiter), EXCLA AIR (dynamic air enhancer), EXCLA VERB (vintage reverb) and the newer ones as
they arrive.

## Mac (Logic Pro, FL Studio, Ableton Live, GarageBand, Studio One, Reaper and others)

### Easiest: one line in Terminal (no security warnings)
1. Open **Terminal** (press Cmd + Space, type Terminal, press Return).
2. Paste this line and press Return:

   ```
   curl -fsSL https://raw.githubusercontent.com/prodsikbay/excla-tune/main/install-mac.sh | bash
   ```

3. When it asks, type the password you use to log in to your Mac (nothing shows while you type) and press Return.
   It downloads the latest EXCLA AUDIO release, installs every plugin and tells you when it's done.

Run the same line again any time to update to the newest release.

### Or: the installer
1. Double-click **EXCLA AUDIO Plugins.pkg** and follow the installer.
   - Test builds are not yet signed by Apple. If macOS says it can't check the installer,
     open **System Settings → Privacy & Security**, scroll down and click **Open Anyway**, then run it again.
   - Signed builds (once the Apple Developer account is set up) install with no warning.
2. Either way, the plugins go in the standard folders:
   - Audio Units: `/Library/Audio/Plug-Ins/Components/` (Logic Pro, GarageBand)
   - VST3: `/Library/Audio/Plug-Ins/VST3/` (FL Studio, Ableton Live, Studio One, Cubase, Reaper, Bitwig)
3. Don't drag plugins out of a downloaded zip into those folders yourself: macOS flags anything a web browser
   downloaded, and Logic won't load a flagged plugin until it is signed by Apple. Use one of the two ways above.

### Logic Pro
- Restart Logic. It checks new plugins on launch.
- Each plugin: click an **Audio FX** slot → **Audio Units → EXCLA AUDIO →** the plugin (EXCLA TUNE, EXCLA ESSER,
  EXCLA 2A, EXCLA 76, EXCLA MB, EXCLA EXCITER, EXCLA EQP1A, EXCLA CHANNEL, EXCLA DOUBLER, EXCLA SATURATOR, EXCLA MOVEMENT, EXCLA TAPE, EXCLA PLATES, EXCLA NICE VOX, EXCLA DELAY, EXCLA FLANGER, EXCLA NS1, EXCLA MV2, EXCLA VOCAL RIDER, EXCLA EQ, EXCLA LIMITER, EXCLA AIR, EXCLA VERB ...). EXCLA TUNE goes on a vocal track.
- If a plugin doesn't show: **Logic Pro → Settings → Plug-in Manager**, select it and click **Reset & Rescan Selection**.
- EXCLA TUNE MIDI target pitch (optional): pick the MIDI track that should drive it from the side-chain/MIDI menu at the
  top of the plugin window, then switch on **TARGET PITCH**.

### FL Studio
- **Options → Manage plugins → Find installed plugins**. The plugins appear under Effects.

### Ableton Live
- **Settings → Plug-Ins**, turn on **Use VST3 Plug-In System Folders**, then **Rescan**.

## Windows
- Copy every **EXCLA ... .vst3** folder into `C:\Program Files\Common Files\VST3`, then rescan plugins in your DAW.

## Pro Tools
- Not yet. Pro Tools needs the AAX format, which has to be signed through Avid and PACE.

## Quick start
### EXCLA TUNE
- Default settings are a good starting point. For the hard, robotic effect, open the menu (☰) → **Presets → Hard Tune**.
- Pick the song's key with the **A–G** buttons and the **Scale** menu, or leave it on Chromatic.
- Click a key on the keyboard to stop correcting to that note. Right-click a key to leave it uncorrected (bypass).

### EXCLA ESSER
- Start from **Default** (5.5 kHz) or a preset: **Male Ess**, **Male Shh**, **Female Ess**, **Female Shh**.
- Lower **THRESHOLD** until the esses sit right. **GR** in the display shows how much they're being turned down.
- **ATTEN** sets the most they can be turned down. **Split** turns down only the highs; **Broadband** the whole signal.
- Switch **MONITOR** to **S-Chain** to hear what the sidechain hears, then move **FREQUENCY** (or drag in the display)
  until it's mostly the esses.

### EXCLA 2A
- Set **METER** to **GR** and raise **PEAK REDUCTION** until the needle shows the reduction you want (3-6 dB on a vocal is a
  good start). Then set **GAIN** so the level matches with the plugin bypassed, or switch on **AUTO MAKEUP**.
- **COMPRESS** is gentle (about 3:1); **LIMIT** catches peaks (about 100:1).
- Lower **HI FREQ** from FLAT to make it react more to bright or sibilant parts. **MIX** blends in the dry signal.
- Presets and the interface size are in the menu that opens when you click the EXCLA 2A header.

### EXCLA 76
- Pick a **RATIO** (4 is gentlest), then turn **INPUT** up until the VU shows the reduction you want; set **OUTPUT** to match the
  level, or switch on **AUTO MAKEUP**. Input -30 with Output -18 is unity.
- **ATTACK** and **RELEASE** run from 1 (slowest) to 7 (fastest). Slow attack lets the hit through; fast release adds energy.
- **ALL** is the all-buttons-in sound for smashed drums and rooms; try it with **MIX** around 30-50% for parallel compression.
- **BLUEY** is the dirtier early unit, **BLACKY** the cleaner later one. Presets are in the header menu.

### EXCLA MB
- Pick a preset, or click a band (its number or its dot) and lower its **THRESH** until the dot's lime bar shows it moving.
- **RANGE** sets how far it can move: negative turns the band down when it gets loud, positive turns it up.
- Drag a dot in the display sideways for frequency and up or down for a fixed EQ gain; scroll over it for Q (width).
- **S** solos a band so you can hear its region; **BYP** compares with it off.
- Drag **Threshold**, **Gain**, **Range**, **Attack** or **Release** on the left to move every band together.

### EXCLA EXCITER
- Start in **MIX1** and turn **AX MIX** up until the top end opens; around 4 to 7 is typical. **MIX2** is edgier: low
  settings are subtle, the middle (about 4.5 to 7) thins the very top, above that it cuts through hard.
- **INPUT** drives the harmonics; use **OUTPUT** to match the bypassed level (click the power button to compare).
- For parallel use, put it on an aux, set **MODE** to **AX** and blend the return.
- **ANALOG** 50 / 60 Hz adds the hardware's hiss and hum; **MAINS** sets how much (OFF to ORIG).

### EXCLA EQP1A
- Low end: pick **LOW FREQUENCY** (60 Hz for kick and bass, 30 Hz for sub), add **BOOST**, then bring in **ATTEN** to
  tighten the area just above. Boost and atten together is the classic Pultec trick.
- Top end: pick **HIGH FREQUENCY** (8-12 kHz for air, 3-5 kHz for presence), add **BOOST** and set **BANDWIDTH**
  (broad is smoother). **ATTEN** with **ATTEN SEL** softens harsh or bright tracks.
- **IN** compares the EQ in and out; **GAIN** matches the level.

### EXCLA CHANNEL
- Set the level with **LINE**, switch **ANALOG** on for console colour (**MIC** drives it harder).
- Clean up with **HPF** (80-120 Hz on vocals), then shape with the four EQ bands. **EQ TYPE** G is punchier, E smoother.
- Compressor: pick a **RATIO**, lower **THRESHOLD** until the LEDs show a few dB of reduction; make-up is automatic.
- Expander / gate: raise **RANGE**, set **THRESHOLD** just above the noise, switch **GATE** for a hard gate.
- **DYN TO CH.OUT** puts the dynamics after the EQ; the fader sets the output.

### EXCLA DOUBLER
- Put it on a mono or stereo track (in Logic a mono track can use the Mono -> Stereo version for a wide double).
- Default: two voices detuned 6 cents apart, 9.4 and 23.7 ms late, panned half left and right. Lower the voice
  **GAIN** to tuck the doubles behind the lead, or pick a preset (Tight Double, Wide Vocal, Backing Stack ...).
- Drag the dots in the graphs: **SPATIAL** sets pan and level, **DELAY** sets delay and detune.
- **ALIGN** YES lets a voice sit right on the original (Logic compensates the 7 ms). **RANGE** 20 Hz is cleaner on bass.
- The **L** / **H** shelves only touch the doubles: cut lows (L all the way down) to keep the low end tight.

### EXCLA SATURATOR
- Pick **TG** (warm, round) or **REDD** (edgier) and turn **DRIVE**: up to 50 is colour, past 50 it clips into crunch.
- **MIX** below 100 blends the dry signal back in (parallel saturation). Watch the **INPUT** light: red means clipping.
- **COMPANDER** lifts quiet detail in one band before the drive: **HIGH** with 1.5k-3k for presence, **LOW** for weight.
- **PRE EQ** shapes what gets driven (cut lows before REDD to keep it tight); **POST EQ** shapes the result.
- **ROUTING** MONO drives only the centre of a stereo track and leaves the width clean.

### EXCLA MOVEMENT
- Default: a slow swirl (0.2 Hz) with tremolo, vibrato and rotation all on. Pick a preset (Vintage Tremolo, Rotary
  Speaker, Chopper, Auto-Pan 8ths ...) or switch sections off with their **ON / OFF** buttons.
- **SYNC** locks the LFO to Logic's tempo; the **×** menu then sets cycles per beat (×2.00 = eighths, ×4.00 = sixteenths).
- **AM DEPTH** is tremolo, **FM DEPTH** vibrato. **CENTER** and **RANGE** place and sweep the sound around you; drag the
  sphere to turn it. The chain button switches the rotation on and off.
- **MIX** below 100 % blends the dry signal back in for subtler movement.

### EXCLA TAPE
- Default: 815 tape at 15 ips, the flattest setting. Drag the **IN** bar up to drive the tape (the link lowers **OUT**
  to match); aim for the VU to peak around +1 to +2.
- **888** or **7.5 ips** for an older, darker, grainier sound; **SAT** for more saturation at the same level.
- **WOW** / **FLUTTER** depth at the far left is off; push them up for a worn tape. **NOISE LEVEL** adds hiss.
- **DELAY**: turn up **LEVEL [dB]** for a slap echo (try 90-130 ms), or pick **FDBK** for repeats. **SYNC** locks the
  time to Logic's tempo. **SEND/RETURN** outputs only the echo, for an aux track.

### EXCLA PLATES
- Best on an aux (bus) track: it starts 100 % wet. On a vocal or drum track directly, lower **DRY/WET** to 20-30 %.
- Pick a plate (**A** big and bright, **B** warmer, **C** short, **D** airy) and set the length with **DAMPER** or + / -.
- **PREDELAY** 20-60 ms keeps a vocal clear; **BASS CUT** 1-2 stops the plate getting muddy.

### EXCLA NICE VOX
- Put it on a lead vocal and pick **Male** or **Female**. The defaults already smooth gently; turn **Mid** up for a
  harsh or honky voice, **High** for sibilance, **Low** for boom.
- Click the headphones in a knob to hear that band alone, or **Δ** to hear only what is being removed.
- **Dyn** levels the vocal smoothly after the smoothing (0 = off).

### EXCLA DELAY
- It follows your session's tempo (**HOST**). Pick the note value with the **DELAY** knob or by clicking the note on the
  display; **MS** gives a free time instead, **BPM** a tempo of your own (drag the number or **TAP** the beat).
- On a vocal insert start around 20-30 % **DRY / WET**; **HIPASS** 150 Hz and **LOPASS** 6-8 kHz keep the echoes behind the voice.
- **PING PONG** bounces the echoes left and right; **ANALOG** and **LOFI** colour them; **FEEDBACK** past 180 % runs away (dub style).

### EXCLA FLANGER
- The default is a slow tape flange. For the classic jet, click the **Mix** phase button (with **Tape** on): the sweep
  cancels as it passes through zero. **Feedback** sharpens it; its phase button makes it metallic.
- **Sync** (H) locks the sweep to your session; **Stop** freezes it for a fixed comb. **Stereo** widens it.

### EXCLA NS1
- Put it first on the track (before compression) and raise the fader until the hiss, hum or room noise drops away;
  30-50 cleans most vocals. The meter shows how much is being removed.
- It learns the noise as it goes: give it a moment of noise or the first pause before judging. At 0 it does nothing.

### EXCLA MV2
- Everything at 0 does nothing. Raise **LOW LEVEL** to bring up the quiet parts (tails, breaths, soft words); pull
  **HIGH LEVEL** down to hold the loud parts (the makeup brings everything up). For vocals try LOW 10-20, HIGH -12 to -20.
- **OUTPUT** trims the result; the light over its meter turns red past 0 dBFS. Click a meter or number to reset the maxima.

### EXCLA VOCAL RIDER
- Put it last on the vocal. Play the song, set **Vocal** sensitivity so **Ride** lights only on the singing, then drag the
  **Target** cap to where the vocal should sit (or press **+** over the Rider to take it from what you just played).
- For the backing to count, route the instrumental to the plugin's sidechain (Logic: the Side Chain menu at the top of the
  plugin window) and raise **Music** sensitivity. The grille lights as the backing lifts the vocal.
- To keep the moves: arm the **Rider** parameter's automation in Logic (Touch or Latch), choose **WRITE** and play with the
  window open; then **READ** plays the lane back so you can edit it.

### EXCLA EQ
- Drag the points on the display: left / right is frequency, up / down is gain; scroll on a point for Q. Right-click a
  point (or use TYPE and SLOPE on the left) to make it a shelf, cut, notch, band pass or tilt.
- The band strips under the display show each band's numbers; click a band's number to select it, its power icon to
  switch it off. The menu at the bottom left puts the selected band on the Mid, the Side, or one channel.
- SOLO (headphones) lets you hear just the selected band's region while you hunt for a frequency. AUTO GAIN keeps the
  level steady so louder doesn't fool you. The pencil lets you draw the curve you want.

### EXCLA LIMITER
- Put it last on the master. Set OUT (bottom right) to the ceiling you want (-1.0 dB for streaming), then raise GAIN on
  the display until the loudness reads where you want it; the lime from the top of the display is the gain reduction.
- Keep True Peak Limiting on for anything that will be streamed or encoded. Turn Oversampling up (2x to 8x) if hard
  limiting sounds crunchy; it costs CPU and adds latency, which Logic compensates.
- Dither only on the final bounce, at the bit depth of the file (16 bit for a CD master).

### EXCLA AIR
- Put it after your EQ and compression on a vocal, a bus or the mix. MID AIR brings a voice forward (presence), HIGH AIR
  opens up the top (air). Start around 30 to 50 on a vocal and 10 to 25 on a mix.
- It lifts quiet detail more than loud, bright parts, so it stays smooth; if the ess sounds still get too bright, put
  EXCLA ESSER after it. Click the link to move both knobs together, and use TRIM to match the level when you compare
  with POWER off.

### EXCLA VERB
- Put it on a bus (an Aux in Logic) with MIX at 100 % and send to it, or straight on a track with MIX around 15 to 30 %.
- Pick a MODE first (the box at the bottom says what each one is), then the COLOR: 1970s is dark and lo-fi, 1980s brighter,
  NOW clean. Set DECAY for the length, PREDELAY to keep a vocal clear of its reverb, and LowCut around 100 to 200 Hz so the
  reverb doesn't muddy the low end.
