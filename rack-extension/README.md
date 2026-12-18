# Michigan Drumline: HBCU-style drumline for Reason (Rack Extension)

Two Rack Extensions that work together:

- **Michigan Drumline** (the instrument): five pitched bass drums, a high-tension snare, quint tenors with spocks, and cymbals. It also includes:
  - a **Fill** button that reads the song tempo
  - a **cadence player** with six grooves
  - **section size** controls, from one player up to a full line
  - seven factory **presets**
  - a built-in **stadium reverb**
  - realistic **velocity**
  - a per-sound strip where you can switch any sound on or off, set its level, or drag in your own sample.
- **Michigan Drumline Player** (a Reason Player device): the same fills and cadences, sent out as **MIDI notes**. Reason's **Send To Track** button can print them to the sequencer, where you can edit them or take them to another DAW.

![Front panel preview](preview_front.png)

## What it does

### Sounds and key map (Reason's note names; C3 = MIDI 60)

| Key | Sound | Key | Sound |
|---|---|---|---|
| C1 to E1 | Bass 1 (lowest) to Bass 5 (highest) | B1, C2, C#2, D2 | Tenor 1 (high) to Tenor 4 (low), a whole step apart |
| F1 | **All five basses together** | D#2, E2 | Spock 1, Spock 2 (shot drums) |
| F#1 | Snare | F2 | Crash |
| G1 | Rimshot | F#2 | Crash choke (cuts the cymbals) |
| G#1 | Buzz roll (keeps rolling while you hold the key) | G2 | Cymbal tap |
| A1 | Stick click | **C3** | **Fill** (same as the panel button) |
| | | **C#3** | **Hold to play the groove** (the cadence plays while the key is down) |

### Fill button
- **Tempo:** Reason gives the device the exact song tempo, and the panel shows it. Nothing has to be guessed from the audio.
- **Style:** With Style on **Auto**, the tempo picks the style:
  - **Slow** (under 95 BPM): sextuplet tenor sweeps and snare rolls.
  - **Mid** (95 to 135 BPM): cadence-style tenor and bass trade-offs.
  - **Fast** (over 135 BPM): unison hits and stop-time.
- **Speed limits:** Each section has a realistic top speed, so a fill never asks a player for an impossible rate. At 70 BPM the tenors play sextuplets. At 170 BPM they switch to 8th-note triplets.
- **Timing:** **Land on 1** (the default) times the fill to end exactly on the next bar line. **Hit on 1** then plays the full-line hit: crash, all basses, rimshot and spock.
- **Length:** 1 beat, 2 beats, 1 bar or 2 bars. **Intensity** and **Accents** control how big the fill is and how strongly it accents.
- **Variation:** Every press gives a new fill. Playing C3 harder gives a bigger fill.

### Cadence player (grooves)
- **Patterns:** six one-bar grooves: **Slow Drag** (sextuplet feel), **Stand Tune**, **Cadence A**, **Cadence B** (triplet swing), **Battle 1** and **Battle 2** (stop-time unisons).
- **Auto:** picks the tempo's main groove and plays its partner pattern as a variation every 4th bar.
- **Turning it on:** use the **CADENCE** button, or hold **C#3**. Drawing long C#3 notes in the sequencer is an easy way to arrange where the band plays. A light shows when the groove is running.
- **With fills:** pressing **Fill** while the groove plays makes the band drop out, play the fill, hit on the one and come straight back in.
- **Timing:** with the song playing, the groove follows the song's bars. With the song stopped, it starts on the next beat.

### Section size (how big the band sounds)
- **PLAYERS knobs:** one for each section: basses (1 to 4 players per drum), snares (1 to 12), tenors (1 to 8) and cymbals (1 to 8). Every hit is played by that many players, each slightly different in timing, pitch, level and position across the stereo field.
- **Loudness:** more players sound bigger and wider, not proportionally louder.
- **TIGHTNESS:** sets how closely the players line up. At 1 they're about 1 ms apart, which is very tight. At 0 they spread up to about 25 ms, like a loose or tired line.
- **Your own samples:** section size works on dropped-in samples too, so one recorded snare becomes a whole snare line.

