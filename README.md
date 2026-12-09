# EXCLA AUDIO plugins

- **EXCLA TUNE** (Source/): real-time vocal pitch correction.
- **EXCLA ESSER** (Esser/Source/): de-esser modelled on the classic Waves DeEsser.
- **EXCLA 2A** (TwoA/Source/): opto compressor modelled on the Teletronix LA-2A, as the Waves CLA-2A presents it.
- **EXCLA 76** (SevenSix/Source/): FET compressor modelled on the 1176 (Bluey and Blacky revisions), as the Waves CLA-76 presents it.
- **EXCLA MB** (MB/Source/): six-band dynamics in the spirit of the Waves C6 multiband compressor and FabFilter Pro-MB.
- **EXCLA EXCITER** (Exciter/Source/): vintage aural exciter modelled on the Aphex Aural Exciter, as the Waves Aphex Vintage Aural Exciter presents it.
- **EXCLA EQP1A** (EQP1A/Source/): passive program equalizer modelled on the Pultec EQP-1A, as the Waves PuigTec EQP-1A presents it.
- **EXCLA CHANNEL** (Channel/Source/): console channel strip modelled on the SSL 4000 E channel, as the Waves SSL EV2 Channel presents it.
- **EXCLA DOUBLER** (Doubler/Source/): two-voice doubler in the spirit of the Waves Doubler 2.
- **EXCLA SATURATOR** (Saturator/Source/): console saturation in the spirit of the Waves Abbey Road Saturator.
- **EXCLA MOVEMENT** (Movement/Source/): AM / FM / rotation modulator in the spirit of the Waves MondoMod.
- **EXCLA TAPE** (Tape/Source/): 1960s four-track tape machine and tape echo in the spirit of the Waves / Abbey Road J37.
- **EXCLA PLATES** (Plates/Source/): four plate reverbs in the spirit of the Waves / Abbey Road Reverb Plates.
- **EXCLA NICE VOX** (NiceVox/Source/): adaptive vocal smoother in the spirit of the Waves Silk Vocal.
- **EXCLA DELAY** (Delay/Source/): analog-modelled tempo delay in the spirit of the Waves H-Delay.
- **EXCLA FLANGER** (Flanger/Source/): tape flanger in the spirit of the Waves MetaFlanger.
- **EXCLA NS1** (NS1/Source/): one-fader noise suppressor in the spirit of the Waves NS1.
- **EXCLA MV2** (MV2/Source/): low level and high level compressor in the spirit of the Waves MV2.
- **EXCLA VOCAL RIDER** (VocalRider/Source/): automatic vocal gain rider in the spirit of the Waves Vocal Rider.
- **EXCLA EQ** (EQ/Source/): six band parametric equalizer in the spirit of the FabFilter Pro-Q 4.
- **EXCLA LIMITER** (Limiter/Source/): true peak lookahead limiter in the spirit of the FabFilter Pro-L 2.
- **EXCLA AIR** (Air/Source/): dynamic high frequency processor in the spirit of the Slate Digital Fresh Air.
- **EXCLA VERB** (Verb/Source/): vintage algorithmic reverb in the spirit of the Valhalla VintageVerb.

AU (Logic Pro, GarageBand) and VST3 (FL Studio, Ableton Live, Studio One, Cubase, Reaper, Bitwig) for Mac
(Apple Silicon + Intel) and VST3 for Windows. Built with JUCE 9.

Every plugin shares one brand (Shared/): the EXCLA AUDIO / PLUGIN logo lockup in Archivo Expanded Black Italic,
Inter for all labels and values, the same colours, knobs, buttons and readouts.

## EXCLA ESSER
- Sidechain: high-pass above, or band-pass around, the **Frequency** (1-16 kHz, default 5506 Hz), 12 or 24 dB/oct.
- Acts only on esses that are both loud and harsh. Two tests have to pass at once: the sidechain level is over
  **Threshold** (2 dB soft knee), and the ess band stands out from the whole voice (its share of the full-band energy
  rises past about -14 to -6 dB with the high-pass, -17 to -9 dB with the band-pass). Bright vowels, breaths and the
  air of a voice never pass the second test, so they are left alone. Up to **Atten** (0-40 dB); 0.4 ms attack, 25 ms
  release, zero latency.
- **Split**: only the ess band is dipped, and only while the ess sounds (a band cut around the frequency that opens by
  the gain reduction). With nothing to cut, the output is bit-exact to the input. **Broadband**: the whole signal is
  turned down during the ess.
- **Monitor S-Chain** to hear the sidechain, **Output** gain, bypass with a 10 ms crossfade.
- Presets: Default, Male Ess, Male Shh, Female Ess, Female Shh, Gentle, Aggressive, Broadband Smooth.
- Measured (tools/esser_check.cpp on a synthetic sung phrase): vowels, including bright ones, get under 0.5 dB
  (the previous version cut bright vowels by 6.8-7.6 dB); loud "s" and "sh" come down more than 6 dB; a quiet "s" at
  -52 dBFS is untouched. Split cut during a loud ess: 200 Hz -0.0, 1 kHz -0.1, 3 kHz -1.1, 7.4 kHz -10.6, 16 kHz -0.7 dB.

## EXCLA 2A
- The LA-2A's controls: **Peak Reduction** (how much it compresses; 30-50 is the usual range), **Gain** (make-up, 32.28 = unity,
  up to about +40 dB), **Compress** (about 3:1, soft knee) or **Limit** (about 100:1), plus the CLA-2A's **HiFreq** (sidechain
  emphasis above 1 kHz, up to +17 dB like the hardware's R37; 100 = flat), **Analog** (50/60 Hz power-supply hum and noise, or off),
  **Mix**, **Trim**, **Auto Makeup** (Gain follows Peak Reduction) and a VU meter (gain reduction, input or output; 0 VU = -18 dBFS).
- T4 optical cell model: about 10 ms attack; release in two stages, half in 60-120 ms and the rest over 1 to 15 seconds, longer the
  harder and longer the cell has been working (its "memory"), so repeated loud passages keep it gently held down.
- Tube and transformer colour: 0.13% THD at 0 VU, about 1.4% at 0 dBFS (mostly 2nd and 3rd harmonic), a little extra low-end
  saturation from the input transformer, and soft output-stage limiting when Gain is pushed. Stereo-linked, zero latency,
  under 1% of one CPU core at 48 kHz.
