#!/usr/bin/env python3
"""
Michigan Drumline generator: writes every file that has to agree with every other file.

    python3 tools/generate.py

Outputs (overwritten each run):
  motherboard_def.lua, realtime_controller.lua, Resources/English/texts.lua,
  GUI2D/device_2D.lua, GUI2D/hdgui_2D.lua, GUI2D/*.png (panel art + widget film strips),
  src/cpp/Params.h (property names and tags used by Device.cpp)

Edit the tables below (parameters, sounds, layout) and re-run. Needs Pillow.
"""
import math
import os
from PIL import Image, ImageDraw, ImageFont

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
GUI = os.path.join(ROOT, "GUI2D")
RU = 345
HEIGHT_RU = 6
W, H = 3770, RU * HEIGHT_RU
FOLD_H = 150

FONT_B = "/usr/share/fonts/truetype/dejavu/DejaVuSans-Bold.ttf"
FONT_R = "/usr/share/fonts/truetype/dejavu/DejaVuSans.ttf"


def font(size, bold=True):
    return ImageFont.truetype(FONT_B if bold else FONT_R, size)


# ---------------------------------------------------------------------------
# Sounds (order must match br::Inst in src/dsp/Voices.h)
# ---------------------------------------------------------------------------
SOUNDS = [
    ("bass1", "BASS 1", "C1", "bass"), ("bass2", "BASS 2", "C#1", "bass"),
    ("bass3", "BASS 3", "D1", "bass"), ("bass4", "BASS 4", "D#1", "bass"),
    ("bass5", "BASS 5", "E1", "bass"),
    ("snare", "SNARE", "F#1", "snare"), ("rim", "RIMSHOT", "G1", "snare"),
    ("click", "CLICK", "A1", "snare"), ("buzz", "BUZZ", "G#1", "snare"),
    ("tenor1", "TENOR 1", "B1", "tenor"), ("tenor2", "TENOR 2", "C2", "tenor"),
    ("tenor3", "TENOR 3", "C#2", "tenor"), ("tenor4", "TENOR 4", "D2", "tenor"),
    ("spock1", "SPOCK 1", "D#2", "tenor"), ("spock2", "SPOCK 2", "E2", "tenor"),
    ("crash", "CRASH", "F2", "cym"), ("choke", "CHOKE", "F#2", "cym"),
    ("tap", "CYM TAP", "G2", "cym"),
]
SECTION_COLORS = {"bass": (120, 40, 40), "snare": (40, 70, 120), "tenor": (40, 100, 60), "cym": (120, 95, 30)}

# ---------------------------------------------------------------------------
# Parameters
#   kind: pct (0..1 percent), sel (stepped, labels), nonlin (0..1 with display function)
# ---------------------------------------------------------------------------
P = []


def pct(name, ui, default, short=None):
    P.append(dict(name=name, ui=ui, kind="pct", default=default, short=short or ui))


def sel(name, ui, labels, default, short=None, persist=True):
    P.append(dict(name=name, ui=ui, kind="sel", labels=labels, default=default, short=short or ui, persist=persist))


def nonlin(name, ui, default, to_gui, to_data, unit, decimals, short=None):
    P.append(dict(name=name, ui=ui, kind="nonlin", default=default, to_gui=to_gui, to_data=to_data,
                  unit=unit, decimals=decimals, short=short or ui))


pct("master", "Master Volume", 0.8, "Master")
pct("sec_bass", "Bass Section Level", 0.85, "Bass")
pct("sec_snare", "Snare Section Level", 0.8, "Snare")
pct("sec_tenor", "Tenor Section Level", 0.75, "Tenors")
pct("sec_cymbal", "Cymbal Section Level", 0.6, "Cymbals")
sel("tune", "Tune", [f"{s:+d} st" if s else "0 st" for s in range(-12, 13)], 12)
pct("tension", "Head Tension", 0.75, "Tension")
pct("humanize", "Humanize", 0.5)
sel("kit_source", "Drum Sounds", ["Recorded", "Synth"], 0, "Sounds")
pct("vel_sens", "Velocity Sensitivity", 0.85, "Vel Sens")
nonlin("vel_curve", "Velocity Curve", 0.5,
       "return data_value * 2 - 1", "return (gui_value + 1) / 2", "unit_plain", 2, "Vel Curve")
sel("fill_button", "Fill", ["Off", "Fill!"], 0, persist=False)
sel("fill_style", "Fill Style", ["Auto", "Slow", "Mid", "Fast"], 0, "Style")
sel("fill_length", "Fill Length", ["1 Beat", "2 Beats", "1 Bar", "2 Bars"], 2, "Length")
sel("fill_timing", "Fill Timing", ["Land on 1", "Next Beat", "Now"], 0, "Timing")
pct("fill_intensity", "Fill Intensity", 0.8, "Intensity")
pct("fill_accent", "Fill Accents", 0.6, "Accents")
sel("fill_hit", "Hit on the One", ["Off", "On"], 1, "Hit on 1")
sel("cadence_on", "Cadence", ["Off", "On"], 0, "Cadence")
PATTERNS = ["Auto", "Slow Drag", "Stand Tune", "Cadence A", "Cadence B", "Battle 1", "Battle 2"]
sel("cadence_pattern", "Cadence Pattern", PATTERNS, 0, "Pattern")
sel("players_bass", "Bass Players per Drum", [str(i) for i in range(1, 5)], 0, "Bass Plyrs")
sel("players_snare", "Snare Players", [str(i) for i in range(1, 13)], 5, "Snr Plyrs")
sel("players_tenor", "Tenor Players", [str(i) for i in range(1, 9)], 2, "Ten Plyrs")
sel("players_cym", "Cymbal Players", [str(i) for i in range(1, 9)], 2, "Cym Plyrs")
pct("tightness", "Section Tightness", 0.8, "Tightness")
sel("rev_on", "Reverb On", ["Off", "On"], 1, "Rev On")
sel("rev_freeze", "Reverb Freeze", ["Off", "On"], 0, "Freeze")
pct("rev_mix", "Reverb Mix", 0.22, "Rev Mix")
pct("rev_size", "Reverb Size", 0.6, "Size")
nonlin("rev_decay", "Reverb Decay", 0.5,
       "return 0.2 * math.pow(60, data_value)", "return math.log(gui_value / 0.2) / math.log(60)",
       "unit_seconds", 2, "Decay")
pct("rev_tone", "Reverb Tone", 0.6, "Tone")
nonlin("rev_predelay", "Reverb Pre-Delay", 0.08,
       "return data_value * 250", "return gui_value / 250", "unit_ms", 0, "PreDly")
nonlin("rev_lowcut", "Reverb Low Cut", 0.6,
       "return 20 * math.pow(40, data_value)", "return math.log(gui_value / 20) / math.log(40)",
       "unit_hz", 0, "Low Cut")
for i, (sid, label, note, sec) in enumerate(SOUNDS):
    sel(f"{sid}_on", f"{label.title()} On", ["Off", "On"], 1, f"{label.title()[:8]} On")
    pct(f"{sid}_level", f"{label.title()} Level", 0.8, f"{label.title()[:8]} Lvl")
    sel(f"{sid}_smp", f"{label.title()} Use Sample", ["Built-in", "Sample"], 1, f"{label.title()[:8]} Smp")

assert len({p['name'] for p in P}) == len(P), 'duplicate parameter names'
for tag, p in enumerate(P, start=1):
    p["tag"] = tag

RT = [  # rt_owner (written by the C++ code, shown on the panel)
    dict(name="tempo_display", tag=500, ui="Song Tempo"),
    dict(name="tempo_band", tag=501, ui="Fill Style Chosen", steps=3, labels=["Slow", "Mid", "Fast"]),
    dict(name="fill_active", tag=502, ui="Fill Playing", steps=2, labels=["Off", "On"]),
    dict(name="cadence_active", tag=503, ui="Cadence Playing", steps=2, labels=["Off", "On"]),
]


