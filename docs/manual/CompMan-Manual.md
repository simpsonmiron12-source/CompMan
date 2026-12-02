# CompMan User Manual

**CompMan by OCR Audio**: compressor, gate, expander and de-esser, with an opto stage, dual release, transformer colours, a 3-band multiband, a 4-band EQ, Ghost Duck, Groove Lock, Reference Match, loudness metering and Comp Coach.

---

## 1. Installing

**Windows:** run `CompMan-x.x.x-Windows-Setup.exe`. The VST3 goes to `C:\Program Files\Common Files\VST3`, where every DAW looks. Tick *Standalone app* if you want CompMan without a DAW.

**Mac:** open `CompMan-x.x.x-macOS.pkg`. Choose VST3, Audio Unit (for Logic and GarageBand) and/or the app.

Then open your DAW and rescan plugins. CompMan is listed under **OCR Audio**.

| DAW | Where to find it |
|---|---|
| FL Studio | Mixer slot ▸ *More plugins* (rescan via *Options ▸ Manage plugins ▸ Find plugins*) |
| Ableton Live | Browser ▸ Plug-Ins ▸ VST3 ▸ OCR Audio |
| Logic Pro | Audio FX ▸ Audio Units ▸ OCR Audio ▸ CompMan |
| Studio One / Cubase / Reaper / Bitwig | Effects ▸ VST3 ▸ OCR Audio |

## 2. Trial and your free license

CompMan runs as a **full 30-day trial**: nothing is locked. The badge at the top right shows *TRIAL - n DAYS LEFT*.

**Get your license:** press **FREE DOWNLOAD** on the OCR Audio website and enter your email. Your lifetime license (`OCRA-XXXX-XXXX-XXXX`) appears on the page and is emailed to you. The same license works for **every** OCR Audio plugin.

**Activate:** click the badge, paste the key and press **Activate**. CompMan contacts the OCR Audio license server once. After that it is **unlocked forever on this computer** and never needs the internet again. Every other OCR Audio plugin on this computer unlocks too.

- Your license is personal and works on **one computer**. Reinstalling or using another DAW on the same computer is fine.
- If the trial ends without a key, CompMan goes **silent** (your track is muted) and a panel asks for the key. Enter it and the sound comes straight back.
- New computer? Contact OCR Audio support and we'll free your key so you can activate it there.

## 3. Quick start

1. Put CompMan on a track and play audio.
2. Pick a **preset** from the bar at the top, or start from *Init*.
3. Turn **THRESHOLD** down until the **GR** (gain reduction) meter moves about 3–6 dB on the loud parts.
4. Set **RATIO**: 2–4:1 for gentle control, 6–10:1 for firm control.
5. Set **ATTACK**: slower (10–30 ms) keeps punch, faster (0.5–3 ms) tames peaks. Set **RELEASE** so the GR meter recovers between hits.
6. Open **COMP COACH**. It tells you in plain English if something is off, with a one-click **FIX**.

**Tips:** double-click any knob to reset it. Drag the window's bottom-right corner to resize. **UNDO / REDO** work on every change, including presets and fixes.

## 4. The top bar

- **Presets:** ◀ ▶ to step through, or pick from the list. **SAVE** stores your own; **DEL** deletes your own presets. There are 25 factory presets.
- **UNDO / REDO**
- **A / B / COPY:** two complete settings slots for instant comparison. COPY puts the current settings in the other slot. Both are saved with your project.
- **MANUAL:** opens this manual.

## 5. Toolbar

| Control | What it does |
|---|---|
| **Mode** | *Compressor*, *Gate*, *Expander* or *De-esser* (see section 7) |
| **Stereo** | *Stereo*, *Mid/Side*, *Mid only* (compress the centre, leave the width alone) or *Side only* |
| **OS** | Oversampling (2x/4x/8x) for cleaner saturation and clipping. It adds a little latency. |
| **Saturation** | Tube, Tape or Diode flavour for DRIVE |
| **Key** | What the compressor listens to: its own input, or the external sidechain |
| **AUTO GAIN** | Automatic make-up gain, so bypass comparisons are fair |
| **CLIPPER** | Soft clipper on the output. Nothing gets past CEILING. |
| **SC LISTEN** | Hear exactly what the detector hears |
| **Latency** | What CompMan reports to your DAW. Your DAW compensates automatically. |

## 6. The screens

- **Dynamics History:** the last ~6 seconds of input (filled), output (purple line) and gain reduction (pink).
- **Character Morph:** drag the dot to blend four classic compressor types. **VCA** is clean and precise. **FET** is fast and aggressive with bite. **OPTO** is smooth and program-dependent. **VARI-MU** is glue, with the ratio rising as you push it. Double-click to centre.
- **Transfer Curve:** the input → output curve for the current mode. The white dot is the live signal.
- **Levels:** IN / GR / OUT LED meters with peak hold.