- Measured with tools/twoa_render.cpp: 3.0:1 and 100:1 steady-state ratios, 11.5 ms attack (63%), 66-118 ms to half release.
- Presets (click the EXCLA 2A header): Default (the CLA-2A's starting point), Vocal Leveler, Smooth Vocal, Bass Leveler,
  Acoustic Guitar, Drum Bus Glue, Parallel Vocal, Peak Limiter, De-Ess Assist.

## EXCLA 76
- The 1176's controls as the CLA-76 has them: **Input** and **Output** (attenuators, -inf to 0 dB; Input -30 with Output -18 is
  unity), **Attack** 1-7 (about 1 ms to 40 us) and **Release** 1-7 (1 s to 50 ms), higher numbers faster, **Ratio** 4, 8, 12, 20
  or **All** (all buttons in), **Revision** Bluey (blue-stripe: more colour, noise and a slightly slower attack) or Blacky
  (low-noise black-face), **Analog** hum and noise, **Mix**, **Trim**, **Auto Makeup** (Output follows Input), and a VU meter
  (GR, input or output; 0 VU = -18 dBFS). Compression can be switched off in the header menu to use the preamp colour alone.
- Each ratio has its own threshold and knee, higher ratios sitting higher (about -18 dBFS at 4:1, -12 dBFS at 20:1 with Input
  at -30). All mode over-compresses loud peaks and distorts. FET distortion grows with the gain reduction and with fast
  release on low notes, as the hardware.
- Measured with tools/sevensix_render.cpp: 4.0, 8.0, 12.1 and 20.2 to 1; release recovers 63% in the set time; 0.4% THD at
  12 dB of reduction (Blacky, 4:1), about 2% in All mode; Auto Makeup holds program level within about 1 dB over 18 dB of
  Input. Stereo-linked, zero latency, under 1% of one CPU core at 48 kHz.
- Presets (click the EXCLA 76 header): Default (the CLA-76's), Vocal Presence, Vocal Aggressive, Bass Control, Snare Punch,
  Room Smash (All), Parallel Drums (All), Peak Limiter, Bluey Grit.

## EXCLA MB
- Six bands, each a dynamic EQ section: a low shelf, four bells and a high shelf, each with **Freq** and **Q**. A band only
  acts on its own region, and a band that isn't moving is exactly transparent (no crossover colouring), like Pro-MB's
  dynamic-phase bands and the C6's floating bands.
- Per band, the C6's controls: **Thresh** (the band's own level where it starts), **Range** (the most it can move: negative
  compresses, positive expands upward, 0 is a static EQ), **Attack**, **Release**, **Gain** (drag the band's dot in the
  display), **S** (solo), **BYP** (bypass) and a power switch. Below the range limit the slope is 4:1.
- Global: **Mode** Multiband (each band listens to its own region, the C6's Split) or Wideband (every band listens to the
  whole signal, the C6's Wide), **Detect** RMS or Peak, **Knee** 0 (hard) to 1 (24 dB soft), **Output**, **Mix**, and
  global **Threshold / Gain / Range / Attack / Release** that move every band together, keeping their differences.
- Measured with tools/mb_render.cpp: bit-exact output while no band is moving; band shapes match the drawn curves to
  0.01 dB; a 1 kHz band at -12 dB range leaves 100 Hz within 0.2 dB; attack reaches 63% in the set time; about 2% of
  one CPU core at 48 kHz (stereo, six bands working). Zero latency.
- Presets (the preset bar): Default, Master Glue, Mix Bus Control, Vocal Smoother, De-Esser, Bass Tamer, Drum Punch,
  Harshness Control.

## EXCLA EXCITER
- The original's controls: **MODE** BP (the hardware bypass: the tube stage's colour only), MIX1, MIX2 and AX (the
  processed signal alone, for an aux return), **AX MIX** 0-10, **INPUT** and **OUTPUT** (+-18 dB), **METER** In / Out / AX
  (0 VU = -18 dBFS), and the analog noise floor: **ANALOG** Off / 50 Hz / 60 Hz hum with hiss, **MAINS** OFF to ORIG.