### Presets
- **Browsing:** the Presets display shows the current preset's name, and the arrow buttons step through presets.
- **Factory presets:** Init, Stadium Saturday, Practice Room, Stand Tune, Battle of the Bands, Deep Basses and Field Show.
- **Saving:** save your own the usual Reason way. Factory presets use the built-in sounds; presets you save also remember the samples you've dropped in.

### Recorded drums (factory kit)
- **Real recordings:** the drums play recordings of real drums by default: 82 recordings with several strength levels and alternate takes. Each hit uses the recording that matches how hard you play, and never repeats the same take twice in a row.
- **The source:** the Versilian Community Sample Library (VCSL), which is **CC0 / public domain**. You may use these recordings in a commercial product with no royalties and no credit required (`Private/Samples/SOURCE.txt` and `LICENSE.txt`).
- **What each drum comes from:**
  - **Snare, rimshot and click:** a real marching snare.
  - **Buzz roll:** made from fast, soft snare strokes for as long as the key is held.
  - **Tenors:** two field tenor drums retuned to the four tenors (a whole step apart) and the two spocks.
  - **Basses:** a muted bass drum retuned to the five pitched basses.
  - **Cymbals:** clash cymbals and suspended-cymbal stick hits.
- **DRUM SOUNDS switch** (in the Feel section): RECORDED or SYNTH, to go back to the synthesized kit. Your own dropped-in samples always take priority over both.
- **Rebuilding the kit:** `python3 tools/prepare_samples.py /path/to/VCSL`, then `python3 tools/generate.py`.

### Velocity (realism)
- **Tone and level:** Hitting harder makes a drum louder and also brighter, with more stick attack and a bigger pitch "bend". Soft hits are darker and rounder. This also applies to your own samples.
- **Velocity knobs:** **Sens** sets how much velocity matters (0 means every hit is the same). **Curve** sets whether a light or a heavy touch gets you to full power.
- **Humanize:** Every hit varies slightly in pitch, decay and level. In fills, the left and right hands alternate, and the weaker hand plays a touch softer and later.

### Per-sound strip (bottom row, one column per sound)
- **ON:** Switches the sound on or off. Turning it off cuts it immediately, and fills skip it.
- **Level knob:** Sets that sound's volume.
- **Drop zone:** Drag a WAV or AIFF from Reason's browser or your computer onto it. That sample then replaces the built-in sound, with velocity and humanize still applied.
- **SAMPLE:** Switches between your sample and the built-in sound without unloading the sample.

### Stadium reverb
- **Knobs:** Mix, Size (practice room up to stadium), Decay (0.2 to 12 s), Tone, Pre-Delay and Low Cut. Low Cut keeps the basses from muddying the tail.
- **ON / CUT:** Turning it off kills the tail instantly.
- **FREEZE:** Holds the current tail indefinitely.
- **Automation:** Every knob can be automated in Reason, and most are mapped to MIDI CCs 12 to 27.

## Michigan Drumline Player (MIDI version)

![Player preview](player/preview_front.png)

**Setting it up:** drag it onto Michigan Drumline the same way you'd add any Reason Player. It sits above the drums.

**Playing it:** it has the same Fill button, fill settings, cadence patterns, C3/C#3 keys and tempo display as the instrument. Instead of making sound, it sends the notes to the drums.

**Getting the notes:**
- **Edit them in Reason:** press **Send To Track** at the top of the Player. Reason prints the fills and grooves between the left and right locators onto the track as MIDI, then bypasses the Player.
- **Take them to another DAW:** in Reason Rack Plugin, attach a **MIDI Out** device and record the MIDI on a track in your DAW.

**Settings:**
- **Groove Dynamics:** how hard the groove plays.
- **Humanize:** how much velocity and timing vary.

**Other notes and bypass:** notes other than C3 and C#3 pass straight through, so you can still play the drums by hand. When the Player is bypassed, it sends nothing and leaves no notes hanging.