def lua_str(s):
    return '"' + s.replace('"', '\\"') + '"'


def key(s):
    return s.lower().replace(" ", "_").replace("-", "_").replace("!", "")


# ---------------------------------------------------------------------------
# texts.lua
# ---------------------------------------------------------------------------
texts = {
    "audio_out_left": "Left Output", "audio_out_right": "Right Output",
    "unit_seconds": "^0 s", "unit_ms": "^0 ms", "unit_hz": "^0 Hz", "unit_plain": "^0",
    "unit_bpm": "^0 BPM",
}
for p in P:
    texts[f"{p['name']}"] = p["ui"]
    texts[f"{p['name']}_short"] = p["short"][:16]
    texts[f"{p['name']}_shortest"] = p["short"][:8]
    if p["kind"] == "sel":
        for j, lab in enumerate(p["labels"]):
            texts[f"{p['name']}_v{j}"] = lab
for r in RT:
    texts[r["name"]] = r["ui"]
    for j, lab in enumerate(r.get("labels", [])):
        texts[f"{r['name']}_v{j}"] = lab
for i, (sid, label, _, _) in enumerate(SOUNDS):
    texts[f"sample_{sid}"] = f"{label.title()} Sample"

# ---------------------------------------------------------------------------
# motherboard_def.lua
# ---------------------------------------------------------------------------


def ui_type(p):
    if p["kind"] == "pct":
        return "jbox.ui_percent{ decimals = 0 }"
    if p["kind"] == "sel":
        items = ", ".join(f'jbox.ui_text("{p["name"]}_v{j}")' for j in range(len(p["labels"])))
        return f"jbox.ui_selector{{ {items} }}"
    return ("jbox.ui_nonlinear{\n"
            f"          data_to_gui = function(data_value) {p['to_gui']} end,\n"
            f"          gui_to_data = function(gui_value) {p['to_data']} end,\n"
            f"          units = {{ {{ decimals = {p['decimals']}, unit = {{ template = jbox.ui_text(\"{p['unit']}\") }} }} }},\n"
            "        }")


mb = ['-- Generated by tools/generate.py. Edit the generator, not this file.',
      'format_version = "3.0"', '',
      'audio_outputs = {',
      '  outLeft  = jbox.audio_output{ ui_name = jbox.ui_text("audio_out_left") },',
      '  outRight = jbox.audio_output{ ui_name = jbox.ui_text("audio_out_right") },',
      '}', '',
      'custom_properties = jbox.property_set{',
      '  document_owner = {', '    properties = {']
for p in P:
    lines = [f"      {p['name']} = jbox.number{{",
             f"        property_tag = {p['tag']},"]
    if p["kind"] == "sel":
        lines.append(f"        steps = {len(p['labels'])},")
    lines.append(f"        default = {p['default']},")
    if p["kind"] == "sel" and not p.get("persist", True):
        lines.append('        persistence = "none",')
    lines.append(f'        ui_name = jbox.ui_text("{p["name"]}"),')
    lines.append(f"        ui_type = {ui_type(p)},")
    lines.append("      },")
    mb += lines
mb += ['    },', '  },', '',
       '  rtc_owner = {', '    properties = {', '      instance = jbox.native_object{},', '    },', '  },', '',
       '  rt_owner = {', '    properties = {',
       '      tempo_display = jbox.number{',
       '        property_tag = 500, default = 120 / 999,',
       '        ui_name = jbox.ui_text("tempo_display"),',
       '        ui_type = jbox.ui_linear{ min = 0, max = 999, units = { { decimals = 1, unit = { template = jbox.ui_text("unit_bpm") } } } },',
       '      },']
for r in RT[1:]:
    items = ", ".join(f'jbox.ui_text("{r["name"]}_v{j}")' for j in range(r["steps"]))
    mb += [f'      {r["name"]} = jbox.number{{',
           f'        property_tag = {r["tag"]}, steps = {r["steps"]}, default = 0,',
           f'        ui_name = jbox.ui_text("{r["name"]}"),',
           f'        ui_type = jbox.ui_selector{{ {items} }},',
           '      },']
mb += ['    },', '  },', '}', '',
       '-- One user sample per sound: drag a WAV/AIFF onto a sound\'s drop zone.',
       '-- Available as /user_samples/0 .. /user_samples/17 (same order as the sounds).',
       'user_samples = {']
for sid, label, _, _ in SOUNDS:
    mb.append(f'  jbox.user_sample{{ ui_name = jbox.ui_text("sample_{sid}"), sample_parameters = {{ "root_key", "tune_cents", "play_range_start", "play_range_end", "preview_volume_level" }} }},')
mb += ['}', '', 'remote_implementation_chart = {']
for p in P:
    mb.append(f'  ["/custom_properties/{p["name"]}"] = {{ internal_name = {lua_str(p["ui"])}, '
              f'short_ui_name = jbox.ui_text("{p["name"]}_short"), shortest_ui_name = jbox.ui_text("{p["name"]}_shortest") }},')
mb += ['}', '', 'midi_implementation_chart = {', '  midi_cc_chart = {']
cc_targets = ["master", "sec_bass", "sec_snare", "sec_tenor", "sec_cymbal", "tension", "humanize",
              "vel_sens", "fill_intensity", "fill_accent", "rev_mix", "rev_size", "rev_decay", "rev_tone",
              "rev_predelay", "rev_lowcut"]
for cc, name in zip([12, 13, 14, 15, 16, 17, 18, 19, 20, 21, 22, 23, 24, 25, 26, 27], cc_targets):
    mb.append(f'    [{cc}] = "/custom_properties/{name}",')
mb += ['  },', '}', '',
       'jbox.add_stereo_audio_routing_pair{ left = "/audio_outputs/outLeft", right = "/audio_outputs/outRight" }',
       'jbox.add_stereo_instrument_routing_hint{ left_output = "/audio_outputs/outLeft", right_output = "/audio_outputs/outRight" }',
       'jbox.add_stereo_audio_routing_target{ signal_type = "normal", left = "/audio_outputs/outLeft", right = "/audio_outputs/outRight", auto_route_enable = true }',
       '']

# ---------------------------------------------------------------------------
# realtime_controller.lua
# ---------------------------------------------------------------------------
rc = ['-- Generated by tools/generate.py.', 'format_version = "1.0"', '',
      'rtc_bindings = {',
      '  { source = "/environment/system_sample_rate", dest = "/global_rtc/init_instance" },',
      '}', '',
      'global_rtc = {',
      '  init_instance = function(source_property_path, new_value)',
      '    local sample_rate = jbox.load_property("/environment/system_sample_rate")',
      '    local new_no = jbox.make_native_object_rw("Instance", { sample_rate })',
      '    jbox.store_property("/custom_properties/instance", new_no)',
      '  end,',
      '}', '',
      'rt_input_setup = {', '  notify = {',
      '    "/note_states/*",',
      '    "/transport/request_reset_audio",',
      '    "/transport/playing",',
      '    "/transport/play_pos",',
      '    "/transport/tempo",',
      '    "/transport/time_signature_numerator",']
for p in P:
    rc.append(f'    "/custom_properties/{p["name"]}",')
for i in range(len(SOUNDS)):
    rc.append(f'    "/user_samples/{i}/*",')
rc += ['  },', '}', '',
       'sample_rate_setup = {', '  native = { 22050, 44100, 48000, 88200, 96000, 192000 },', '}', '']

# ---------------------------------------------------------------------------
# C++ parameter table
# ---------------------------------------------------------------------------
cpp = ['// Generated by tools/generate.py. Property names/tags shared with motherboard_def.lua.',
       '#pragma once', '', 'namespace michigandrumline {', '',
       'enum ParamTag : int {']
for p in P:
    cpp.append(f'  kTag_{p["name"]} = {p["tag"]},')