- Inside: a 3rd-order highpass at 3 kHz feeds a harmonics generator (2nd and 3rd harmonics that follow the level, so
  they stay in proportion), mixed back in phase (MIX1) or against the dry signal (MIX2, the original's phase mix).
- Measured with tools/exciter_render.cpp: MIX1 at 6 lifts 6-12 kHz by 2.5-3.4 dB with harmonics around -24 dBc;
  MIX2 is subtle at 3, dips the top (-6 dB at 12 kHz) around 5.85 and lifts 3-16 kHz by 8-11 dB at 10; BP is flat
  within 0.1 dB with the 2nd harmonic at -56 dBc (-18 dBFS); hiss + hum at ORIG is -82 dBFS RMS. Under 1% of one
  core at 96 kHz stereo. Zero latency.
- Presets: Default, Vocal Air, Vocal Presence, Acoustic Sparkle, Drum Overheads, Snare Crack, Bass Definition,
  Mix Sheen, Vintage Edge, Aux Send (AX).

## EXCLA EQP1A
- The original's controls: low **BOOST** and **ATTEN** (0-10) at **LOW FREQUENCY** 20 / 30 / 60 / 100 Hz; high **BOOST**
  (0-10) at **HIGH FREQUENCY** 3 / 4 / 5 / 8 / 10 / 12 / 16 kHz with **BANDWIDTH** (sharp to broad); high **ATTEN** (0-10)
  at **ATTEN SEL** 5 / 10 / 20 kHz; **IN**; **MAINS** Off / 50 / 60 Hz (hum and hiss); **GAIN** +-18 dB; output VU.
- Low boost is a resonant shelf and low atten a gentler shelf that reaches higher, so together they give the Pultec
  curve: at 60 Hz with both at 10, +3.3 dB at 60 Hz and -3.7 dB at 200 Hz (at 5 / 5: +1.5 and -1.8 dB).
- Measured with tools/eqp1a_render.cpp: low boost 10 = +14 dB, low atten 10 = -16 dB at 20 Hz (60 Hz setting), high
  boost 10 = +16 dB, high atten 10 = -15 dB (5 kHz shelf); the network adds +0.6 dB at 16 kHz like the original; the
  tube stage gives a 2nd harmonic at -50 dBc (-6 dBFS); mains hum and hiss -88 dBFS RMS. Under 1% of one core at
  96 kHz stereo. Zero latency.
- Presets: Default (flat), Kick Trick, Bass Weight, Low-End Tighten, Vocal Air, Vocal Presence, Snare Crack,
  Acoustic Sparkle, Mix Bus Sheen, Dark and Warm.

## EXCLA CHANNEL
- The SSL E channel layout: input (LINE trim, ANALOG preamp with MIC drive, -20 dB pad, polarity), filters (HPF 18 dB/oct
  16-350 Hz, LPF 12 dB/oct 12-3.5 kHz, SPLIT), four-band EQ (+-15 dB; LF and HF shelf or bell, LMF and HMF with narrow or
  wide Q; EQ TYPE E constant-Q or G with gain-dependent Q and shelf overshoot), compressor (ratio 1-20, threshold, release
  0.1-4 s, fast attack, automatic make-up), expander / gate (range 0-40 dB, threshold, release, fast attack), routing
  (DYN TO CH OUT, EQ TO DYN S.C), output fader -inf to +12 dB and input / output peak meters.
- The design has no room for the preset bar, so it sits in a slim strip above the channel.
- Measured with tools/channel_render.cpp: EQ bands hit their gain at the set frequency (G-type shelves overshoot by
  0.8 dB); HPF 120 Hz is -6 dB at 100 Hz and -47 dB at 20 Hz; the compressor follows its ratio above the threshold
  with a 4 dB soft knee; the gate drops 25 dB below the threshold; the preamp adds a 2nd harmonic at -49 dBc (MIC 25,
  -18 dBFS); bypass is exact. About 1.5% of one core at 96 kHz stereo with everything working. Zero latency.
- Presets: Default, Vocal Chain, Rap Vocal, Kick, Snare, Bass DI, Acoustic Guitar, Drum Bus Glue, Tight Gate,
  Clean (Analog Off).

## EXCLA DOUBLER
- Two voices, each with on / off, gain (-inf to +12 dB), pan, delay (0-100 ms), feedback (0-100 %), octave down,
  detune (+-100 cents) and pitch modulation (depth +-200 cents around the detune, rate 0.1-200 Hz); the direct sound
  has on / off, gain and pan. Shared: ALIGN, RANGE (80 Hz = 7 ms or 20 Hz = 24 ms of inherent delay), a high-pass in the
  feedback path (16 Hz-12 kHz), MODULATION RESET, and low / high shelves on the voices only (+12 to -24 dB; at -24 they
  become 12 dB/oct cuts). Output fader and stereo peak meters.
- The three graphs edit by dragging: SPATIAL (pan and gain), DELAY (delay and detune, with modulation and feedback
  repeats drawn) and EQ (the shelves). Double-click a dot to switch it on or off.
- The pitch shifter splices at the point where the waveform lines up, so crossfades add no comb filtering: a detuned
  sine keeps essentially all of its energy at the new pitch. With ALIGN on the direct is delayed by the inherent delay
  and that latency is reported to the host, so a voice can sit at 0 ms.
- Measured with tools/doubler_render.cpp: detune and octave land within 0.02 Hz of the target at 1 kHz; delays are
  sample-exact; ALIGN reports 336 samples (7 ms) at 48 kHz; feedback at 100 % stays bounded; the EQ leaves the direct
  untouched; bypass is exact. About 2% of one core at 96 kHz stereo.
- Presets: Default, Tight Double, Wide Vocal, Backing Stack, Octave Down, Guitar Double, Slapback Double, Chorus Shimmer,
  ADT (Tape Style), Thick Synth.

## EXCLA SATURATOR
- Input -> PRE EQ -> COMPANDER -> SATURATOR (mixed with the dry input) -> POST EQ -> output, with a -0.9 dBFS output
  limiter. Input and output +-24 dB, ROUTING (ST, M/S, or MONO = drive only the mid), VU meter on input or output.
- SATURATOR: TG (solid state, round and warm: the lows drive harder) or REDD (valve, edgier: asymmetric, more even
  harmonics, the highs drive harder) or OFF. DRIVE 0-50 adds harmonics with headroom, 50-100 runs from gentle clipping to
  crunch; the level of a -18 dBFS signal is held within about 1 dB across the range. MIX blends in the dry input.
- COMPANDER: the encode half of a compander, as Abbey Road used it before the console: a band above (HIGH) or below (LOW)
  the X-OVER frequency (80 Hz-3 kHz) is compressed by RATIO (1-4) and added back, lifting quiet detail by up to 10 dB.
  BLEND sets how much is used.
- PRE / POST EQ: one band each, low shelf, bell or high shelf, +-36 dB, 18 Hz-18 kHz, Q 0.5-10.
- The curves run 4x oversampled (linear-phase half-band filters) with first-order antiderivative anti-aliasing; latency
  is 26 samples in every mode and is reported to the host.
- Measured with tools/saturator_render.cpp: clean path flat within 0.02 dB to 15 kHz; TG at DRIVE 50 gives H3 about
  -42 dBc at -18 dBFS, REDD H2 about -28 dBc; the worst alias for a 5 kHz tone driven to full crunch is -60 dBc; the
  compander lifts a quiet band by 10 dB and a loud one by 1 dB; MONO leaves the sides untouched; the limiter holds
  -0.90 dBFS; bypass is exact. About 4% of one core at 96 kHz stereo.
- The design has no room for the presets, power and settings in its header strip, so power and settings sit in the
  header and the preset selector in the empty space under OUTPUT.
- Presets: Default, Vocal Warmth, Vocal Grit, Drum Bus Crunch, Parallel Smash, Bass Weight, Acoustic Sheen, Mix Bus Glue,
  Lo-Fi Radio, Snare Crack.

## EXCLA MOVEMENT
- One LFO drives four modulators: AM (tremolo), FM (vibrato, a modulated delay), ROTATION (the sound circles the
  listener: CENTER sets where it sits, 0 front, +90 right, -90 left, 180 behind; RANGE how far it sweeps, 0-360) and
  PAN (auto-pan: DEPTH 0-100 swings the sound left and right, 100 reaches hard left and hard right at constant power;
  its own PHASE, 0/90/180/270, offsets it from the LFO; ON/OFF switch; a live strip shows where the sound sits). PHASE
  sets where AM and FM peak relative to the rotation. GAIN +-12 dB and MIX (dry to modulated) on the output.
- TEMPO: MANUAL runs at HZ x the multiplier (x0.25 to x100, which takes the LFO to audio rate for ring-mod tones); BPM
  shows that rate in beats per minute and can be typed. SYNC locks to the host transport: the multiplier is cycles per
  beat and the LFO phase follows the song position, so it lines up the same way on every playback. The default 0.2 Hz
  (12 BPM) is the original's.
- WAVEFORM: sine, triangle, saw up, saw down or square (with softened edges, so a square tremolo does not click).
- Measured with tools/movement_render.cpp: AM 50 % swings the level 0.5-1.0, 100 % reaches silence; FM 100 % is a
  semitone each way at 5 Hz (940.7-1059.3 Hz for 1 kHz); rotation +-90 is hard left / right at constant power, behind is
  centred and darker; PAN 100 reaches hard left and right, 50 half way, 0 is unity; SYNC lands on the expected phase;
  bypass is exact; no latency. Under 1% of one core at 96 kHz stereo.
- RANGE is skewed so 90 sits at the top of its knob (as the design shows), giving finer control over 0-180.
- The chain button between CENTER and RANGE switches the rotation on and off.
- Presets: Default, Slow Swirl, Vintage Tremolo, Wide Vibrato, Rotary Speaker, Chopper, Auto-Pan 8ths, Seasick,
  Underwater, Ring Mod, Wide Auto-Pan, Pan Tremolo.

## EXCLA TAPE
- Record: INPUT -> pre-emphasis -> tape saturation (4x oversampled) -> de-emphasis. Playback: wow and flutter, the
  repro head (head bump, low-end roll-off, top-end loss), hiss, OUTPUT, then the tape echo.
- FORMULA: 888 (early 60s: saturates first, grainiest, darkest), 811, 815 (70s: cleanest, flattest; the default).
  SPEED 15 / 7.5 ips (7.5 moves the head bump from about 55 Hz to 32 Hz, loses top end and saturates sooner).
  BIAS NOM / +3 / +5 (over-bias: duller, less distortion). SAT 0-30 drives the tape harder with the level matched at
  0 VU. LEVEL: drag the IN / OUT bars (-18 to +18 dB); with the link on they move in opposite directions.
- WOW / FLUTTER: DEPTH -50 is off, 0 the machine's reference amount, +50 sixteen times it; RATE 0.25x to 4x.
  NOISE adds hiss, -24 to +24 dB around the formula's own level (off by default). TRACKS 2, 3 or both (2 + 3: one
  each side, a slightly wider image).