**Tip:** turn the instrument's own CADENCE button off while you use the Player, or both will play the groove.

## Project layout

```
info.lua, motherboard_def.lua, realtime_controller.lua   device definition (the last two are generated)
Resources/English/texts.lua                              UI names (generated)
GUI2D/                                                   panel art + device_2D.lua / hdgui_2D.lua (generated)
Public/         factory presets (.repatch, generated)
src/dsp/        Engine, Voices, FillEngine, Groove (cadences + conductor), Reverb, Dsp - no SDK needed
src/cpp/        Device.cpp/.h, JukeboxExports.cpp, Params.h        - the instrument's connection to Reason
player/         the Player device: its own info.lua, Lua files, GUI2D, CMakeLists.txt, src/cpp
tools/generate.py   regenerates every Lua file, panel PNG, preset and Params.h for BOTH devices
tools/preview.py    composites preview_front.png (python3 tools/preview.py player for the Player)
test/               feature tests + demo renderer
test/fakehost/      runs both devices' C++ against a stand-in Reason host (no Lua)
test/emulator/      end-to-end test in re-mock (runs the Lua files too)
```

To add or rename a control, edit `tools/generate.py`, then run `python3 tools/generate.py` (it needs Pillow). The generator checks for overlapping widgets, the 25 px side margins, frame sizes that are multiples of 5, and duplicate parameter names.

## Building it

1. Download the free **Rack Extension SDK 4.6.0** (you need a Reason Studios developer account) and **RE2DRender**: https://developer.reasonstudios.com/downloads/rack-extension-sdk
2. **Replace the stand-in stock parts** in `GUI2D/` with the SDK's own images, which you'll find in its `RE2DRender/Images` folder. Use the same names: `TapeHorz.png` (400×65), `Placeholder.png` (300×100) and `SharedAudioJack.png` (95×315, 3 frames). Reason requires the stock art.
3. Copy `cmake-build-config.local.cmake.example` to `cmake-build-config.local.cmake` and set the paths.
4. `cmake -B build -DCMAKE_BUILD_TYPE=Debug`, then `build/re.sh install` (on Windows, `build\re.bat install`).
5. The recordings live in `Private/Samples` (9.8 MB). The SDK packages a device's `Private` folder with it. If your build doesn't include it, check re-cmake's resource options.
6. Build the Player the same way from its folder: `cmake -S player -B build-player`, then `build-player/re.sh install`. Copy the three stock images into `player/GUI2D` too.
7. Open **Recon** (the developer version of Reason that comes with the SDK). The drums appear under Instruments and the Player under Players.

## What has been tested, and what still needs checking in Recon

**Tested here** (all tests pass):
- **The sound engine** (`test/feature_test.cpp`, run with address and undefined-behavior checking):
  - Velocity changes both level and brightness, for the built-in sounds and for samples.
  - Sound on/off and per-sound levels work.
  - Mono and stereo samples play at any sample rate, and removing a sample while it plays is safe.
- **Section size:** 10 players sound bigger but not 10 times louder, and a loose section spreads the hits out in time.
- **Groove:** it plays in every bar with a fill in the middle, and the fill finishes.
- **Both devices' C++ on a stand-in host** (`test/fakehost`):
  - The Player sends the groove and fill as MIDI on the drum keys, every note-on gets a note-off, and nothing is sent while bypassed.
  - The Player's notes drive the instrument.
  - The instrument's notes, Fill button, C#3 groove and panel lights work.
- **Compiling:** both devices compile against the real SDK 4.6.0 headers, and every generated Lua file parses.
- **Recorded kit:** all 82 recordings load and soft and hard hits use different recordings. Repeated hits use different takes, the buzz roll plays while held, the SYNTH switch works, and your own samples still win. The device also loads the recordings through Reason's sample properties on the stand-in host.
- **CPU:** the recorded kit with the groove and fills uses about 2% of one core, and the heaviest setting about 5%. The synth kit uses about 6.5% and 14%.