cpp += ['  kTag_tempo_display = 500,', '  kTag_tempo_band = 501,', '  kTag_fill_active = 502,', '  kTag_cadence_active = 503,', '};', '',
        f'constexpr int kNumParams = {len(P)};',
        'constexpr const char* kParamNames[kNumParams] = {']
cpp += [f'  "{p["name"]}",' for p in P]
cpp += ['};', '', f'constexpr int kNumSounds = {len(SOUNDS)};', '', '} // namespace michigandrumline', '']

# ---------------------------------------------------------------------------
# Layout: node -> (x, y, image, frames, widget, extra)
# ---------------------------------------------------------------------------
KN = 125           # main knob size
SK = 100           # small knob size
nodes_front = []   # (node, x, y, path, frames)
widgets_front = []
labels = []        # (text, x_center, y, size, color)
boxes = []         # decorative boxes (x0, y0, x1, y1, fill, outline)

def knob(node, prop, x, y, label, size=KN, path="Knob"):
    nodes_front.append((node, x, y, path, 63))
    widgets_front.append(f'jbox.analog_knob{{ graphics = {{ node = "{node}" }}, value = "/custom_properties/{prop}" }}')
    if label:
        labels.append((label, x + size // 2, y + size + 12, 30, (235, 225, 200)))

def toggle(node, prop, x, y, path, label=None):
    nodes_front.append((node, x, y, path, 2))
    widgets_front.append(f'jbox.toggle_button{{ graphics = {{ node = "{node}" }}, value = "/custom_properties/{prop}" }}')
    if label:
        labels.append((label, x + 75, y - 44, 30, (235, 225, 200)))

def radio_group(prop, options, x, y, w, gap, title):
    labels.append((title, x + (len(options) * (w + gap) - gap) // 2, y - 50, 34, (255, 200, 60)))
    for j, opt in enumerate(options):
        node = f"{prop}_r{j}"
        path = f"Radio_{key(opt)}_{w}"
        nodes_front.append((node, x + j * (w + gap), y, path, 2))
        widgets_front.append(f'jbox.radio_button{{ graphics = {{ node = "{node}" }}, value = "/custom_properties/{prop}", index = {j} }}')
        radio_images.append((path, opt, w))

radio_images = []
TOP = 40
# Header
nodes_front.append(("DeviceName", 200, TOP, "TapeHorz", 1))
widgets_front.append('jbox.device_name{ graphics = { node = "DeviceName" } }')

# --- Section: FILL ---
boxes.append((200, 140, 780, 1020, (22, 22, 30), (255, 200, 60)))
labels.append(("TEMPO FROM REASON", 490, 160, 30, (255, 200, 60)))
nodes_front.append(("TempoDisplay", 240, 205, "Display_500x120", 1))
widgets_front.append('jbox.value_display{ graphics = { node = "TempoDisplay" }, value = "/custom_properties/tempo_display", text_style = "Big LCD font", text_color = { 255, 200, 60 } }')
nodes_front.append(("BandMeter", 240, 345, "BandMeter", 3))
widgets_front.append('jbox.sequence_meter{ graphics = { node = "BandMeter" }, value = "/custom_properties/tempo_band" }')
nodes_front.append(("FillButton", 290, 450, "FillButton", 2))
widgets_front.append('jbox.momentary_button{ graphics = { node = "FillButton" }, value = "/custom_properties/fill_button" }')
nodes_front.append(("FillLed", 460, 790, "Led", 2))
widgets_front.append('jbox.sequence_meter{ graphics = { node = "FillLed" }, value = "/custom_properties/fill_active" }')
labels.append(("FILL PLAYING", 490, 850, 28, (235, 225, 200)))
labels.append(("or play C3", 490, 900, 28, (170, 165, 150)))
labels.append(("F1 = all basses together", 490, 950, 26, (170, 165, 150)))

# --- Section: FILL SETTINGS ---
boxes.append((810, 140, 1400, 1020, (22, 22, 30), (90, 90, 110)))
radio_group("fill_style", ["AUTO", "SLOW", "MID", "FAST"], 830, 240, 130, 12, "STYLE")
radio_group("fill_length", ["1 BEAT", "2 BEATS", "1 BAR", "2 BARS"], 830, 400, 130, 12, "LENGTH")
radio_group("fill_timing", ["LAND ON 1", "NEXT BEAT", "NOW"], 830, 560, 175, 12, "TIMING")
toggle("FillHit", "fill_hit", 840, 760, "Toggle_HIT_ON_1")
knob("FillIntensity", "fill_intensity", 1035, 720, "INTENSITY")
knob("FillAccent", "fill_accent", 1245, 720, "ACCENTS")

# --- Section: DRUMS ---
boxes.append((1430, 140, 2230, 1020, (22, 22, 30), (90, 90, 110)))
labels.append(("SECTIONS", 1830, 160, 34, (255, 200, 60)))
for j, (prop, lab) in enumerate([("sec_bass", "BASSES"), ("sec_snare", "SNARES"), ("sec_tenor", "TENORS"), ("sec_cymbal", "CYMBALS")]):
    knob(f"K_{prop}", prop, 1460 + j * 190, 260, lab)
labels.append(("SOUND", 1830, 560, 34, (255, 200, 60)))
for j, (prop, lab) in enumerate([("tune", "TUNE"), ("tension", "TENSION"), ("master", "MASTER")]):
    knob(f"K_{prop}", prop, 1555 + j * 190, 640, lab)

# --- Section: FEEL ---
boxes.append((2260, 140, 2640, 1020, (22, 22, 30), (90, 90, 110)))
labels.append(("VELOCITY", 2450, 160, 34, (255, 200, 60)))
knob("K_vel_sens", "vel_sens", 2290, 260, "SENS")
knob("K_vel_curve", "vel_curve", 2480, 260, "CURVE")
labels.append(("FEEL", 2450, 540, 34, (255, 200, 60)))
knob("K_humanize", "humanize", 2387, 610, "HUMANIZE")
labels.append(("DRUM SOUNDS", 2450, 815, 28, (255, 200, 60)))
for j, opt in enumerate(["RECORDED", "SYNTH"]):
    node = f"kit_source_r{j}"; path = f"Radio_{key(opt)}_165"
    nodes_front.append((node, 2275 + j * 180, 865, path, 2))
    widgets_front.append(f'jbox.radio_button{{ graphics = {{ node = "{node}" }}, value = "/custom_properties/kit_source", index = {j} }}')
    radio_images.append((path, opt, 165))

# --- Section: REVERB ---
boxes.append((2670, 140, 3570, 1020, (22, 22, 30), (255, 200, 60)))
labels.append(("STADIUM REVERB", 3120, 160, 34, (255, 200, 60)))
for j, (prop, lab) in enumerate([("rev_mix", "MIX"), ("rev_size", "SIZE"), ("rev_decay", "DECAY"), ("rev_tone", "TONE")]):
    knob(f"K_{prop}", prop, 2705 + j * 215, 260, lab)
for j, (prop, lab) in enumerate([("rev_predelay", "PRE-DELAY"), ("rev_lowcut", "LOW CUT")]):
    knob(f"K_{prop}", prop, 2705 + j * 215, 640, lab)
toggle("RevOn", "rev_on", 3140, 680, "Toggle_REVERB")
labels.append(("ON / CUT", 3215, 635, 30, (235, 225, 200)))
toggle("RevFreeze", "rev_freeze", 3355, 680, "Toggle_FREEZE")
labels.append(("FREEZE", 3430, 635, 30, (235, 225, 200)))

# --- Row 2: CADENCE ---
ROW2 = 1050
boxes.append((200, ROW2, 1400, ROW2 + 350, (22, 22, 30), (255, 200, 60)))
labels.append(("CADENCE  (GROOVE)", 800, ROW2 + 15, 34, (255, 200, 60)))
toggle("CadenceOn", "cadence_on", 245, ROW2 + 90, "Toggle_CADENCE")
nodes_front.append(("CadenceLed", 340, ROW2 + 220, "Led", 2))
widgets_front.append('jbox.sequence_meter{ graphics = { node = "CadenceLed" }, value = "/custom_properties/cadence_active" }')
labels.append(("hold C#3 to groove", 370, ROW2 + 290, 24, (170, 165, 150)))
for j, opt in enumerate(PATTERNS):
    row, col = divmod(j, 4)
    x, y = 545 + col * 212, ROW2 + 85 + row * 110
    node = f"cadence_pattern_r{j}"
    path = f"Radio_{key(opt)}_200"
    nodes_front.append((node, x, y, path, 2))
    widgets_front.append(f'jbox.radio_button{{ graphics = {{ node = "{node}" }}, value = "/custom_properties/cadence_pattern", index = {j} }}')
    radio_images.append((path, opt.upper(), 200))
labels.append(("AUTO picks the groove from the tempo", 980, ROW2 + 300, 24, (170, 165, 150)))

# --- Row 2: SECTION SIZE ---
boxes.append((1430, ROW2, 2640, ROW2 + 350, (22, 22, 30), (90, 90, 110)))
labels.append(("SECTION SIZE  (PLAYERS)", 2035, ROW2 + 15, 34, (255, 200, 60)))
for j, (prop, lab) in enumerate([("players_bass", "BASS / DRUM"), ("players_snare", "SNARES"),
                                 ("players_tenor", "TENORS"), ("players_cym", "CYMBALS"), ("tightness", "TIGHTNESS")]):
    knob(f"K_{prop}", prop, 1475 + j * 230, ROW2 + 110, lab)

# --- Row 2: PRESETS ---
boxes.append((2670, ROW2, 3570, ROW2 + 350, (22, 22, 30), (255, 200, 60)))
labels.append(("PRESETS", 3120, ROW2 + 15, 34, (255, 200, 60)))
boxes.append((2740, ROW2 + 85, 3500, ROW2 + 185, (8, 10, 8), (120, 120, 120)))
nodes_front.append(("PatchName", 2760, ROW2 + 95, "Display_720x80", 1))
widgets_front.append('jbox.patch_name{ graphics = { node = "PatchName" }, fg_color = { 255, 200, 60 }, loader_alt_color = { 140, 140, 140 }, center = true }')
nodes_front.append(("PatchBrowse", 2975, ROW2 + 215, "PatchBrowseGroup", 1))
widgets_front.append('jbox.patch_browse_group{ graphics = { node = "PatchBrowse" } }')

# --- Bottom strip: one channel per sound ---
STRIP_Y = 1430
boxes.append((200, STRIP_Y, 3570, H - 25, (16, 16, 22), (90, 90, 110)))
pitch = (3570 - 200 - 20) / len(SOUNDS)
for i, (sid, label, note, sec) in enumerate(SOUNDS):
    x = int(round(210 + i * pitch))
    cx = x + int(pitch) // 2
    col = SECTION_COLORS[sec]
    boxes.append((x + 4, STRIP_Y + 12, x + int(pitch) - 6, H - 40, tuple(c // 2 for c in col), col))
    labels.append((label, cx, STRIP_Y + 28, 26, (245, 240, 225)))
    # On/off
    nodes_front.append((f"{sid}_on", cx - 75, STRIP_Y + 80, "Toggle_ON", 2))
    widgets_front.append(f'jbox.toggle_button{{ graphics = {{ node = "{sid}_on" }}, value = "/custom_properties/{sid}_on" }}')
    # Level
    nodes_front.append((f"{sid}_level", cx - SK // 2, STRIP_Y + 165, "KnobSmall", 63))
    widgets_front.append(f'jbox.analog_knob{{ graphics = {{ node = "{sid}_level" }}, value = "/custom_properties/{sid}_level" }}')
    # Drop zone (bounds only: the art is painted on the panel)
    nodes_front.append((f"{sid}_drop", cx - 80, STRIP_Y + 300, "DropZone_160x170", 1))
    widgets_front.append(f'jbox.sample_drop_zone{{ graphics = {{ node = "{sid}_drop" }}, user_sample_index = {i} }}')
    boxes.append((cx - 80, STRIP_Y + 300, cx + 80, STRIP_Y + 470, (10, 10, 14), (200, 200, 210)))
    labels.append(("DROP", cx, STRIP_Y + 345, 26, (200, 200, 210)))
    labels.append(("SAMPLE", cx, STRIP_Y + 380, 26, (200, 200, 210)))
    labels.append(("HERE", cx, STRIP_Y + 415, 26, (200, 200, 210)))
    # Sample / built-in
    nodes_front.append((f"{sid}_smp", cx - 75, STRIP_Y + 500, "Toggle_SAMPLE", 2))
    widgets_front.append(f'jbox.toggle_button{{ graphics = {{ node = "{sid}_smp" }}, value = "/custom_properties/{sid}_smp" }}')
    labels.append((note, cx, STRIP_Y + 568, 22, (170, 165, 150)))

# ---------------------------------------------------------------------------
# Image generation
# ---------------------------------------------------------------------------
os.makedirs(GUI, exist_ok=True)


def save(img, name):
    img.save(os.path.join(GUI, name + ".png"))


def centered(d, text, cx, y, size, color, bold=True):
    f = font(size, bold)
    w = d.textlength(text, font=f)
    d.text((cx - w / 2, y), text, font=f, fill=color)


def brushed(w, h, base):
    img = Image.new("RGBA", (w, h), base + (255,))
    d = ImageDraw.Draw(img)
    import random
    rnd = random.Random(7)
    for yy in range(0, h, 3):
        v = rnd.randint(-6, 6)
        d.line([(0, yy), (w, yy)], fill=tuple(max(0, min(255, c + v)) for c in base) + (255,))
    return img


def panel_front():
    img = brushed(W, H, (34, 30, 44))
    d = ImageDraw.Draw(img)
    # rack ears
    for x0 in (0, W - 180):
        d.rectangle([x0, 0, x0 + 179, H], fill=(52, 50, 60))
        for yy in range(60, H, RU):
            d.ellipse([x0 + 70, yy, x0 + 110, yy + 40], fill=(20, 20, 24))
    # gold band
    d.rectangle([180, 0, W - 181, 120], fill=(60, 18, 30))
    d.rectangle([180, 118, W - 181, 126], fill=(255, 200, 60))
    centered(d, "MICHIGAN DRUMLINE", 1350, 22, 72, (255, 200, 60))
    centered(d, "HBCU STYLE", 2120, 38, 50, (245, 240, 225), bold=False)
    for (x0, y0, x1, y1, fill, outline) in boxes:
        d.rounded_rectangle([x0, y0, x1, y1], radius=14, fill=fill + (255,), outline=outline + (255,), width=4)
    for (text, cx, y, size, color) in labels:
        centered(d, text, cx, y, size, color)
    # LCD bezel behind the tempo value display
    d.rounded_rectangle([230, 195, 750, 335], radius=10, fill=(8, 10, 8), outline=(120, 120, 120), width=3)
    return img


def knob_strip(size, frames=63, cap=(200, 30, 50)):
    strip = Image.new("RGBA", (size, size * frames), (0, 0, 0, 0))
    for f in range(frames):
        fr = Image.new("RGBA", (size * 4, size * 4), (0, 0, 0, 0))
        d = ImageDraw.Draw(fr)
        s = size * 4
        c = s / 2
        r = s * 0.42
        d.ellipse([c - r, c - r, c + r, c + r], fill=(25, 25, 30), outline=(150, 150, 160), width=8)
        r2 = s * 0.33
        d.ellipse([c - r2, c - r2, c + r2, c + r2], fill=cap + (255,))
        a = math.radians(-135 + 270 * f / (frames - 1))
        x2, y2 = c + math.sin(a) * r * 0.92, c - math.cos(a) * r * 0.92
        d.line([(c, c), (x2, y2)], fill=(255, 230, 150), width=int(s * 0.06))
        strip.paste(fr.resize((size, size), Image.LANCZOS), (0, f * size))
    return strip


def button_strip(w, h, text, on_color=(255, 200, 60), frames=2, text_size=26):
    strip = Image.new("RGBA", (w, h * frames), (0, 0, 0, 0))
    for f in range(frames):
        on = f == 1
        fr = Image.new("RGBA", (w, h), (0, 0, 0, 0))
        d = ImageDraw.Draw(fr)
        d.rounded_rectangle([2, 2, w - 3, h - 3], radius=10,
                            fill=(on_color if on else (50, 50, 58)) + (255,), outline=(20, 20, 20, 255), width=3)
        size = text_size
        while size > 14 and d.textlength(text, font=font(size)) > w - 16:
            size -= 1                                   # shrink long labels to fit the button
        centered(d, text, w // 2, h // 2 - size // 2 - 2, size, (20, 20, 20) if on else (220, 215, 200))
        strip.paste(fr, (0, f * h))
    return strip


def fill_button():
    w = h = 300
    strip = Image.new("RGBA", (w, h * 2), (0, 0, 0, 0))
    for f in range(2):
        fr = Image.new("RGBA", (w, h), (0, 0, 0, 0))
        d = ImageDraw.Draw(fr)
        d.ellipse([6, 6, w - 6, h - 6], fill=(255, 200, 60) if f else (190, 40, 60), outline=(250, 240, 220), width=8)
        centered(d, "FILL", w // 2, h // 2 - 40, 72, (30, 20, 20) if f else (255, 240, 220))
        strip.paste(fr, (0, f * h))
    return strip


def led(size=60):
    strip = Image.new("RGBA", (size, size * 2), (0, 0, 0, 0))
    for f in range(2):
        fr = Image.new("RGBA", (size, size), (0, 0, 0, 0))
        d = ImageDraw.Draw(fr)
        d.ellipse([5, 5, size - 5, size - 5], fill=(255, 60, 60) if f else (60, 20, 20), outline=(10, 10, 10), width=3)
        strip.paste(fr, (0, f * size))
    return strip


def band_meter():
    w, h = 500, 80
    strip = Image.new("RGBA", (w, h * 3), (0, 0, 0, 0))
    for f in range(3):
        fr = Image.new("RGBA", (w, h), (0, 0, 0, 0))
        d = ImageDraw.Draw(fr)
        for j, lab in enumerate(["SLOW", "MID", "FAST"]):
            x0 = 5 + j * 165
            lit = j == f
            d.rounded_rectangle([x0, 5, x0 + 155, h - 5], radius=8,
                                fill=(255, 200, 60, 255) if lit else (40, 36, 30, 255), outline=(10, 10, 10, 255), width=3)
            centered(d, lab, x0 + 77, h // 2 - 16, 30, (20, 20, 20) if lit else (150, 140, 120))
        strip.paste(fr, (0, f * h))
    return strip


def transparent(w, h):
    return Image.new("RGBA", (w, h), (0, 0, 0, 0))


def stock_placeholder(w, h, text, frames=1):
    """Stand-in for an SDK stock part. Replace with the SDK's own image before building."""
    strip = Image.new("RGBA", (w, h * frames), (0, 0, 0, 0))
    for f in range(frames):
        fr = Image.new("RGBA", (w, h), (200, 200, 200, 255))
        d = ImageDraw.Draw(fr)
        d.rectangle([0, 0, w - 1, h - 1], outline=(0, 0, 0), width=3)
        centered(d, text, w // 2, h // 2 - 10, 18, (0, 0, 0))
        strip.paste(fr, (0, f * h))
    return strip


def plain_panel(w, h, title):
    img = brushed(w, h, (34, 30, 44))
    d = ImageDraw.Draw(img)
    for x0 in (0, w - 180):
        d.rectangle([x0, 0, x0 + 179, h], fill=(52, 50, 60))
    if title:
        centered(d, title, w // 2, h // 2 - 25, 48, (255, 200, 60))
    return img


# Write images
save(panel_front(), "Panel_Front")
back = plain_panel(W, H, "")
bd = ImageDraw.Draw(back)
centered(bd, "MICHIGAN DRUMLINE  -  HBCU STYLE", W // 2, 600, 72, (255, 200, 60))
centered(bd, "AUDIO OUT", 3082, 140, 34, (235, 225, 200))
centered(bd, "L", 2967, 530, 34, (235, 225, 200)); centered(bd, "R", 3127, 530, 34, (235, 225, 200))
save(back, "Panel_Back")
save(plain_panel(W, FOLD_H, "MICHIGAN DRUMLINE  HBCU STYLE"), "Panel_Folded_Front")
fb = plain_panel(W, FOLD_H, "")
ImageDraw.Draw(fb).ellipse([240, 55, 280, 95], fill=(5, 5, 5))  # cable hole
save(fb, "Panel_Folded_Back")
save(knob_strip(KN), "Knob")
save(knob_strip(SK, cap=(60, 60, 75)), "KnobSmall")
save(fill_button(), "FillButton")
save(led(), "Led")
save(band_meter(), "BandMeter")
save(transparent(500, 120), "Display_500x120")
save(transparent(160, 170), "DropZone_160x170")
save(button_strip(150, 60, "ON", on_color=(90, 220, 110)), "Toggle_ON")
save(button_strip(150, 60, "SAMPLE", on_color=(90, 170, 255)), "Toggle_SAMPLE")
save(button_strip(150, 70, "HIT ON 1"), "Toggle_HIT_ON_1")
save(button_strip(250, 110, "CADENCE", on_color=(90, 220, 110), text_size=36), "Toggle_CADENCE")
save(transparent(720, 80), "Display_720x80")
save(stock_placeholder(290, 110, "PatchBrowseGroup (SDK)"), "PatchBrowseGroup")
save(button_strip(150, 70, "REVERB", on_color=(90, 220, 110)), "Toggle_REVERB")
save(button_strip(150, 70, "FREEZE", on_color=(90, 170, 255)), "Toggle_FREEZE")
for path, text, w in radio_images:
    save(button_strip(w, 70, text, text_size=24), path)
# SDK stock-part stand-ins (sizes match the SDK parts; swap in the real ones).
save(stock_placeholder(400, 65, "TapeHorz (SDK)"), "TapeHorz")
save(stock_placeholder(300, 100, "Placeholder (SDK)"), "Placeholder")
save(stock_placeholder(95, 105, "Jack", frames=3), "SharedAudioJack")

# ---------------------------------------------------------------------------
# device_2D.lua / hdgui_2D.lua
# ---------------------------------------------------------------------------


def node_line(name, x, y, path, frames):
    fr = f", frames = {frames}" if frames > 1 else ""
    return f'    {name} = {{ offset = {{ {x}, {y} }}, {{ path = "{path}"{fr} }} }},'


dev = ['-- Generated by tools/generate.py.', 'format_version = "2.0"', '',
       'front = {', '  Panel_Front = {{ path = "Panel_Front" }},', '  {']
dev += [node_line(*n) for n in nodes_front]
dev += ['  },', '}', '',
        'folded_front = {', '  Panel_Folded_Front = {{ path = "Panel_Folded_Front" }},', '  {',
        '    DeviceName_Folded = { offset = { 200, 43 }, { path = "TapeHorz" } },', '  },', '}', '',
        'back = {', '  Panel_Back = {{ path = "Panel_Back" }},', '  {',
        '    DeviceName_Back = { offset = { 200, 40 }, { path = "TapeHorz" } },',
        '    Placeholder = { offset = { 1735, 200 }, { path = "Placeholder" } },',
        '    OutLeft = { offset = { 2920, 200 }, { path = "SharedAudioJack", frames = 3 } },',
        '    OutRight = { offset = { 3080, 200 }, { path = "SharedAudioJack", frames = 3 } },',
        '  },', '}', '',
        'folded_back = {', '  Panel_Folded_Back = {{ path = "Panel_Folded_Back" }},',
        '  CableOrigin = { offset = { 260, 75 } },', '  {',
        '    DeviceName_Back_Folded = { offset = { 400, 43 }, { path = "TapeHorz" } },', '  },', '}', '']

hd = ['-- Generated by tools/generate.py.', 'format_version = "2.0"', '',
      'front = jbox.panel{', '  graphics = { node = "Panel_Front" },', '  widgets = {']
hd += [f'    {w},' for w in widgets_front]
hd += ['  },', '}', '',
       'folded_front = jbox.panel{ graphics = { node = "Panel_Folded_Front" }, widgets = {',
       '  jbox.device_name{ graphics = { node = "DeviceName_Folded" } },', '} }', '',
       'back = jbox.panel{ graphics = { node = "Panel_Back" }, widgets = {',
       '  jbox.device_name{ graphics = { node = "DeviceName_Back" } },',
       '  jbox.audio_output_socket{ graphics = { node = "OutLeft" }, socket = "/audio_outputs/outLeft" },',
       '  jbox.audio_output_socket{ graphics = { node = "OutRight" }, socket = "/audio_outputs/outRight" },',
       '  jbox.placeholder{ graphics = { node = "Placeholder" } },', '} }', '',
       'folded_back = jbox.panel{ graphics = { node = "Panel_Folded_Back" }, cable_origin = { node = "CableOrigin" }, widgets = {',
       '  jbox.device_name{ graphics = { node = "DeviceName_Back_Folded" } },', '} }', '']


def write(rel, lines):
    path = os.path.join(ROOT, rel)
    os.makedirs(os.path.dirname(path), exist_ok=True)
    with open(path, "w") as f:
        f.write("\n".join(lines) + ("\n" if lines and lines[-1] != "" else ""))


tx = ['-- Generated by tools/generate.py.', 'format_version = "1.0"', '', 'texts = {']
tx += [f'  ["{k}"] = {lua_str(v)},' for k, v in texts.items()]
tx += ['}', '']

write("motherboard_def.lua", mb)
write("realtime_controller.lua", rc)
write("Resources/English/texts.lua", tx)
write("GUI2D/device_2D.lua", dev)
write("GUI2D/hdgui_2D.lua", hd)
write("src/cpp/Params.h", cpp)

# Sanity: widget rectangles must stay inside the panel and not overlap.
rects = []
for (n, x, y, path, frames) in nodes_front:
    im = Image.open(os.path.join(GUI, path + ".png"))
    w, h = im.size[0], im.size[1] // frames
    assert w % 5 == 0 and h % 5 == 0, f"{path}: frame size {w}x{h} must be multiples of 5"
    assert 0 <= x and x + w <= W and 0 <= y and y + h <= H, f"{n} outside panel"
    assert x >= 25 and x + w <= W - 25, f"{n} inside 25px side margin"
    rects.append((n, x, y, x + w, y + h))
for i, a in enumerate(rects):
    for b in rects[i + 1:]:
        if a[1] < b[3] and b[1] < a[3] and a[2] < b[4] and b[2] < a[4]:
            raise SystemExit(f"overlap: {a[0]} and {b[0]}")
print(f"ok: {len(P)} parameters, {len(SOUNDS)} sounds, {len(widgets_front)} front widgets, panel {W}x{H}")


# ---------------------------------------------------------------------------
# Presets (Reason patches) -> Public/*.repatch
# Values are the raw property values: percent/nonlinear knobs 0..1, selectors = option index.
# ---------------------------------------------------------------------------
def decay_data(seconds): return math.log(seconds / 0.2) / math.log(60)
def lowcut_data(hz): return math.log(hz / 20) / math.log(40)

PRESETS = {
    "Init": {},
    "Stadium Saturday": dict(rev_mix=0.3, rev_size=0.9, rev_decay=decay_data(3.5), rev_predelay=40 / 250,
                             rev_lowcut=lowcut_data(250), players_snare=7, players_tenor=3, players_cym=3,
                             tension=0.8, tightness=0.85),
    "Practice Room": dict(rev_mix=0.14, rev_size=0.22, rev_decay=decay_data(0.8), rev_predelay=5 / 250,
                          rev_lowcut=lowcut_data(150), players_bass=0, players_snare=0, players_tenor=0,
                          players_cym=0, humanize=0.35),
    "Stand Tune": dict(cadence_pattern=2, rev_mix=0.25, rev_size=0.7, rev_decay=decay_data(2.4),
                       players_snare=5, players_tenor=2, humanize=0.6, fill_length=2),
    "Battle of the Bands": dict(tension=0.92, players_bass=1, players_snare=9, players_tenor=4, players_cym=3,
                                tightness=0.92, fill_intensity=1.0, fill_accent=0.9, sec_snare=0.9,
                                sec_tenor=0.85, rev_mix=0.2, rev_size=0.8, rev_decay=decay_data(2.2),
                                fill_style=3),
    "Deep Basses": dict(tension=0.55, sec_bass=1.0, players_bass=1, tune=10, rev_lowcut=lowcut_data(320),
                        rev_mix=0.22),
    "Field Show": dict(rev_mix=0.35, rev_size=1.0, rev_decay=decay_data(4.5), rev_predelay=70 / 250,
                       rev_lowcut=lowcut_data(300), players_snare=8, players_tenor=4, players_cym=4,
                       tightness=0.75, cadence_pattern=3),
}
PRODUCT_ID = "com.yourname.MichiganDrumline"
VERSION = "1.0.0d1"
pub = os.path.join(ROOT, "Public")
os.makedirs(pub, exist_ok=True)
names = {p["name"]: p for p in P}
for preset, values in PRESETS.items():
    for k in values:
        assert k in names, f"preset {preset}: unknown property {k}"
    out = ['<?xml version="1.0"?>',
           f'<JukeboxPatch version="2.0"  deviceProductID="{PRODUCT_ID}"  deviceVersion="{VERSION}" >',
           '    <DeviceNameInEnglish>', '        Michigan Drumline', '    </DeviceNameInEnglish>',
           '    <Properties>', '        <Object name="custom_properties" >']
    for p in P:
        if p["kind"] == "sel" and not p.get("persist", True):
            continue
        v = values.get(p["name"], p["default"])
        out += [f'            <Value property="{p["name"]}"  type="number" >', f'                {round(float(v), 6)}',
                '            </Value>']
    out += ['        </Object>', '    </Properties>', '</JukeboxPatch>', '']
    with open(os.path.join(pub, preset + ".repatch"), "w") as f:
        f.write("\n".join(out))
print(f"ok: {len(PRESETS)} presets in Public/")


# ===========================================================================
# PLAYER DEVICE (player/): sends fills and cadences out as MIDI notes
# ===========================================================================
PL = os.path.join(ROOT, "player")
PH = 3 * RU
PP = []   # player parameters (subset of the instrument's, same names and meanings)
for name in ["fill_button", "fill_style", "fill_length", "fill_timing", "fill_intensity", "fill_accent",
             "fill_hit", "cadence_on", "cadence_pattern", "humanize"]:
    PP.append(dict(names[name]))
PP.append(dict(name="groove_level", ui="Groove Dynamics", kind="pct", default=0.85, short="Groove Lvl"))
for tag, p in enumerate(PP, start=1):
    p["tag"] = tag

ptexts = {"unit_bpm": "^0 BPM", "unit_plain": "^0"}
for p in PP:
    ptexts[p["name"]] = p["ui"]; ptexts[p["name"] + "_short"] = p["short"][:16]; ptexts[p["name"] + "_shortest"] = p["short"][:8]
    if p["kind"] == "sel":
        for j, lab in enumerate(p["labels"]):
            ptexts[f"{p['name']}_v{j}"] = lab
for r in RT:
    ptexts[r["name"]] = r["ui"]
    for j, lab in enumerate(r.get("labels", [])):
        ptexts[f"{r['name']}_v{j}"] = lab

pmb = ['-- Generated by tools/generate.py. Edit the generator, not this file.', 'format_version = "3.0"', '',
       'custom_properties = jbox.property_set{', '  document_owner = {', '    properties = {']
for p in PP:
    pmb.append(f"      {p['name']} = jbox.number{{")
    pmb.append(f"        property_tag = {p['tag']},")
    if p["kind"] == "sel":
        pmb.append(f"        steps = {len(p['labels'])},")
    pmb.append(f"        default = {p['default']},")
    if p["kind"] == "sel" and not p.get("persist", True):
        pmb.append('        persistence = "none",')
    pmb.append(f'        ui_name = jbox.ui_text("{p["name"]}"),')
    pmb.append(f"        ui_type = {ui_type(p)},")
    pmb.append("      },")
mbi = mb.index('  rtc_owner = {')
mbe = next(i for i, l in enumerate(mb) if l.startswith('-- One user sample'))
pmb += ['    },', '  },', ''] + mb[mbi:mbe]   # same rtc/rt owner sections as the instrument (ends with '}', '')
pmb += ['remote_implementation_chart = {']
for p in PP:
    pmb.append(f'  ["/custom_properties/{p["name"]}"] = {{ internal_name = {lua_str(p["ui"])}, '
               f'short_ui_name = jbox.ui_text("{p["name"]}_short"), shortest_ui_name = jbox.ui_text("{p["name"]}_shortest") }},')
pmb += ['}', '', 'midi_implementation_chart = {', '  midi_cc_chart = {',
        '    [12] = "/custom_properties/fill_intensity",', '    [13] = "/custom_properties/fill_accent",',
        '    [14] = "/custom_properties/humanize",', '    [15] = "/custom_properties/groove_level",',
        '  },', '}', '']

prc = ['-- Generated by tools/generate.py.', 'format_version = "1.0"', '']
prc += rc[rc.index('rtc_bindings = {'):rc.index('rt_input_setup = {')]
prc += ['rt_input_setup = {', '  notify = {', '    "/note_states/*",', '    "/environment/player_bypassed",',
        '    "/transport/request_reset_audio",', '    "/transport/playing",', '    "/transport/play_pos",',
        '    "/transport/tempo",', '    "/transport/time_signature_numerator",']
prc += [f'    "/custom_properties/{p["name"]}",' for p in PP]
prc += ['  },', '}', '', 'sample_rate_setup = {', '  native = { 22050, 44100, 48000, 88200, 96000, 192000 },', '}', '']

pcpp = ['// Generated by tools/generate.py.', '#pragma once', '', 'namespace michigandrumline_player {', '',
        'enum ParamTag : int {']
pcpp += [f'  kTag_{p["name"]} = {p["tag"]},' for p in PP]
pcpp += ['};', '', f'constexpr int kNumParams = {len(PP)};', 'constexpr const char* kParamNames[kNumParams] = {']
pcpp += [f'  "{p["name"]}",' for p in PP]
pcpp += ['};', '', '} // namespace michigandrumline_player', '']

# --- Player panel layout (reuses the widget helpers above) ---
nodes_front, widgets_front, labels, boxes, radio_images = [], [], [], [], []
nodes_front.append(("DeviceName", 200, TOP, "TapeHorz", 1))
widgets_front.append('jbox.device_name{ graphics = { node = "DeviceName" } }')
boxes.append((200, 140, 780, 1010, (22, 22, 30), (255, 200, 60)))
labels.append(("TEMPO FROM REASON", 490, 160, 30, (255, 200, 60)))
nodes_front.append(("TempoDisplay", 240, 205, "Display_500x120", 1))
widgets_front.append('jbox.value_display{ graphics = { node = "TempoDisplay" }, value = "/custom_properties/tempo_display", text_style = "Big LCD font", text_color = { 255, 200, 60 } }')
nodes_front.append(("BandMeter", 240, 345, "BandMeter", 3))
widgets_front.append('jbox.sequence_meter{ graphics = { node = "BandMeter" }, value = "/custom_properties/tempo_band" }')
nodes_front.append(("FillButton", 290, 450, "FillButton", 2))
widgets_front.append('jbox.momentary_button{ graphics = { node = "FillButton" }, value = "/custom_properties/fill_button" }')
nodes_front.append(("FillLed", 460, 790, "Led", 2))
widgets_front.append('jbox.sequence_meter{ graphics = { node = "FillLed" }, value = "/custom_properties/fill_active" }')
labels.append(("FILL PLAYING", 490, 850, 28, (235, 225, 200)))
labels.append(("or play C3", 490, 900, 28, (170, 165, 150)))

boxes.append((810, 140, 1400, 1010, (22, 22, 30), (90, 90, 110)))
radio_group("fill_style", ["AUTO", "SLOW", "MID", "FAST"], 830, 240, 130, 12, "STYLE")
radio_group("fill_length", ["1 BEAT", "2 BEATS", "1 BAR", "2 BARS"], 830, 400, 130, 12, "LENGTH")
radio_group("fill_timing", ["LAND ON 1", "NEXT BEAT", "NOW"], 830, 560, 175, 12, "TIMING")
toggle("FillHit", "fill_hit", 840, 760, "Toggle_HIT_ON_1")
knob("FillIntensity", "fill_intensity", 1035, 720, "INTENSITY")
knob("FillAccent", "fill_accent", 1245, 720, "ACCENTS")

boxes.append((1430, 140, 2640, 1010, (22, 22, 30), (255, 200, 60)))
labels.append(("CADENCE  (GROOVE)", 2035, 160, 34, (255, 200, 60)))
toggle("CadenceOn", "cadence_on", 1470, 240, "Toggle_CADENCE")
nodes_front.append(("CadenceLed", 1565, 380, "Led", 2))
widgets_front.append('jbox.sequence_meter{ graphics = { node = "CadenceLed" }, value = "/custom_properties/cadence_active" }')
labels.append(("hold C#3 to groove", 1595, 450, 24, (170, 165, 150)))
for j, opt in enumerate(PATTERNS):
    row, col = divmod(j, 3)                          # 3 per row on the Player, in order
    x, y = 1760 + col * 212, 240 + row * 110
    node = f"cadence_pattern_r{j}"
    path = f"Radio_{key(opt)}_200"
    nodes_front.append((node, x, y, path, 2))
    widgets_front.append(f'jbox.radio_button{{ graphics = {{ node = "{node}" }}, value = "/custom_properties/cadence_pattern", index = {j} }}')
knob("GrooveLevel", "groove_level", 1620, 680, "GROOVE DYNAMICS")
knob("Humanize", "humanize", 2160, 680, "HUMANIZE")

boxes.append((2670, 140, 3400, 1010, (22, 22, 30), (90, 90, 110)))
labels.append(("HOW TO USE", 3035, 160, 34, (255, 200, 60)))
for j, line in enumerate(["Snaps onto Michigan Drumline", "(or any drum instrument).", "",
                          "C3  =  play a fill", "hold C#3  =  play the groove", "other keys pass through", "",
                          "SEND TO TRACK (top of this", "Player) prints the fills and", "grooves as MIDI you can edit."]):
    labels.append((line, 3035, 240 + j * 70, 30, (235, 225, 200)))

def player_panel(w, h):
    img = brushed(w, h, (34, 30, 44))
    d = ImageDraw.Draw(img)
    d.rectangle([0, 0, w, 120], fill=(60, 18, 30))
    d.rectangle([0, 118, w, 126], fill=(255, 200, 60))
    centered(d, "MICHIGAN DRUMLINE PLAYER", 1500, 22, 64, (255, 200, 60))
    centered(d, "fills & cadences as MIDI", 2500, 40, 44, (245, 240, 225), bold=False)
    for (x0, y0, x1, y1, fill, outline) in boxes:
        d.rounded_rectangle([x0, y0, x1, y1], radius=14, fill=fill + (255,), outline=outline + (255,), width=4)
    for (text, cx, y, size, color) in labels:
        if text:
            centered(d, text, cx, y, size, color)
    d.rounded_rectangle([230, 195, 750, 335], radius=10, fill=(8, 10, 8), outline=(120, 120, 120), width=3)
    return img

os.makedirs(os.path.join(PL, "GUI2D"), exist_ok=True)
pgui = os.path.join(PL, "GUI2D")
player_panel(W, PH).save(os.path.join(pgui, "Panel_Front.png"))
pb = brushed(W, PH, (34, 30, 44)); pbd = ImageDraw.Draw(pb)
centered(pbd, "MICHIGAN DRUMLINE PLAYER", W // 2, 420, 64, (255, 200, 60))
pb.save(os.path.join(pgui, "Panel_Back.png"))
# Shared widget art
import shutil
for (n, x, y, path, frames) in nodes_front:
    src = os.path.join(GUI, path + ".png")
    shutil.copyfile(src, os.path.join(pgui, path + ".png"))
shutil.copyfile(os.path.join(GUI, "Placeholder.png"), os.path.join(pgui, "Placeholder.png"))

pdev = ['-- Generated by tools/generate.py.', 'format_version = "2.0"', 'panel_type = "note_player"', '',
        'front = {', '  Panel_Front = {{ path = "Panel_Front" }},', '  {']
pdev += [node_line(*n) for n in nodes_front]
pdev += ['  },', '}', '', 'back = {', '  Panel_Back = {{ path = "Panel_Back" }},', '  {',
         '    DeviceName_Back = { offset = { 200, 40 }, { path = "TapeHorz" } },',
         '    Placeholder = { offset = { 1735, 600 }, { path = "Placeholder" } },', '  },', '}', '']
phd = ['-- Generated by tools/generate.py.', 'format_version = "2.0"', '',
       'front = jbox.panel{', '  graphics = { node = "Panel_Front" },', '  widgets = {']
phd += [f'    {w},' for w in widgets_front]
phd += ['  },', '}', '', 'back = jbox.panel{ graphics = { node = "Panel_Back" }, widgets = {',
        '  jbox.device_name{ graphics = { node = "DeviceName_Back" } },',
        '  jbox.placeholder{ graphics = { node = "Placeholder" } },', '} }', '']

ptx = ['-- Generated by tools/generate.py.', 'format_version = "1.0"', '', 'texts = {']
ptx += [f'  ["{k}"] = {lua_str(v)},' for k, v in ptexts.items()]
ptx += ['}', '']
write("player/motherboard_def.lua", pmb)
write("player/realtime_controller.lua", prc)
write("player/Resources/English/texts.lua", ptx)
write("player/GUI2D/device_2D.lua", pdev)
write("player/GUI2D/hdgui_2D.lua", phd)
write("player/src/cpp/PlayerParams.h", pcpp)

rects = []
for (n, x, y, path, frames) in nodes_front:
    im = Image.open(os.path.join(pgui, path + ".png"))
    w, h = im.size[0], im.size[1] // frames
    assert x >= 25 and x + w <= 3590 - 25 and y + h <= PH, f"player: {n} outside the visible panel"
    rects.append((n, x, y, x + w, y + h))
for i, a in enumerate(rects):
    for b in rects[i + 1:]:
        if a[1] < b[3] and b[1] < a[3] and a[2] < b[4] and b[2] < a[4]:
            raise SystemExit(f"player overlap: {a[0]} and {b[0]}")
print(f"ok: player with {len(PP)} parameters, {len(widgets_front)} widgets")


# ===========================================================================
# FACTORY SAMPLE KIT (recorded drums): Lua sample properties + src/dsp/FactoryKit.h
# Built from tools/factory_kit.json (written by tools/prepare_samples.py).
# ===========================================================================
import json
kit_path = os.path.join(ROOT, "tools", "factory_kit.json")
if os.path.exists(kit_path):
    kit = json.load(open(kit_path))
    files = []          # factory slot -> file
    slot_of = {}
    for g, info in kit["groups"].items():
        for t in info["takes"]:
            slot_of[t["file"]] = len(files); files.append((g, t["file"], t["layer"], info["layers"]))
    P_ = lambda g: kit["groups"][g].get("pitch_hz", 1.0)
    # key -> (group, target pitch or None, only these layers)
    MAP = [("kBass1", "bass", 62.0, None), ("kBass2", "bass", 76.0, None), ("kBass3", "bass", 92.0, None),
           ("kBass4", "bass", 112.0, None), ("kBass5", "bass", 136.0, None),
           ("kSnare", "snare", None, None), ("kSnareRim", "rim", None, None), ("kSnareClick", "click", None, None),
           ("kSnareBuzz", "snare", None, [0, 1, 2]),
           ("kTenor1", "tenorH", 262.0, None), ("kTenor2", "tenorH", 233.0, None),
           ("kTenor3", "tenorL", 208.0, None), ("kTenor4", "tenorL", 185.0, None),   # damped below
           ("kSpock1", "tenorH", 380.0, None), ("kSpock2", "tenorH", 452.0, None),
           ("kCrash", "crash", None, None), ("kCrashChoke", "choke", None, None), ("kCymTap", "tap", None, None)]
    # extra damping (seconds to -60 dB) where a retuned recording rings longer than real quints
    DAMP = {"kTenor3": 0.37, "kTenor4": 0.37}
    zones = []
    for inst, g, target, only in MAP:
        info = kit["groups"][g]
        ratio = (target / info["pitch_hz"]) if target else 1.0
        layers_used = sorted({t["layer"] for t in info["takes"] if only is None or t["layer"] in only})
        for t in info["takes"]:
            if t["layer"] in layers_used:
                zones.append((inst, slot_of[t["file"]], layers_used.index(t["layer"]), len(layers_used), ratio, DAMP.get(inst, 0.0)))
    fk = ['// Generated by tools/generate.py from tools/factory_kit.json.',
          f'// Recordings: {kit["source"]}.', '#pragma once', '', 'namespace br {', '',
          f'constexpr int kNumFactorySlots = {len(files)};', 'constexpr const char* kFactoryFiles[kNumFactorySlots] = {']
    fk += [f'  "{f}",' for (_, f, _, _) in files]
    fk += ['};', '', '// inst, factory slot, strength layer, number of layers, pitch ratio, extra damping (s, 0 = none)',
           'struct FactoryZone { int inst; int slot; int layer; int layers; float ratio; float damp; };',
           f'constexpr int kNumFactoryZones = {len(zones)};', 'inline const FactoryZone* factoryZones() {',
           '  static const FactoryZone z[kNumFactoryZones] = {']
    fk += [f'    {{{i}, {s}, {l}, {n}, {r:.4f}f, {dm:.3f}f}},' for (i, s, l, n, r, dm) in zones]
    fk += ['  };', '  return z;', '}', '', '} // namespace br', '']
    write("src/dsp/FactoryKit.h", fk)
    # Lua: one sample property per recording (Reason loads it from the device's Private folder).
    props = [f'      factory_{i:03d} = jbox.sample{{ property_tag = {1000 + i}, default = "/Private/Samples/{f}" }},'
             for i, (_, f, _, _) in enumerate(files)]
    mbt = open(os.path.join(ROOT, "motherboard_def.lua")).read()
    mbt = mbt.replace("      instance = jbox.native_object{},\n",
                      "      instance = jbox.native_object{},\n      -- factory recordings (CC0, see Private/Samples/LICENSE.txt)\n" + "\n".join(props) + "\n", 1)
    open(os.path.join(ROOT, "motherboard_def.lua"), "w").write(mbt)
    rct = open(os.path.join(ROOT, "realtime_controller.lua")).read()
    rct = rct.replace('    "/note_states/*",\n', '    "/note_states/*",\n' + "".join(f'    "/custom_properties/factory_{i:03d}",\n' for i in range(len(files))), 1)
    open(os.path.join(ROOT, "realtime_controller.lua"), "w").write(rct)
    print(f"ok: factory kit with {len(files)} recordings, {len(zones)} zones")