- DELAY: a tape echo from the playback, 1-2000 ms or synced to the host tempo (1/32T to 1/1). SLAP is a single repeat
  (LEVEL -40 to 0 dB), FDBK repeats with LEVEL as the feedback. HP / LP filter the echo. INSRT adds the echo to the
  tape; SEND/RETURN outputs the echo alone.
- Latency: the oversampler plus the wow / flutter centre delay (341 samples, 7.1 ms, at 48 kHz), reported to the host.
- Measured with tools/tape_render.cpp: 815 at 15 ips is flat within 0.1 dB from 1 to 10 kHz at -30 dBFS with a
  +1.3 dB head bump at 55 Hz; 888 is 1.8 dB down at 10 kHz, +5 bias 2.6 dB down at 12 kHz, 811 at 7.5 ips 3.7 dB
  down at 10 kHz; third harmonic at 1 kHz: -42 dBc at 0 VU, -28 dBc 8 dB over (888: -23 dBc); reference wow and
  flutter swings a 1 kHz tone by 1.4 Hz; hiss -65 dBFS RMS at NOISE 0; the slap lands within a sample of the set
  time; feedback repeats decay by the set amount; bypass is exact. About 4% of one core at 96 kHz stereo.
- The design's transport is drawn in code, so the reels turn while the host plays (faster at 15 ips).
- Presets: Default, Vocal Tape, Sixties Slap, Warm Bus, Drum Crush, Bass Weight, Lo-Fi 888, Worn Tape, Dub Echo,
  Clean Glue.

## EXCLA PLATES
- INPUT -> bass cut and driver amplifier -> PREDELAY (0-500 ms) -> the plate -> TREBLE -> DRY/WET -> COLLAPSE ->
  OUTPUT L / R. The plate is a figure-of-eight allpass / delay tank (after Jon Dattorro's plate topology): mono in,
  stereo out, with slowly modulated allpasses so the tail stays smooth.
- PLATE A (big, bright, long), B (warmer, darker), C (smaller, mid-forward, short), D (airy, brightest). DAMPER 0-10
  sets the decay; the same number is shorter on C than on A (A: 1.2 s at 0 to 6 s at 10; C: 0.5 s to 2.6 s).
- BASS CUT 0-3 is a high-pass on the plate's input (off, 150 Hz, 400 Hz, 1 kHz); TREBLE a +-20 dB high shelf on the
  return; EQ switches both. DRIVE pushes the driver amplifier into saturation; ANALOG adds 50 Hz hum and hiss.
- DRY/WET defaults to 100 % (for an aux return); lower it to use the plate as an insert. The output faders are linked
  by the chain button; COLLAPSE folds the return to mono.
- Measured with tools/plates_render.cpp: plate A T60 1.25 s at damper 0, 2.2 s at 4, 5.5 s at 10; plate C 1.0 s at 4;
  the tail's left / right correlation is about 0; bass cut 3 takes 28 dB off a 200 Hz return; treble +10 lifts 9 kHz
  by 8.5 dB; silence stays silent with ANALOG off; 20 s of loud noise into the longest plate stays bounded; bypass is
  exact. About 1% of one core at 96 kHz stereo.
- The design's plate is drawn in code and glows with the reverb's level.
- Presets: Default, Vocal Plate, Snare Plate, Long Ballad, Dark Plate, Bright Air, Short Drum Plate, Vintage Drive,
  Sixties Send, Mono Plate.

## EXCLA NICE VOX
- The voice runs through a short-time spectrum (75 % overlap; latency 1024 samples at 44.1 / 48 kHz, reported). Each
  bin is compared with the voice's own smooth outline around it; what sticks out (a resonance, harshness, a sibilant
  whistle) is pulled down by as much as it sticks out, scaled by the band's amount. Left and right share the gains.
