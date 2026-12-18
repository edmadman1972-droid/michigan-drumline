# Michigan Drumline

<img src="Resources/Images/outcold_logo.png" width="120" align="right" alt="Outcold Records">

An HBCU-style marching drumline instrument by Outcold Records: five pitched bass drums, a marching snare, quint tenors with spocks, and clash cymbals. It plays real drum recordings, has a **FILL** button that follows your song's tempo, six **cadence grooves**, **section size** controls from one player up to a full line, a **stadium reverb**, and a strip where you can switch any sound on or off or drop in your own samples. It builds as a VST3 and an AU plugin for Mac, plus a standalone app.

![Michigan Drumline](docs/preview.png)

## Download the Mac installer (easiest)

**https://github.com/edmadman1972-droid/michigan-drumline/releases/latest/download/Michigan-Drumline-Installer.pkg**

1. Open the link above. The installer downloads.
2. Double-click **Michigan-Drumline-Installer.pkg**. If macOS says it can't check the developer, open **System Settings > Privacy & Security**, scroll down and click **Open Anyway**, then open it again.
3. Click through the installer. It puts the VST3 (Reason, FL Studio, Ableton) and AU (Logic) in /Library/Audio/Plug-Ins, and the standalone app in Applications.
4. Quit and reopen your DAW. In Reason: **Preferences > Plugins**, rescan, make sure **Michigan Drumline** is turned on, then find it under Instruments (Outcold Records).

GitHub rebuilds the installer every time the code changes. All builds are listed under **Releases**.

## How to play it

| Key | Sound | Key | Sound |
|---|---|---|---|
| C1 to E1 | Bass 1 (lowest) to Bass 5 (highest) | B1, C2, C#2, D2 | Tenor 1 (highest) to Tenor 4 (lowest) |
| F1 | All five basses together | D#2, E2 | Spock 1, Spock 2 |
| F#1 | Snare | F2 | Crash |
| G1 | Rimshot | F#2 | Crash choke |
| G#1 | Buzz roll (hold the key) | G2 | Cymbal tap |
| A1 | Stick click | **C3** | **Fill** (same as the FILL button) |
| | | **C#3** | **Hold to play the groove** |

- **FILL**: plays a fill that suits your song's tempo (slow, mid or fast style) and, with **Land on 1**, ends right on the next bar with a full-line **hit on the one**. Every press is different.
- **CADENCE**: six grooves (Slow Drag, Stand Tune, Cadence A, Cadence B, Battle 1, Battle 2). **Auto** picks one from the tempo. Turn it on with the CADENCE button, or hold **C#3** in your track to play it only where you want it. Fills break out of the groove and back in.
- **STOP**: stops everything the plugin is playing: the groove, any fill, and every ringing drum, cymbal and reverb tail. It also turns CADENCE off.
- **DRAG GROOVE** (MIDI / AUDIO): drag onto a track in your DAW to get 4 bars of the groove with a fill landing at the end. MIDI gives notes you can edit, and AUDIO gives a finished 24-bit WAV with your current sounds, section size, reverb and samples. Click instead of dragging to save the file (Music > Michigan Drumline > MIDI or Audio).
- **DRAG FILL** (MIDI / AUDIO): just the fill and its hit. The file starts on a bar line and the hit lands exactly on the next bar line (two bars later for a 2-bar fill). Drop it at the start of the bar *before* where you want the fill to land. Each drag makes a new fill, so drag again for a different one.
- The drags use the tempo shown in the plugin, so they match your song.
- **SECTION SIZE**: how many players hit each drum (up to 12 snares). **TIGHTNESS** sets how closely they line up.
- **SECTIONS**: a level for each section, plus Tune, Tension and Master.
- **VELOCITY & FEEL**: how much velocity matters, the velocity curve, and humanize.
- **DRUM SOUNDS**: **Recorded** (real drums, the default) or **Synth**.
- **Sound strip** (bottom): one column per sound.
  - **Click the name** to hear it. It also lights up whenever the sound plays.
  - **ON** switches the sound on or off.
  - The knob sets its level.
  - **Drag an audio file onto the box** (or click the box) to use your own sample. Right-click the box to remove it.
  - **SAMPLE** switches between your sample and the built-in sound.
- **PRESET** (top right), 23 presets:
  - **Big stadium sounds:** Stadium Saturday, Homecoming, Halftime Show, Field Show, Tunnel Entrance.
  - **Battle:** Battle of the Bands, Fifth Quarter, Zero Quarter, Stand Battle.
  - **Grooves:** Stand Tune, Drum Major Strut, Street Beat, Parade Route, Ballad Feel, Loose Pep Band.
  - **Character:** Crispy Snares, Boom Line, Deep Basses, Small Line, Band Room, Practice Room, Synth Line, Init.
- **STADIUM REVERB**: Mix, Size, Decay, Tone, Pre-Delay and Low Cut. **REVERB** off cuts the tail instantly, and **FREEZE** holds it.

## The drum recordings

The built-in drums are recordings from the **Versilian Community Sample Library** (VCSL), which is **CC0 / public domain**: free to use in commercial products, with no royalties and no credit required. See `Resources/Kit/SOURCE.txt` and `LICENSE.txt`.

## Build it on your Mac yourself (optional)

1. Install Xcode's command line tools: `xcode-select --install`
2. Install Homebrew (https://brew.sh), then CMake: `brew install cmake`
3. In this folder, run `./build_mac.sh`. The first build downloads JUCE, so it takes a few minutes.

The plugin works on both Apple Silicon and Intel Macs (macOS 11 or newer).

## Reason Rack Extension version

`rack-extension/` holds the Reason Rack Extension version of the same instrument (with a separate Player device that outputs MIDI). Rack Extensions have to be built with the Reason Studios SDK and published through Reason Studios. See `rack-extension/README.md`.