## 7. Modes

**Compressor:** turns loud parts down above THRESHOLD by RATIO.

**Gate:** silences what's below THRESHOLD (for drum bleed, amp hiss, breaths).
- **RANGE** becomes **FLOOR**: how far the gate closes. 40 dB is nearly silent, 10 dB is a gentle dip.
- **ATTACK** is how fast it opens, **HOLD** keeps it open, **RELEASE** is how fast it closes.
- It has 4 dB of built-in hysteresis, so it doesn't chatter.

**Expander:** a gentle gate. Signal below THRESHOLD is pushed down by RATIO (2:1 means 10 dB under becomes 20 dB under). It cleans up without obvious gating.

**De-esser:** tames harsh S and T sounds.
- Set **DE-ESS FREQ** on the SIDECHAIN page. Sibilance usually lives at 5–9 kHz.
- Lower THRESHOLD until only the S sounds move the GR meter.
- **SPLIT BAND** on: only the highs are turned down, so the voice stays full. Off: the whole signal dips.
- Use **SC LISTEN** to hear exactly what it reacts to.

## 8. Dynamics row

| Knob | Meaning |
|---|---|
| INPUT | Gain into CompMan |
| THRESHOLD | Where the action starts |
| RATIO | How strong. In Expander mode it's the expansion ratio. |
| KNEE | Soft (wide) or hard (0 dB) transition |
| ATTACK / HOLD / RELEASE | Timing (see Modes for how they behave in gate/expander) |
| LOOKAHEAD | Sees peaks coming, up to 20 ms. Adds the same latency. |
| RANGE | Maximum gain reduction (FLOOR in gate mode) |
| OUTPUT | Final level |

## 9. CHARACTER page

- **PHRASE:** Phrase-Aware Release. It holds steady inside a musical phrase and lets go quickly in the gaps between phrases.
- **TRANSIENT / BODY:** how much the *hit* and the *tail* are compressed. Transient 0% keeps every crack and Body 150% thickens the sustain, which suits drums.
- **UPWARD:** lifts quiet details toward the threshold (fades out near the noise floor).
- **DRIVE:** analog-style saturation after compression.
- **LINK:** stereo link (100% = both sides move together).
- **MIX:** parallel compression (blend dry and compressed).
- **CEILING:** clipper ceiling (turn on CLIPPER in the toolbar).

## 10. SIDECHAIN page

Shapes what the detector hears (not what you hear). The curve shows the filter.
- **SC HPF:** ignore the low end so the kick and 808 don't make the whole mix pump.
- **SC LPF:** ignore the highs (cymbals, hiss).
- **EQ FREQ / EQ GAIN:** a bell. Boost it to make CompMan react *more* to a frequency, cut it to react *less*.
- **DE-ESS FREQ / SPLIT BAND:** for De-esser mode.

**External sidechain:** route another track (e.g. your kick) to CompMan's sidechain input, then choose *Key: Sidechain* in the toolbar. Ghost Duck uses the sidechain on its own, whatever Key is set to.

## 11. GHOST DUCK / GROOVE page

**Ghost Duck** ducks **only the frequency band you choose** when a trigger plays. A classic use is the kick carving just 30–120 Hz out of the 808, so its top end and distortion stay full.
1. Route the kick to CompMan's sidechain input. In FL Studio, right-click the arrow to the mixer track and choose *Sidechain to this track*. In Ableton, use the sidechain section of the device. In Logic, use the *Side Chain* menu at the top of the plugin.
2. Press **DUCK ON** and choose source *Sidechain*.
3. Press **LEARN** and play for 3 seconds. CompMan finds the band. Or set **LOW / HIGH** yourself.
4. Set **DEPTH**, **TRIGGER** (how loud the sidechain must be), **ATTACK** and **RELEASE**.

**Groove Lock** pumps in time with your DAW's tempo, with **no routing**. Choose source *Groove Lock* and a rate (1/4, 1/8, triplets T, dotted .). **ATTACK** here is how early it starts *before* the beat. CompMan knows where the next beat is, so it's fully down exactly on the beat with zero latency. **CURVE** goes from smooth recovery (0%) to snappy pump (100%).

**MIDI notes:** choose source *MIDI notes* and send notes to CompMan. Each note triggers the duck, and velocity sets the depth.

## 12. REFERENCE MATCH page

1. **LOAD REFERENCE:** a finished song whose punch and density you love (WAV, AIFF, FLAC, OGG, MP3).
2. Play your track through CompMan for a few seconds.
3. Press **MATCH**. CompMan tries about 165 settings on your actual audio and applies the closest one.

The screen compares **Crest** (how far peaks stick out), **Punch** (how hard transients jump out) and **Range** (how much the loudness moves) for the reference, your track and the result, with a match score. **UNDO** reverts a match. Reference Match works in Compressor mode.

## 13. LOUDNESS page