- LOW 20-300 Hz (boom, mud, proximity; it also lowers a low end that is heavy for the voice type), MID 300 Hz-4 kHz
  (narrowed with the two handles in the display), HIGH above 4 kHz: sibilance (peaks) or high (a broad shelf when the
  top is too bright). MALE / FEMALE moves the band focus and the low / high targets.
- The headphones in a knob play that band alone; DELTA plays what is removed; the dots switch bands off. DYN is a smooth
  leveller after the smoothing (0 = off). The arrow under the display sets Speed and Precision.
- Measured with tools/nicevox_render.cpp: transparent with every amount at 0 (error under 1e-7); MID at 100 takes 11 dB
  off a 2.5 kHz resonance while the rest of the mids move 0.2 dB; HIGH takes 11 dB off a 7 kHz whistle; LOW lowers a
  boomy low end by 12 dB; HIGH mode lowers a bright top by 11 dB; processed + delta equals the input; bypass is exact.
  About 2% of one core at 96 kHz stereo.
- Presets: Default, Gentle Polish, Rap Vocal, Female Pop, Harsh Singer, Boomy Mic, Sibilant Fix, Podcast Voice, Airy
  Female, Level & Smooth.

## EXCLA DELAY
- Two delay lines up to 8 s. DELAY is a note value (1/64T to 2 BAR) at the HOST tempo or at a BPM set on the display or
  with TAP, or a free time of 1 ms to 4 s (MS). Small time changes glide like tape; jumps crossfade, so there is no click.
- MODE: DUAL (left and right each echo themselves), PING PONG (the echoes alternate sides), L or R (one echo line,
  heard on that side only). FEEDBACK 180 % is unity loop gain; above that the echoes build into a saturated runaway
  that a soft clipper in the loop keeps bounded. HIPASS / LOPASS sit in the loop, so every repeat is filtered again
  (LINK or the wheel moves both). MODULATION: 0.1 Hz to 6 kHz on the delay time (chorus to FM).
- ANALOG off is clean (linear up to 0 dBFS); 1-4 add saturation and asymmetry, a darker tone, slow drift, hiss and (3, 4)
  50 Hz hum to the echoes. LOFI band-limits the echo to about 320 Hz-3.3 kHz with a little drive. DRY / WET keeps the dry
  at full level up to 50 % and the echoes at full level from 50 %. No latency.
- Measured with tools/delay_render.cpp: the echo lands on the exact sample at unity (0.00 dB, filters open, analog off);
  each repeat falls by the loop gain (-6.02 dB at FEEDBACK 90 %); ping pong and L / R keep the other side more than
  60 dB down; DEPTH 100 at 1 Hz swings a 1 kHz echo by +-19 Hz; time jumps add no step larger than the signal's own;
  FEEDBACK 200 stays under 0.4 (analog 4) or 1.6 (analog off) on loud noise; tails fade to silence. About 1.3% of one
  core at 96 kHz stereo with everything on.
- Presets: Default, Vocal Slap, Quarter Throw, Dotted Eighth, Ping Pong Eighths, Dub Echo, LoFi Phone, Chorus Slap,
  Haas Widener, Tape Space.