**Not yet run in Reason or Recon.** These lines were written from the SDK headers and examples, but I couldn't confirm their exact syntax. If Recon or RE2DRender complains, check them first:
- `jbox.sample_drop_zone{ ..., user_sample_index = N }` in `hdgui_2D.lua` (the attribute name).
- `text_style = "Big LCD font"` on the tempo display.
- `jbox.ui_nonlinear{ data_to_gui, gui_to_data, units }` for Decay, Pre-Delay, Low Cut and Velocity Curve.
- `jbox.patch_name{ fg_color, loader_alt_color, center }` and `jbox.patch_browse_group` (the preset display and buttons). Also copy the SDK's stock `PatchBrowseGroup.png`.
- **Presets:** the `.repatch` files were written by hand from the format the emulator reads. To be safe, open each one in Recon and save it again.
- **Player:** check that `device_categories` holds a valid Player category, and how re-cmake packages the `Public` folder (it holds the presets).
- Reason Studios' acceptance checklist also asks for a sample *browse* widget next to the drop zones, and for routing icons on the back panel. Add both before submitting.

`test/emulator` runs the real Lua files and C++ device inside re-mock, an open-source Reason emulator (https://github.com/pongasoft/re-mock). It's the quickest way to catch Lua typos before opening Recon:
```
cmake -S test/emulator -B build-emu -DRE_MOCK_DIR=/path/to/re-mock && cmake --build build-emu && build-emu/emulator_test
```

## How the drums were made realistic
The snare is modelled on measurements of a real recorded snare (`tools/analysis/snare_profile.py` measures any recording):
- **Six drum-head tones** at the real snare's ratios: 1, 1.66, 2.06, 3.04, 3.87 and 4.73 times the base pitch.
- **Two-stage fade:** a fast drop followed by a quiet ring, matching the real snare's 33 ms and 115 ms marks.
- **Wires that outlast the tone:** a burst plus a long sizzle.
- **Energy balance:** at **Tension 0** it matches the real snare almost exactly (74% body, 22% crack, 3% wires; brightness 537 Hz against 530 Hz). Higher tension moves it toward the tight, crisp marching sound.

The bass drums and cymbals are modelled on a second recording (`tools/analysis/kit_profile.py` measures a full kit, and `hit_profile.py` measures our own sounds the same way):
- **Bass drums:**
  - Three strong tones, at 1, 1.5 and 2.06 times the base pitch.
  - Only a slight pitch bend, where the old ones bent about 25%.
  - A quick drop into a ring.
  - A beater click 19 dB under the boom, as measured.
  
  They ring a little longer than a kit kick on purpose, because marching basses do.
- **Cymbals:** a metallic body in the 300 Hz to 2 kHz range, not just hiss. Brightness is about 4.8 kHz against the measured 5.7 kHz, and the wash fades 12 dB in about 0.5 s and 24 dB in about 1.5 s, darkening as it goes. The real figures were 480 ms and 1.6 s.

- **Tenors:** modelled on a recording of a real marching tenor set (`tools/analysis/tenor_profile.py`).
  - Tuned a whole step apart: about 262, 233, 208 and 185 Hz at default tension, with the spocks above.
  - Strong upper tones at about 2.3, 2.6, 2.95, 3.4 and 3.8 times the base pitch.
  - A very short, dry ring: 12 dB in about 35 ms and 24 dB in about 85 ms, against the measured 30 and 80 ms.
  - A clean, tone-led stick attack with very little noise.

## Sound tips
- **Battle sound:** start from the **Battle of the Bands** preset. For a full-field sound, try **Field Show** with the groove on.
- **Built-in sounds:** They're synthesized, so they work out of the box. For a truly authentic HBCU sound, drop in recordings of a real line (high-tension Kevlar snare, deep basses, quints) that you've recorded or licensed.
- **Fuller basses:** Set **Tension** lower and the bass section louder.
- **Field sound:** Try Size 0.9, Decay about 3 s, Pre-Delay about 40 ms and Low Cut about 250 Hz.
