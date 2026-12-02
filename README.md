<p align="center"><img src="docs/ocr_crown_purple.png" width="110"></p>

# CompMan v0.7.0 by OCR Audio

A hardware-style dynamics plugin (compressor, gate, expander and de-esser) in deep purple and black. It morphs between four classic
compressor types, releases in time with musical phrases, and compresses hits and tails separately.
It also ducks only the frequency band you choose (Ghost Duck), pumps in time with your DAW
(Groove Lock), matches the dynamics of any song you load (Reference Match), meters loudness to
the broadcast standard, and coaches you in plain English with one-click fixes (Comp Coach).
v0.7 adds studio-grade stages inspired by high-end hardware and software: an optical pre-stage, dual release,
feed-forward / feedback topology, detector tilt, output transformer colours, auto threshold, delta listen,
a 3-band multiband compressor and a 4-band EQ.

![CompMan](docs/compman_gui.png)

| Ghost Duck / Groove Lock | Reference Match |
|---|---|
| ![Ghost Duck](docs/compman_ghost_duck.png) | ![Reference Match](docs/compman_reference_match.png) |
| **Loudness** | **Comp Coach** |
| ![Loudness](docs/compman_loudness.png) | ![Comp Coach](docs/compman_coach.png) |
| **PRO stages** | **4-band EQ** |
| ![PRO](docs/compman_pro.png) | ![EQ](docs/compman_eq.png) |
| **Multiband** | **Trial ended** |
| ![Multiband](docs/compman_multiband.png) | ![Trial ended](docs/compman_trial_ended.png) |

## One click: BUILD EVERYTHING