## EXCLA FLANGER
- A short delay swept by an LFO (sine or triangle; 0.01-10 Hz, or a note value locked to the host's tempo and position).
  DELAY (0.1-20 ms) is the longest delay of the sweep, DEPTH how far it reaches towards zero. TAPE emulates two-machine
  tape flanging: the dry is delayed by DELAY too and the sweep passes through it, so with the mix phase inverted the two
  cancel at the crossing (the through-zero jet). FEEDBACK (with its own phase switch) resonates the comb; the FILTER (low
  or high pass) shapes the flanged signal. STEREO offsets the right sweep by up to 180 degrees; STOP freezes it; LINK
  moves rate and depth inversely so the sweep keeps its pitch change. GAIN is the output (+-12 dB).
- Measured with tools/flanger_render.cpp: a 1 ms comb notches 500 Hz by 46 dB and leaves 1 kHz at 0.00 dB (inverted: the
  reverse); FEEDBACK 90 lifts the peaks 7.4 dB; tape through-zero cancels by 52 dB at the crossing; the sweep moves a
  2 kHz tone over 24 dB; full feedback on loud noise stays under 1.9; about 1% of one core at 96 kHz stereo.
- Presets: Default, Jet Through-Zero, Vocal Shimmer, Classic Tape Flange, Wide Stereo Sweep, Metallic Resonance, Slow
  Bar Sweep, Chorus Flange, Static Comb, Thin Jet (High Pass).

## EXCLA NS1
- One fader (0-100). The signal runs through a short-time spectrum (latency one frame: 1024 samples at 44.1/48 kHz, 2048
  at 88.2/96 kHz). The noise floor is learned continuously in every bin: it follows the quietest moments down at once and
  creeps up at 5 dB a second, so steady noise (hiss, hum, room tone, fans) is learned while a voice, which comes and goes,
  is not. Each bin gets a Wiener gain from a decision-directed signal-to-noise estimate (smooth, not "musical", residue);
  the fader raises the over-subtraction from 1 to 2.5 and the deepest cut from 0 to -42 dB. At 0 the sound passes
  untouched. Nothing is cut until the floor can be trusted: after a moment of steady sound, the first pause, or 3 s.
  Frames that touch digital silence (edits, dropouts) teach it nothing. Left and right share one set of gains.
- The meter shows the energy removed (0 to -48 dB), the readout under it the same in numbers.
- Measured with tools/ns1_render.cpp: steady white noise drops by 10.5 / 21.0 / 31.5 / 41.9 dB at 25 / 50 / 75 / 100 (the
  meter agrees); a voice in noise keeps its level within 0.1 dB while its pauses drop 16 dB (fader 40) or 28 dB (fader 70);
  from a cold start the first syllable is untouched and noise alone is learned within half a second; a noise 15 dB louder
  is learned within seconds; a held note keeps its level; about 2% of one core at 96 kHz stereo.
- Presets: Default (0), Gentle, Light Clean, Vocal Booth, Podcast, Home Mic, Noisy Room, Fan & AC, Heavy, Maximum (100).

## EXCLA MV2
- Two compressors in series and an output trim, as in the MV2. LOW LEVEL (0-48) is upward compression: its threshold
  sits at LOW - 48 dBFS and the most it adds is LOW dB; below the threshold the boost grows 0.6 dB per dB (6 dB knee).
  Material under -70 dBFS (the floor between takes) is left alone. HIGH LEVEL (0 to -48 dBFS) is the threshold of a 4:1
  soft-knee compressor with automatic makeup, so a 0 dBFS peak stays at 0 dBFS and the rest comes up. OUTPUT trims 0 to
  -48 dB. Peak detection with a 2 ms look-ahead (the reported latency): the boost is gone before a loud note arrives.
  Left and right share one gain. At 0 / 0 / 0 the sound passes untouched.
- Meters: the boost and the cut now (the numbers under them hold the most; click to reset), the output level, and a
  light that turns red past 0 dBFS. Dither (the Waves MV2 applies it) is left out: hosts work in floating point.
- Measured with tools/mv2_render.cpp: LOW 24 lifts sines at -30 / -40 / -60 dBFS by 3.6 / 9.6 / 21.6 dB and leaves -6 and
  -18 dBFS alone; HIGH -24 keeps a 0 dBFS peak at 0.0 dB and lifts -12 / -40 dBFS by 9.0 / 18.0 dB; together, LOW 20 and
  HIGH -20 squeeze 42 dB of range to 19 dB without passing 0 dBFS; a -6 dBFS note after a pause at LOW 48 starts within
  0.3 dB of its steady level; a 0 dBFS note from silence at HIGH -30 peaks at +0.05 dB; about 0.3% of one core.
- Presets: Default, Vocal Lift, Rap Vocal, Podcast, Thick Vox, Breath Up, Drum Bus, Bass Even, Loud Mix, Glue.

## EXCLA VOCAL RIDER
- Rides the vocal's gain toward a TARGET level (0 to -42 dBFS, default -21), no latency. The level is read after a 60 Hz
  high pass (RMS over 20 ms with FAST, 80 ms with SLOW); a phrase counts while a quicker reading sits above TARGET - 24 dB
  (VOCAL SENSITIVITY moves that down or up 12 dB; 3 dB hysteresis, 150 ms hold; the Ride / Idle lights show it). While a
  phrase is sung the RIDER moves (about 40 ms FAST, 200 ms SLOW) so the vocal sits at the target, never past RANGE MIN /
  MAX (default -6 / +6 dB); between phrases it glides to the IDLE arrow. MUSIC SENSITIVITY: with the instrumental on the
  optional sidechain, the target rises by half of how far the music sits above TARGET - 6 dB (moved by the sensitivity),
  up to 12 dB; the grille shows how much. AUTOMATION: OFF rides; WRITE rides and sends the moves to the RIDER parameter
  (from the interface, which must be open); READ plays the RIDER automation instead. Dragging the RIDER overrides while
  held. The + over the RIDER sets the target from the level the vocal was just sung at. OUTPUT trims -12 to +12 dB.
- Measured with tools/vocalrider_render.cpp: phrases at -30, -12, -27 and -15 dBFS come out within 0.4 dB of each other
  (-20.6 to -20.8 dBFS at the -21 target); the ride stops at the range; it rests at the idle position between phrases;
  a -50 dBFS floor is Idle at sensitivity 0 and Ride at +12; music at -14 dBFS on the sidechain lifts the vocal 7.9 dB
  (2.0 dB at music sensitivity -12); FAST reaches 90% of a 6 dB ride in 132 ms, SLOW in 581 ms; READ applies the RIDER
  exactly; about 0.6% of one core.
- The shared processor base gained an optional sidechain input (off for every other plugin); HostCheck now also switches
  the sidechain on and feeds it.
- Presets: Default, Lead Vox, Rap, Gentle, Wide, Podcast, Backing, Live, Quiet, Big Mix.

## EXCLA EQ
- Six bands, zero latency. Shapes: BELL, LOW / HIGH SHELF, LOW / HIGH CUT, NOTCH, BAND PASS and TILT SHELF; FREQ 10 Hz to
  30 kHz, GAIN -30 to +30 dB, Q 0.025 to 40. Shelves, cuts, band pass and tilt take slopes of 6, 12, 18, 24, 36, 48, 72 or
  96 dB/oct: cuts are Butterworth of that order and shelves are Butterworth shelves (Holters / Zolzer), so a steeper shelf
  narrows the transition around the same half-gain point; Q 1 is the smooth shape and more adds a bump at the corner. Each
  band works on both channels, the MID, the SIDE, or LEFT / RIGHT only. Every section is a biquad from the bilinear
  transform, pre-warped; parameter moves glide over 30 ms with the coefficients refreshed every 32 samples.
- The display draws the curve as it sounds (within 0.15 dB) over a pre / post spectrum analyzer (4.5 dB/oct tilt); drag a
  point for frequency and gain, scroll on it for Q, double-click it to switch the band off, right-click it for shape, slope
  and placement. The range chip sets 3, 6, 12 or 30 dB. EQ SKETCH (the pencil): draw a curve and the gain bands follow it.
  GAIN SCALE (0 to 200 %) scales every gain; AUTO GAIN offsets the curve's average over a pink spectrum; SOLO plays the
  selected band's region alone; OUTPUT -36 to +36 dB. Undo / redo of every change and A / B with COPY.
- Measured with tools/eq_render.cpp: six bands at 0 dB are bit-transparent; bells, shelves, cuts, notch, band pass and
  tilt land where they should (a 24 dB/oct cut is -3.01 dB at the corner and -24.25 dB an octave on, the same at 44.1, 96
  and 192 kHz); MID / SIDE and LEFT / RIGHT leave the other part untouched; AUTO GAIN holds a +9 dB high shelf on pink noise
  to -0.8 dB; the sketch finds the gains of a drawn curve within 0.1 dB; after random automation the impulse response
  matches a freshly loaded instance within 0.001 dB; six 96 dB/oct bands on stereo at 96 kHz take about 1.2% of one core.
- HostCheck: random automation may ask for far more gain than the 36 dB ceiling (six bands boosted at 200 % gain scale);
  after the automation run every parameter goes back to its default and the plugin must come back to normal levels.
- Presets: Default, Vocal Clean, Vocal Air, Kick Punch, Bass Tight, Master Polish, Low Cut, De-Mud, Telephone, Wide Air.

## EXCLA LIMITER
- A lookahead brickwall limiter. GAIN (0 to +30 dB) pushes into it; OUT (-30 to 0 dB) is the ceiling. Two stages ask
  for gain reduction: a transient stage (exactly what each peak needs) and a leveling stage that follows a share of it with
  ATTACK and RELEASE (0 to 10 s). The larger demand goes through a sliding minimum and a moving average as long as the
  LOOKAHEAD (0 to 5 ms), so the gain glides down and arrives exactly at the peak; then it recovers with the style's
  transient release (scaled by RELEASE, slower while the leveling stage is busy). STYLES (Transparent, Punchy, Dynamic,
  Allround, Aggressive, Modern, Bus, Safe) set the leveling share, the transient release, how program-dependent it is
  and how much of the lookahead the ramp uses. CHANNEL LINKING: TRANSIENTS and RELEASE, 0 to 100 %. The delay is always
  the longest lookahead, so the latency doesn't move with LOOKAHEAD.
- TRUE PEAK limiting runs at least 2x oversampled (4x sinc detection with a parabolic refinement); OVERSAMPLING 2x, 4x or
  8x uses linear-phase halfband stages and a sharper last filter (flat to 0.45 of the session rate). After the filters a
  1 ms peak guard catches what they lift. DITHER: 16 bit, 16 bit noise shaped, 20 or 24 bit TPDF. ADVANCED: DC offset
  filter, audition limiting. UNITY GAIN for monitoring at the input level. Undo / redo and A / B.
- Display: five seconds of gain reduction over the input and output levels, output meters (true or sample peak), the
  output peak and the most gain reduction, loudness (ITU-R BS.1770: momentary, short-term, integrated with both gates).
- Measured with tools/limiter_render.cpp: bit-exact below the ceiling (only delayed); sample peaks never over the ceiling
  in any style; with TRUE PEAK, +14 dB of drums-and-noise into -1.0 comes out at -1.02 to -1.09 dBTP measured on the
  ideal band-limited reconstruction (8x FFT), also at 2x, 4x and 8x; the ramp starts exactly LOOKAHEAD before a spike;
  AGGRESSIVE recovers in 10 ms, TRANSPARENT 600 ms, SAFE 1050 ms; oversampling cuts the aliasing of hard limiting from
  -32 dB to -44 dB (2x) and -67 dB (8x); loudness matches BS.1770 within 0.01 LU (-20.00 LUFS for a -20 dBFS 997 Hz tone,
  -3.01 LUFS for a mono full-scale one, silence gated out); dither lands on the 16 bit grid at -96 dBFS; AUDITION plus the
  output equals the input with GAIN; random automation stays finite and under 0 dBFS; about 3.5 % of one core at the
  default settings (TRUE PEAK, 2x inside), 12 % at 8x.
- Presets: Default, Streaming -14, Loud Master, Transparent, Punchy Beat, Vocal Catch, Bus Glue, Club Loud, Safe Broadcast,
  Clean 2x.

## EXCLA AIR
- Two bands are added in parallel to the untouched signal. MID AIR (0-100) adds a wide presence band around 5 kHz (a
  bell, up to +10 dB); HIGH AIR (0-100) adds the difference between a +12 dB high shelf at 9 kHz and the input, so any
  share of it is still a smooth shelf (up to +12 dB at 16 kHz). Both knobs brighten a full mix straight away; nothing
  is ever cut.
- Dynamic: each added band runs through a 3:1 soft-knee compressor whose threshold sits above normal mix levels
  (-14 / -18 dBFS band level), so a mix gets the lift and only very loud, bright peaks (sibilance, cymbals) are held
  back. One detector per band for both channels, so the image stays put.
- Harmonic: the band under each one (2.4 kHz for MID, 4 to 10 kHz for HIGH) is squared and normalised by its own peak
  (a pure second harmonic that follows the level and can never spike), and the octave above is added with the band. The
  squarer's input is band-limited under a quarter of the sample rate, so the harmonics stay under Nyquist.
- LINK moves the two knobs together (each keeps its distance). TRIM -12 to +12 dB. POWER (bottom left, and the header)
  is a true bypass after a 20 ms crossfade. No latency.
- AIR meter: the output level in dBFS on an arc (-Inf, -96, -48, -24, -12, -6, -3, +): RMS (300 ms) lights the arc and
  rides it as a ball, the peak is a bright line, the end turns red over 0 dBFS.
- Measured with tools/air_render.cpp: bit-exact at 0 / 0; MID AIR 100 gives about +10 dB at 5 kHz and under 3 dB at
  1 kHz; HIGH AIR 100 gives about +12 dB at 16 kHz, over 7 dB at 12 kHz and under 3 dB at 5 kHz. On pink noise at
  -14 dBFS (a mix level) the 5 kHz / 12 kHz lift is +3.5 / +3.8 dB at 35, +4.8 / +5.2 dB at 50 and +8.2 / +8.6 dB at
  100 (the previous version gave +0.3 to +1.1 dB). Second harmonics at -17.8 dB (MID) and -12.8 dB (HIGH); a 14 kHz
  tone at 44.1 kHz folds nothing above -65 dB; random automation at 44.1 to 192 kHz stays finite.
- Presets: Default, Vocal Air, Vocal Presence, Rap Vocal, Bright Mix, Master Sheen, Drum Snap, Acoustic, Pads and Keys,
  Max Air.

## EXCLA VERB
- 22 MODES on one engine: an 8-line feedback delay network (Householder matrix) whose line lengths, diffusion, modulation
  type (chorus, random, chaotic with tape saturation, ensemble), early reflections, tone and converter grit are set by
  the mode: Concert Hall, Bright Hall, Plate, Room, Chamber, Random Space, Chorus Space, Ambience, Sanctuary, Dirty Hall,
  Dirty Plate, Smooth Plate, Smooth Room, Smooth Random, Nonlin (a gated / reverse tapped delay), Chaotic Hall, Chaotic
  Chamber, Chaotic Neutral, Cathedral, Palace, Chamber1979, Hall1984. The box at the bottom describes the mode and colour.
- COLOR: 1970s (8th order band limit at 10 kHz before and after, darker, noisy modulation), 1980s (full bandwidth,
  brighter, noisy modulation), NOW (clean). Mode and colour changes fade the reverb out and back in (no clicks).
- MIX, PREDELAY (0-500 ms), DECAY (RT60, 0.2-70 s). DAMPING: a high shelf in the feedback cuts HighShelf dB (0 to -24)
  above HighFreq on every pass; BassMult (0.25-4 X) is the decay below BassFreq (100 Hz-10 kHz) as a multiple of DECAY.
  SHAPE: Size (the line lengths, gliding), Attack (a six-tap smear of the onset; Ambience: reflections against tail;
  Nonlin: gated, decaying, reverse). DIFF: Early (four input allpasses a side), Late (an allpass in every line). MOD:
  Rate (0.01-10 Hz), Depth. EQ: HighCut, LowCut on the reverb. True stereo, no latency.
- Measured with tools/verb_render.cpp: MIX 0 is bit-exact dry; DECAY 1 / 4 / 10 s measures 0.95-0.99 / 3.68-3.81 /
  9.15-9.50 s across hall, plate, room, chamber, space, cathedral and palace families; BassMult 2.5 gives 2.2x the decay at
  150 Hz; a -12 dB shelf at 4 kHz puts the tail's 10 kHz 19 dB lower; the reverb starts exactly at the pre-delay; ATTACK
  100 moves the onset's energy centre from 161 to 259 ms (Concert Hall); left / right correlation 0.002; 1970s puts
  -43 dB of the reverb above 13 kHz (Now: -11 dB); Nonlin's gate falls 99 dB; all 22 modes x 3 colours at DECAY 70 s,
  BassMult 4 and full modulation stay bounded; cycling modes while playing steps at most 0.22; about 2 % of one core.
- Presets: Default (Concert Hall, 1970s), Vocal Plate, Big Vocal Hall, Drum Room, Snare Plate, Lush Pad, Ambience Air,
  Dark Cathedral, Gated Snare, 80s Hall.

## EXCLA TUNE: what it does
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
cmake --build build --config Release --target ExclaTune_AU ExclaTune_VST3 ExclaEsser_AU ExclaEsser_VST3 Excla2A_AU Excla2A_VST3 Excla76_AU Excla76_VST3 ExclaMB_AU ExclaMB_VST3 ExclaExciter_AU ExclaExciter_VST3 ExclaEQP1A_AU ExclaEQP1A_VST3 ExclaChannel_AU ExclaChannel_VST3 ExclaDoubler_AU ExclaDoubler_VST3 ExclaSaturator_AU ExclaSaturator_VST3 ExclaMovement_AU ExclaMovement_VST3 ExclaTape_AU ExclaTape_VST3 ExclaPlates_AU ExclaPlates_VST3 ExclaNiceVox_AU ExclaNiceVox_VST3 ExclaDelay_AU ExclaDelay_VST3 ExclaFlanger_AU ExclaFlanger_VST3 ExclaNS1_AU ExclaNS1_VST3 ExclaMV2_AU ExclaMV2_VST3 ExclaVocalRider_AU ExclaVocalRider_VST3 ExclaEQ_AU ExclaEQ_VST3 ExclaLimiter_AU ExclaLimiter_VST3
```

GitHub Actions (`.github/workflows/build.yml`) builds Mac and Windows on every push, runs `auval` (the same check Logic
uses), the host stress test and pluginval, and uploads installers. Tag a commit `v1.0.0` to publish a release.

### Mac install without an Apple Developer account
`install-mac.sh` installs the latest release from Terminal in one line (see docs/INSTALL.md). curl downloads are not
quarantined, so the unsigned (ad-hoc signed) plugins load in Logic with no Gatekeeper prompt. The unsigned .pkg also
works after one **Open Anyway** in Privacy & Security. Loose plugin bundles downloaded in a browser do not: macOS
quarantines them and "Open Anyway" does not apply to plugins. `.github/workflows/test-mac-installer.yml` runs the
one-liner on a clean Apple Silicon Mac and validates every Audio Unit.

### Signed Mac installer
Add these repository secrets and the workflow signs and notarises automatically:
`MACOS_CERT_P12` (base64 Developer ID Application .p12), `MACOS_INSTALLER_CERT_P12` (base64 Developer ID Installer .p12),
`MACOS_CERT_PASSWORD`, `APPLE_ID`, `APPLE_TEAM_ID`, `APPLE_APP_PASSWORD` (app-specific password).

## Developer tools
- `EngineRender` (tools/render.cpp), `EsserRender` (tools/esser_render.cpp), `TwoARender` (tools/twoa_render.cpp), `SevenSixRender` (tools/sevensix_render.cpp), `MBRender` (tools/mb_render.cpp), `ExciterRender` (tools/exciter_render.cpp), `EQP1ARender` (tools/eqp1a_render.cpp), `ChannelRender` (tools/channel_render.cpp), `DoublerRender` (tools/doubler_render.cpp), `SaturatorRender` (tools/saturator_render.cpp), `MovementRender` (tools/movement_render.cpp), `TapeRender` (tools/tape_render.cpp), `PlatesRender` (tools/plates_render.cpp), `NiceVoxRender` (tools/nicevox_render.cpp), `DelayRender` (tools/delay_render.cpp), `FlangerRender` (tools/flanger_render.cpp), `NS1Render` (tools/ns1_render.cpp), `MV2Render` (tools/mv2_render.cpp), `VocalRiderRender` (tools/vocalrider_render.cpp), `EQRender` (tools/eq_render.cpp) and `LimiterRender` (tools/limiter_render.cpp): run each engine over raw audio with any settings.
- `-DEXCLA_DEV_TOOLS=ON` adds `HostCheck` (loads a VST3 like a DAW and stress-tests it) and `UISnapshotTune` / `UISnapshotEsser` / `UISnapshotTwoA` / `UISnapshotSevenSix` / `UISnapshotMB` / `UISnapshotExciter` and one per newer plugin (render each interface to PNG).

## Licences
- JUCE 9 under the JUCE licence (Starter tier is free below US$20k annual revenue; check the current EULA before selling).
- Archivo and Inter fonts: SIL Open Font License 1.1 (see Resources/fonts). CMake downloads the font files on first configure, pinned by SHA-256.