These readings follow the EBU R128 / ITU BS.1770 standards, measured on CompMan's output.
- **Momentary** (0.4 s), **Short-term** (3 s) and **Integrated** (the whole song, gated) in LUFS.
- **Range (LRA):** how much the loudness varies.
- **True Peak:** catches peaks *between* samples. Keep it under −1 dBTP for streaming.
- **Target:** −23 Broadcast, −16 Podcast, −14 Streaming, −11 Loud Pop, −9 Club/Rap, −7 Max Loud. **MATCH LOUDNESS** sets OUTPUT so you land on it. **RESET METER** starts a new measurement.

## 14. COMP COACH page

Comp Coach watches what CompMan is doing and explains it in plain English, most important first. It checks for:
- clipping
- no compression happening
- a compressor that never lets go
- flattened punch
- very heavy settings
- a release longer than a beat at your tempo
- bass distortion from very fast timing
- unfair louder/quieter comparisons
- drive without oversampling
- a missing Ghost Duck sidechain
- being off your loudness target
- gate and de-esser problems

Press **FIX** to apply a suggestion (one Undo step). The tab shows how many warnings are waiting.

## 15. PRO page

Stages from high-end studio compressors, all optional:

| Control | What it does |
|---|---|
| **OPTO STAGE** + **OPTO THRESH** | A gentle 2:1 optical leveller **before** the main compressor, with a two-stage (fast then slow) release. It's like two compressors in series: the opto smooths, the main compressor shapes. The bar on the screen shows the opto's own gain reduction. |
| **DUAL RELEASE** + **SLOW REL** + **AVERAGE** | Short peaks recover with the normal RELEASE; anything that keeps compressing longer than AVERAGE recovers with SLOW REL. Mix-bus glue without pumping. |
| **AUTO THRESHOLD** | The threshold follows the input level, so a quiet verse and a loud chorus get the same amount of compression. |
| **DELTA LISTEN** | Hear only what the compressor takes away. Useful for setting attack (you'll hear the clicks of the transients) and release. |
| **TOPOLOGY** | *Auto* follows the Morph pad. *Feed-forward* is precise and modern. *Feedback* listens to its own output for a smoother, vintage response. |
| **DETECTOR TILT** | Makes the detector hear less bass and more mids/highs, so a big low end doesn't make the whole mix pump. |
| **TRANSFORMER** | Output colour: *Nickel* = clean and open, *Iron* = warm low-mid weight, *Steel* = big lows and a crisp top. |

The **SIGNAL CHAIN** screen lights up every stage that's active, in the order the audio goes through them:
EQ (pre) ▸ Opto ▸ Compressor ▸ Multiband ▸ EQ (post) ▸ Transformer ▸ Output.

## 16. EQ page

A 4-band EQ: **low shelf**, **low-mid bell**, **high-mid bell** and **high shelf** (±18 dB).
- Drag a node on the curve to set frequency and gain (it switches the EQ on). Use the **mouse wheel** over a bell to change its width (Q). **Double-click** a node to reset it to 0 dB.
- **PRE** EQs the signal going into the compressor, which changes what it reacts to (for example, cut the lows so the kick doesn't pump the mix). **POST** EQs the final sound.

## 17. MULTIBAND page

Three bands (low / mid / high) after the main compressor, each with its own **THR**, **RATIO** and **GAIN**. The two crossovers (**LOW / MID**, **MID / HIGH**) use Linkwitz-Riley filters, so the bands add back up flat. **MB ATTACK** and **MB RELEASE** apply to all three bands. The screen shows each band's gain reduction live. The dry signal goes through the same crossover, so **MIX** (parallel compression) stays phase-aligned.

## 18. Troubleshooting

| Problem | Fix |
|---|---|
| CompMan isn't in my DAW | Rescan plugins. On Windows, check `C:\Program Files\Common Files\VST3\CompMan.vst3` exists. On Mac, check `/Library/Audio/Plug-Ins/VST3` and `/Library/Audio/Plug-Ins/Components`. |
| Mac says the installer "can't be opened" | Right-click the .pkg ▸ **Open** ▸ **Open** (only needed for builds that aren't notarized). |
| Windows says "Windows protected your PC" | Click **More info ▸ Run anyway** (only needed for builds that aren't code-signed). |
| Ghost Duck does nothing | The screen says *NO SIDECHAIN ROUTED*: route the trigger track to CompMan's sidechain, or use Groove Lock. |
| CompMan is silent and shows "trial has ended" | The 30-day trial is over. Get your free key from the website and activate (section 2). |
| "Already activated on another computer" | Each key works on one computer. Contact OCR Audio support to move it. |
| "Couldn't reach the license server" | Check your internet connection and try again. You only need the internet for this one step. |
| Out of sync with other tracks | Make sure your DAW's plugin delay compensation is on. CompMan reports its latency. |

---
*CompMan by OCR Audio.*