Double-click **`CompMan-Builder.bat`** and press **BUILD EVERYTHING (Windows + Mac)**. It:
1. builds the Windows VST3 and standalone app and runs the tests
2. makes `CompMan-x.x.x-Windows-Setup.exe` (needs the free [Inno Setup 6](https://jrsoftware.org/isdl.php))
3. uploads to your private GitHub repo, which builds the Mac version, waits for it, and downloads `CompMan-x.x.x-macOS.pkg`. This needs the GitHub CLI and **Connect GitHub (first time)** done once.
4. puts everything in **`dist\Release\CompMan-x.x.x\`** and opens that folder

If a step can't run (for example GitHub isn't connected yet), it says why and still finishes the others.

## Quick start (Windows)

1. Install these free tools once:
   - **Visual Studio Build Tools**, with the "Desktop development with C++" workload: https://visualstudio.microsoft.com/downloads/
   - **CMake** (tick "Add to PATH"): https://cmake.org/download/
   - **Git**: https://git-scm.com/download/win
   - **GitHub CLI**, only needed for Mac builds: https://cli.github.com/
2. Double-click **`CompMan-Builder.bat`**.
3. Click **Check tools**, then **Build Windows**, then **Install VST3 into Windows**.
4. Rescan plugins in your DAW. In FL Studio: *Options > Manage plugins > Find plugins*.

The first build downloads JUCE, the framework the plugin is built on, so it takes a few minutes.

## Installers (what you give to customers)

| | Windows | macOS |
|---|---|---|
| File | `CompMan-0.5.0-Windows-Setup.exe` | `CompMan-0.5.0-macOS.pkg` |
| Installs | VST3 → `C:\Program Files\Common Files\VST3`, standalone app + Start-menu entry, uninstaller | VST3 → `/Library/Audio/Plug-Ins/VST3`, AU → `/Library/Audio/Plug-Ins/Components`, app → `/Applications` (each optional) |
| Made by | the cloud build, or **Build Windows installer** in the builder (needs free [Inno Setup 6](https://jrsoftware.org/isdl.php)) | the cloud build (`installer/mac/build-pkg.sh`) |

Both are branded with the OCR Audio crown. **They aren't code-signed yet.** Windows SmartScreen will say "unknown publisher" (users click *More info → Run anyway*). On a Mac, users right-click the .pkg and choose *Open*. The fix is to buy signing certificates (see "Still to add"). The Mac script already signs automatically once you set `MAC_INSTALLER_IDENTITY`.

## Mac build (no Mac needed)

In the same builder window:

1. **Connect GitHub (first time)**: logs you in and creates a *private* GitHub repo.
2. **Send to cloud and build**: GitHub builds macOS, Windows and Linux versions on its own machines.
3. **Check cloud status**: a Mac build takes about 8–15 minutes.
4. **Download builds**: the results go into `dist\Cloud`, including both installers.

Copy `CompMan-macOS.zip` to the Mac, double-click it, then double-click `install-mac.command`.
Don't unzip it on Windows first, because that breaks Mac plugins.

If you do have a Mac, you can build there with `tools/build-mac.sh` instead.

## Which DAWs it works in

| Format | DAWs | Status |
|---|---|---|
| VST3 (Windows) | FL Studio, Ableton Live, Cubase, Studio One, Reaper, Bitwig | ✅ |
| VST3 (macOS, Apple Silicon + Intel) | same as above, on Mac | ✅ |
| AU (macOS) | Logic Pro, GarageBand, plus most Mac DAWs (loads as an audio effect that also accepts MIDI) | ✅ |
| Standalone app | test without a DAW | ✅ |
| VST3 (Linux) | Bitwig, Reaper | ✅ |
| CLAP | Bitwig, Reaper, FL Studio 2024+ | ⚙️ optional: add `-DCOMPMAN_CLAP=ON` |
| AAX | Pro Tools | ❌ needs Avid developer account + PACE signing (see below) |

## Licensing: one free lifetime license per person, run by your Base44 site

Full guide: **[website/README-BASE44.md](website/README-BASE44.md)** · overview: [LICENSING.md](LICENSING.md)

- **30-day full trial**, then the plugin goes **silent** until a license is entered.
- FREE DOWNLOAD on your Base44 site gives each person one lifetime license, `OCRA-XXXX-XXXX-XXXX`, and emails it.
- It unlocks **every OCR Audio plugin**, forever, on **one computer**. Other computers are refused.
- Plugins only accept licenses signed with **your** key (RSA-2048), and check them offline after activation.
- No extra server: the license table and both functions live in Base44. Drop-in files are in `website/`.

**Set it up in the Builder:** `CompMan-Builder.bat` → **LICENSE SETUP**. It makes your key, a filled-in Base44 kit (.zip) and AI prompt, writes the plugin config, and tests your live site.
Until then, builds are unlocked **developer builds**: the Builder shows *Licensing: OFF* and BUILD EVERYTHING warns you.

## Code signing (removes the security warnings)

Add these as GitHub **repository secrets** (*Settings ▸ Secrets and variables ▸ Actions*). The cloud build then signs automatically, and without them it builds unsigned exactly as before.

| Secret | What it is |
|---|---|
| `MACOS_CERT_P12` | base64 of a .p12 export of your **Developer ID Application** + **Developer ID Installer** certificates (`base64 -i certs.p12`) |
| `MACOS_CERT_PASSWORD` | the .p12 password |
| `MACOS_DEV_ID_APP` | e.g. `Developer ID Application: OCR Audio LLC (TEAMID1234)` |
| `MACOS_DEV_ID_INSTALLER` | e.g. `Developer ID Installer: OCR Audio LLC (TEAMID1234)` |
| `APPLE_ID`, `APPLE_TEAM_ID`, `APPLE_APP_PASSWORD` | for notarization (an app-specific password from appleid.apple.com) |
| `WIN_CERT_PFX` | base64 of your Windows code-signing .pfx |
| `WIN_CERT_PASSWORD` | the .pfx password |

With all of these set, Mac users get a notarized .pkg that opens with no warnings, and Windows users see "Verified publisher: OCR Audio".

## What's new in v0.7.5
- **Mac: Universal, Apple Silicon and Intel versions.** Pick ALL or one of them in the Builder's Mac drop-down. Each version comes as a `.pkg` installer and as a `.zip` with `install-mac.command`.
- **Install instructions for unverified (not Apple-notarized) builds** are inside every Mac download: `INSTALL ON MAC - READ ME FIRST.txt` (source: `docs/INSTALL-MAC.txt`).
- Cloud builds start only from the Builder, so there are no more duplicate or cancelled runs.
- **Switch GitHub account** button.

## What's new in v0.7.3
- Mac cloud build: "Connect GitHub" now reuses your existing CompMan repository instead of failing with "Name already exists", and updates it automatically when you unzip a new CompMan version.

## What's new in v0.7.0
**Compression overhaul** (inspired by high-end mastering, bus and vari-mu hardware and modern software compressors; all original DSP, no trademarked names):
- **Opto pre-stage:** 2:1 optical leveller before the main compressor, with a program-dependent two-stage release. Two compressors in one box.
- **Dual release:** a fast release for short peaks plus a slow release for sustained compression, with an **Average** window that decides which one applies. Loud and transparent, with no pumping.
- **Topology:** Auto (follows the Morph pad), **Feed-forward** (precise) or **Feedback** (smooth vintage).
- **Detector tilt** (Medium/Strong): the detector hears less bass and more mids, so the low end stays big.
- **Output transformer:** Nickel (clean, open), Iron (low-mid weight, even harmonics), Steel (big lows, crisp top, odd harmonics).
- **Auto threshold:** keeps the same amount of compression when the input level changes.
- **Delta listen:** hear only what the compressor removes.
- **3-band multiband** (Linkwitz-Riley, sums flat): threshold, ratio and gain per band, two crossovers, attack and release.
- **4-band EQ** (low shelf, 2 bells, high shelf) with **Pre** or **Post** position and draggable nodes on a response curve.
- New pages **PRO / EQ / MULTIBAND** (nine tabs). The PRO page shows the whole signal chain lit up.

**Licensing rebuilt:** one lifetime `OCRA-XXXX-XXXX-XXXX` license per person, made and checked by your Base44 site, valid for every OCR Audio plugin on one computer. 30-day trial, then silence. The old keygen is removed.

Tested: 40 engine tests, the processor suite (including silence after the trial and every new stage in the chain), 16 end-to-end licensing tests running the real Base44 function code, and pluginval strictness 10 with three seeds.

## What's new in v0.6.1
- **Windows build fix:** two lines used JUCE's `jmin<long>`, which compiles on Mac/Linux but not with Visual Studio, because `long` is 32-bit on Windows. They now use the standard `std::min`. The fix was confirmed by reproducing the identical error with the Linux equivalent type.
- Cleaned up Visual Studio warnings: the preset values, the obsolete splash-screen flag, and the configure noise
- New **BUILD EVERYTHING** button: Windows + installer + Mac in one go

## What's in v0.6

**New in Phase 6**
- **Four modes** (toolbar):
  - **Compressor**
  - **Gate**, with a peak-hold detector and 4 dB hysteresis so it never chatters, a FLOOR control and hold
  - **Expander**: downward expansion, a gentle gate
  - **De-esser**, split-band or wideband. In testing it cut a 7 kHz "S" by 10 dB with the 300 Hz voice unchanged.
- **SIDECHAIN page:** SC HPF, SC LPF and a sweepable bell on what the detector hears, with a live filter-response display. Also the de-ess frequency and split-band switch.
- **Licensing:** 14-day trial, activation dialog, deactivation, and the keygen tool (see above). Python keys are cross-tested against the C++ verifier.
- **Code-signing hooks** for Mac (sign + notarize + staple) and Windows (signtool) in the cloud build
- **User manual:** a **MANUAL** button in the plugin header opens it. It's also in the Windows Start menu and both download zips (`docs/manual`).
- **UI polish pass:**
  - bigger, bolder, white typography
  - purple rim-lit screens
  - thicker, brighter knob arcs and LED meters
  - a larger glowing crown and wordmark
- Comp Coach now gives mode-aware advice (gate stays shut, de-esser not catching anything)

## What's in v0.5

**New in Phase 5: Loudness metering (EBU R128 / ITU BS.1770-4)**
- Momentary, short-term and integrated LUFS, loudness range (LRA) and 4x-oversampled true peak, measured on CompMan's output
- Tested against the EBU reference cases:
  - −23 dBFS 1 kHz test tone → **−22.99 LUFS** at 48 kHz and 44.1 kHz (the spec allows ±0.1)
  - Gated case → **−23.01**
  - LRA case → **10.00 LU**
  - True peak catches inter-sample peaks: −6.10 dBTP where sample peaks only show −9.03
- 60-second short-term graph with your target line
- Targets: −23 Broadcast, −16 Podcast, −14 Streaming, −11 Loud Pop, −9 Club/Rap, −7 Max Loud
- **MATCH LOUDNESS** sets the output so you land on target (one Undo step). **RESET METER** starts a fresh measurement.

**New in Phase 5: Comp Coach**
- Watches what CompMan is actually doing and explains it in plain English, most important first. It checks for:
  - clipping
  - a missing Ghost Duck sidechain
  - no compression happening
  - a compressor that "never lets go"
  - flattened punch
  - very heavy compression
  - a release longer than a beat at your tempo
  - bass distortion from very fast timing
  - unfair louder/quieter A/B comparisons
  - drive without oversampling
  - being off your loudness target
- Every tip with a **FIX** button applies the suggestion in one click (one Undo step). Healthy settings get a green thumbs-up.
- The tab shows how many warnings are waiting: **COMP COACH (2)**

**New in Phase 5: installers.** These are the branded Windows Setup.exe and macOS .pkg described above.

**From Phase 4: Reference Match**
- **Load a reference:** any finished song you love (WAV, AIFF, FLAC, OGG or MP3). CompMan measures its dynamics fingerprint in the background:
  - **Crest:** how far peaks stick out
  - **Punch:** how hard transients jump above the body
  - **Range:** how much the loudness moves
- **Play your track** through CompMan for a few seconds. It keeps listening.
- **Press MATCH:** CompMan runs its real engine on your audio with about 165 candidate settings (threshold, ratio, attack, release, transient/body, drive and clipper) and applies the closest. It's one Undo step, so Undo puts everything back.
- **Live display** of reference vs. your track vs. the result, with a match score. The result is only measured from audio processed with the current settings, so the numbers stay honest.
- In testing, a full load → listen → match run got **98% closer** to the reference fingerprint. On a drum loop matched to a heavily clipped master, crest went from 17.4 dB to 12.2 dB (the reference is 12.9 dB).
- The reference's fingerprint (not the audio) is saved with your session.

**New in Phase 4: hardware GUI overhaul + OCR Audio branding**
- A rack-unit faceplate: brushed black metal, rack ears with screws, and machined plates with engraved labels
- 3D knobs: knurled skirts that turn with the knob, machined caps with specular highlights, tick scales, and glowing gradient value arcs with bloom
- Recessed glass screens with bezels and reflections for the history, morph pad, transfer curve, Ghost Duck band and Reference Match
- Segmented LED meter ladders with peak hold
- Illuminated push-buttons with LEDs, and LCD-style selectors
- The OCR Audio crown in purple with a glow, and the OCR AUDIO / CompMan wordmark in the header
- A paged lower section: **CHARACTER**, **GHOST DUCK / GROOVE LOCK**, **REFERENCE MATCH**. The Dynamics row is always visible.
- The builder window shows the crown and OCR Audio too, and the standalone app uses the crown as its icon

**Identity changes (do this before release, not after):** the company is now **OCR Audio**, with manufacturer code `Ocra` and bundle ID `com.ocraudio.compman`. DAWs treat this as a new plugin, so re-add CompMan in any old test sessions. User presets now live in an `OCR Audio/CompMan/Presets` folder.

**From Phase 3: Ghost Duck + Groove Lock**
- **Ghost Duck:** sidechain ducking that only ducks the frequency band you choose. Put your kick on the sidechain and only the 30–120 Hz of your 808 or bass dips, so the top end, the distortion and the character stay full. The crossover sums back perfectly flat (tested to 0.001 dB). In testing, a sidechain kick ducked a 55 Hz 808 by 7.9 dB while 4 kHz content didn't move at all.
- **Learn:** press LEARN and play your sidechain (or the track itself) for 3 seconds. CompMan finds the band to duck.
- **Groove Lock:** tempo-synced pumping from your DAW's tempo, with no sidechain routing needed. It knows where the next beat is, so it starts ducking **before** the beat and is fully down exactly on it, with **zero latency**. Rates: 1/1 to 1/16, triplets and dotted notes. Without a running transport it free-runs at the host tempo.
- **MIDI-triggered ducking:** send MIDI notes to CompMan and each note triggers the duck, sample-accurate, with velocity setting the depth
- **Comp Key switch:** choose whether the main compressor listens to its own input or to the sidechain. With "Key: Internal", the sidechain only drives Ghost Duck.
- **Live ghost-band display** showing which frequencies are ducked, how deep right now, the beat phase and the tempo
- **8 new presets** (25 in total): Kick vs 808, Vocal Pocket, Full Sidechain, 1/4 Pump, Bass Only 1/4, 1/8 Trance Gate, Glue + Pump, MIDI Duck

**Routing the sidechain (Ghost Duck)**
- **FL Studio:** on the kick's mixer track, right-click the arrow to CompMan's track and choose "Sidechain to this track". Then, in CompMan's wrapper settings, set the sidechain input.
- **Ableton Live:** open the Sidechain section in the plugin's device view (the triangle at top-left) and pick the kick track as the source.
- **Logic Pro:** use the "Side Chain" menu at the top of the plugin window.
- **Groove Lock needs no routing at all.**

**From Phase 2**
- **Lookahead (0–20 ms):** sees peaks coming and catches the first hit cleanly. In testing it clamped a sudden hit 9 dB harder than with no lookahead.
- **Hold (0–500 ms):** keeps the gain reduction a moment longer before releasing. Good for pumping and for avoiding distortion on bass.
- **Stereo modes:** Stereo, Mid/Side, Mid only, Side only. In Mid only, the side signal comes through bit-for-bit untouched.
- **Oversampling:** off, 2x, 4x or 8x on the saturation and clipper, for cleaner, alias-free tone
- **Output clipper** with a ceiling knob. The output never goes past the ceiling.
- **SC Listen:** hear exactly what the detector hears
- **Presets:** 25 factory presets (vocals, rap, drum bus, snare, kick, 808, bass, mix bus, master, M/S, NY parallel, upward, pump, lo-fi), plus save and delete your own. FL Studio, Reaper and Cubase also see the factory presets in their own preset menus.
- **A/B comparison:** two complete settings slots plus Copy. Both slots are saved with your project.
- **Undo / redo**
- **Resizable window**, from 60% to 200%, remembered per project
- **Latency readout:** CompMan reports its exact latency to your DAW, so tracks stay in sync

**From v0.1**
- Downward and upward compression, threshold, ratio, knee, attack, release, range, mix, auto gain
- **Morph Pad** (VCA / FET / Opto / Vari-Mu), **Phrase-Aware Release**, **Transient / Body split**
- Tube / Tape / Diode saturation, sidechain HPF, external sidechain, stereo link
- Live dynamics history, live transfer curve, IN/GR/OUT meters, tooltips on everything

User presets are saved as `.compman` files in:
- Windows: `%APPDATA%\OCR Audio\CompMan\Presets`
- Mac: `~/Library/OCR Audio/CompMan/Presets`

**Quality checks passed**
- 37 engine checks, run on every build. They cover all dynamics modes, the sidechain EQ, Ghost Duck / Groove Lock, Reference Match, the EBU loudness cases, true peak, and Comp Coach.
- 36 plugin-level checks in a simulated DAW, including licensing (Python-made keys verified in C++, tampering, trial expiry, activation persistence, dropout timing)
- **pluginval at strictness 10 (maximum): passed** with three different random seeds, including the new GUI

## Still to add

**Next features**
- [ ] Comp Coach (plain-English feedback)
- [ ] Compact view

**Release / selling**
- [x] Brand IDs set: OCR Audio / `Ocra` / `com.ocraudio.compman`. Keep them unchanged from now on.
- [ ] Buy an Apple Developer ID ($99/yr) and a Windows code-signing certificate, then add them as secrets (the cloud build is ready)
- [ ] Base44 setup (website/README-BASE44.md), back up your key file, set `websiteUrl`
- [x] Installers (.exe / .pkg). Built, but not yet run on a real PC/Mac, so test-install both before shipping.
- [ ] AAX for Pro Tools (needs an Avid developer account + PACE/iLok signing)
- [x] Licensing + trial, user manual
- [x] Website free-download + license keys (Base44 function + widget). Connect it to your site.
- [ ] JUCE licence: free for personal use or under the revenue limit, but commercial closed-source sales above it need a paid JUCE licence. Check https://juce.com/get-juce

## Project layout

```
CompMan-Builder.bat          <- double-click: the builder window
CMakeLists.txt               <- build definition (downloads JUCE automatically)
Source/dsp/CompManEngine.h   <- the compressor engine
Source/PluginProcessor.*     <- parameters, oversampling, latency, A/B, sidechain, state
Source/PluginEditor.*        <- GUI: preset bar, A/B, Morph Pad, history, curve, meters, knobs
Source/CompManLookAndFeel.*  <- hardware look: knobs, screens, plates, buttons, meters
Source/PresetManager.*       <- factory + user presets
Source/dsp/Ducker.h          <- Ghost Duck + Groove Lock engine
Source/dsp/RefMatch.h        <- Reference Match fingerprint + settings search
Source/dsp/Loudness.h        <- EBU R128 / BS.1770 loudness meter
Source/dsp/Coach.h           <- Comp Coach rules + one-click fixes
Source/dsp/ProStages.h       <- 4-band EQ + 3-band multiband
Source/ocr_licensing/        <- reusable licensing module (trial, activation, offline token check)
website/                     <- Base44 functions + table, key maker, AI prompt, drop-in download widget
docs/manual/                 <- user manual (Markdown + branded HTML)
installer/                   <- Windows (Inno Setup) and macOS (.pkg) installers
assets/                      <- OCR Audio logo (compiled into the plugin)
tests/engine_test.cpp        <- engine unit tests
tools/                       <- build scripts (Windows, Mac, cloud, installer) + builder GUI
.github/workflows/build.yml  <- the cloud build (macOS + Windows + Linux)
```
