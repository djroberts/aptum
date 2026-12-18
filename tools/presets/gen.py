#!/usr/bin/env python3
"""Generates Aptum factory patches (.aptpreset) from compact definitions.
Usage: python3 tools/presets/gen.py Presets
Patches live in this file and in more.py; gains.json holds per-patch master gain (level matching)."""
import math, os, sys
from xml.sax.saxutils import escape, quoteattr

def ei(x, lo, hi): return round(math.log(x / lo) / math.log(hi / lo), 4)
FXDIV = ["Off","1/32","1/16T","1/16","1/8T","1/16D","1/8","1/4T","1/8D","1/4","1/2T","1/4D","1/2","1/2D","1 bar","2 bars"]
def div(name): return round(FXDIV.index(name) / 15, 4)

def onoff(b): return "on" if b else "off"

# ---------------------------------------------------------------- building blocks
def osc(n, saw=None, pulse=None, sine=None, tri=None, pw=None, **kw):
    d = {}
    for w, v in (("saw", saw), ("pulse", pulse), ("sine", sine), ("tri", tri)):
        d[f"osc{n}_{w}_on"] = onoff(v is not None)
        if v is not None: d[f"osc{n}_{w}_level"] = v
    if pw is not None: d[f"osc{n}_pulse_width"] = pw
    for k, v in kw.items(): d[f"osc{n}_{k}"] = v
    return d

def sub(n, wave="Pulse", level=0.5, **kw):
    d = {f"sub{n}_on": "on", f"sub{n}_wave": wave, f"sub{n}_level": level}
    for k, v in kw.items(): d[f"sub{n}_{k}"] = v
    return d

def noise(n=1, type="White", level=0.2, **kw):
    p = "noise" if n == 1 else "noise2"
    d = {f"{p}_on": "on", f"{p}_type": type, f"{p}_level": level}
    for k, v in kw.items(): d[f"{p}_{k}"] = v
    return d

def env(n, a, d, s, r, ac=None, dc=None, rc=None, vol=None):
    p = "amp" if n == 1 else f"env{n}"
    out = {f"{p}_attack": a, f"{p}_decay": d, f"{p}_sustain": s, f"{p}_release": r}
    if ac is not None: out[f"{p}_attack_curve"] = ac
    if dc is not None: out[f"{p}_decay_curve"] = dc
    if rc is not None: out[f"{p}_release_curve"] = rc
    if vol is not None: out[f"{p}_volume"] = vol
    return out

def flt(n, type, cutoff, res=0, drive=0, key=0, **kw):
    d = {f"filter{n}_on": "on", f"filter{n}_type": type, f"filter{n}_cutoff": cutoff,
         f"filter{n}_res": res, f"filter{n}_drive": drive, f"filter{n}_key": key}
    for k, v in kw.items(): d[f"filter{n}_{k}"] = v
    return d

def lfo(n, shape="Sine", rate=1.0, **kw):
    d = {f"lfo{n}_shape": shape, f"lfo{n}_rate": rate}
    for k, v in kw.items(): d[f"lfo{n}_{k}"] = v
    return d

def voice(mode="Poly", glide=None, always=False):
    d = {"voice_mode": mode}
    if glide is not None: d["voice_glide"] = glide
    if always: d["voice_glide_always"] = "on"
    return d

def arp(mode="Up", rate="1/16", octaves=1, gate=0.5, swing=0, steps=None, rests=(), accents=(), latch=False):
    d = {"arp_on": "on", "arp_mode": mode, "arp_rate": rate, "arp_octaves": octaves, "arp_gate": gate}
    if swing: d["arp_swing"] = swing
    if steps: d["arp_steps"] = steps
    for s in rests: d[f"arp_step{s}"] = "off"
    for s in accents: d[f"arp_accent{s}"] = "on"
    if latch: d["arp_latch"] = "on"
    return d

# FX slots keep their default types: 1 chorus, 2 phaser, 3 flanger, 4 tremolo, 5 delay, 6 reverb
def chorus(mode=0, mix=0.5, width=1.0):
    return {"fx1_on": "on", "fx1_mode": mode, "fx1_mix": mix, "fx1_p1": width}
def phaser(rate=0.3, depth=0.7, fb=0.4, stereo=0.5, mix=0.5, stages=1):
    return {"fx2_on": "on", "fx2_mode": stages, "fx2_mix": mix, "fx2_p1": ei(rate, 0.02, 10), "fx2_p2": depth, "fx2_p3": fb, "fx2_p4": stereo}
def flanger(rate=0.15, depth=0.7, fb=0.5, delay=0.5, mix=0.5, neg=False):
    return {"fx3_on": "on", "fx3_mode": 1 if neg else 0, "fx3_mix": mix, "fx3_p1": ei(rate, 0.02, 10), "fx3_p2": depth, "fx3_p3": fb, "fx3_p4": delay}
def ringmod(freq=440, spread=0, lfo_rate=0.5, lfo_depth=0, mix=0.5, wave=0):
    # slot 3 switched to Ring Mod: every parameter set explicitly
    return {"fx3_type": "Ring Mod", "fx3_on": "on", "fx3_mode": wave, "fx3_mix": mix, "fx3_p1": ei(freq, 20, 5000),
            "fx3_p2": spread, "fx3_p3": ei(lfo_rate, 0.05, 20), "fx3_p4": lfo_depth, "fx3_p5": 0}
def trem(rate=4.5, depth=0.4, stereo=1.0, sync="Off", wave=0):
    return {"fx4_on": "on", "fx4_mode": wave, "fx4_p1": ei(rate, 0.1, 20), "fx4_p2": depth, "fx4_p3": stereo, "fx4_p4": div(sync)}
def delay(mode=1, mix=0.2, fb=0.4, tone=0.45, sync="1/8D", width=0.0, ms=375):
    return {"fx5_on": "on", "fx5_mode": mode, "fx5_mix": mix, "fx5_p1": ei(ms, 10, 2000), "fx5_p2": round(fb / 0.98, 4),
            "fx5_p3": tone, "fx5_p4": div(sync), "fx5_p5": width}
def reverb(mode=3, mix=0.25, decay=2.0, tone=8000, pre=20, width=1.0, diffuse=0.8):
    return {"fx6_on": "on", "fx6_mode": mode, "fx6_mix": mix, "fx6_p1": ei(decay, 0.2, 12), "fx6_p2": ei(tone, 1200, 18000),
            "fx6_p3": round(math.sqrt(pre / 250), 4), "fx6_p4": width, "fx6_p5": diffuse}
SPRING, PLATE, ROOM, VHALL = range(4)
HALL = VHALL   # the old FDN Hall was removed: it sounded the same as Vintage Hall
STEREO, PINGPONG, TAPE = range(3)

PATCHES = []
def P(cat, name, desc, *parts, mods=(), macros=(), master=None):
    params = {}
    for p in parts: params.update(p)
    if master is not None: params["master_gain"] = master
    routes = list(mods)
    for i, (mname, targets) in enumerate(macros):
        for dst, amt in targets:
            if dst.startswith("LFO ") and dst.endswith(" Volume") and amt == 0.0:
                # depth macro: LFO starts at 40 %, the macro takes it to 100 %
                key = f"lfo{dst.split()[1]}_volume"
                params.setdefault(key, 0.4)
                amt = round(1.0 - params[key], 2)
            routes.append((f"Macro {i + 1}", dst, amt))
    assert len(routes) <= 16, name
    for i, (src, dst, amt) in enumerate(routes):
        params[f"mod{i + 1}_src"] = src
        params[f"mod{i + 1}_dst"] = dst
        params[f"mod{i + 1}_amt"] = amt
    PATCHES.append((cat, name, desc, params, [m[0] for m in macros]))

F1 = "Filter 1 Cutoff"; R1 = "Filter 1 Resonance"; D1 = "Filter 1 Drive"
# macro presets used across patches
def BRIGHT(a=0.35): return ("Bright", [(F1, a)])
def GRIT(a=0.6): return ("Grit", [(D1, a)])
def ATTACK(a=0.35): return ("Attack", [("Env 1 Attack", a)])
def RELEASE(a=0.3): return ("Release", [("Env 1 Release", a)])

# ============================================================================ BASS
C = "Bass"
P(C, "Rubber Mini Bass", "Two detuned Mini saws and a square sub into a driven ladder with a snappy filter envelope. Legato with a short glide.",
  voice("Legato", 45), osc(1, saw=0.8, model="Mini D", level=0.65), osc(2, saw=0.8, model="Mini D", fine=6, level=0.55), sub(1, "Pulse", 0.55),
  env(1, 0, 0, 1, 70), env(2, 0.5, 320, 0.12, 120, dc=0.5), flt(1, "MG LP 24", 260, 0.34, 0.4, 0.5),
  mods=[("Env 2", F1, 0.36), ("Velocity", F1, 0.14), ("Mod Wheel", R1, 0.4)],
  macros=[BRIGHT(0.3), ("Pluck", [("Env 2 Decay", -0.25)]), GRIT(0.5), ("Sub", [("Sub 1 Level", 0.4)])])
P(C, "Acid Squelch", "One saw, an 18 dB resonant lowpass and a short decaying envelope. Overlap notes for slides, hit hard for accents.",
  voice("Legato", 70), osc(1, saw=0.8, level=0.75), env(1, 0, 900, 0.8, 40), env(2, 0.5, 230, 0, 150, dc=0.4),
  flt(1, "LP 18", 330, 0.78, 0.45, 0.3), delay(TAPE, 0.14, 0.34, 0.4, "1/8D"),
  mods=[("Env 2", F1, 0.42), ("Velocity", F1, 0.16), ("Mod Wheel", F1, 0.2)],
  macros=[("Cutoff", [(F1, 0.35)]), ("Reso", [(R1, 0.2)]), ("Env Mod", [("Env 2 Decay", 0.3)]), GRIT(0.5)])
P(C, "Reese Growl", "Two saws beating against each other over a clean direct-out sine sub, driven State-Machine lowpass with a slow wobble.",
  voice("Mono", 0), osc(1, saw=0.8, level=0.55, fine=-11, pan=-0.4), osc(2, saw=0.8, level=0.55, fine=11, pan=0.4),
  sub(1, "Sine", 0.6, out="Direct Out"), env(1, 0, 0, 1, 90), flt(1, "SM LP", 650, 0.22, 0.55, 0.4),
  lfo(1, "Sine", 0.22, trigger="Free"), phaser(0.2, 0.5, 0.4, 0.5, 0.3),
  mods=[("LFO 1", F1, 0.09), ("Mod Wheel", F1, 0.3)],
  macros=[BRIGHT(0.3), ("Detune", [("Osc 1 Fine", -0.08), ("Osc 2 Fine", 0.08)]), GRIT(0.45), ("Wobble", [("LFO 1 Rate", 0.3)])])
P(C, "Deep Sub Pluck", "Sine and triangle with a soft pluck on the filter: the round, clean modern sub that sits under everything.",
  voice("Mono", 0), osc(1, sine=0.8, tri=0.3, level=0.85), sub(1, "Sine", 0.5), env(1, 1, 900, 0.6, 140), env(2, 0.5, 180, 0, 100),
  flt(1, "JN LP", 700, 0.1, 0, 0.3), mods=[("Env 2", F1, 0.3), ("Velocity", F1, 0.1)],
  macros=[("Pluck", [(F1, 0.3)]), ("Sub", [("Sub 1 Level", 0.4)]), ("Decay", [("Env 1 Decay", 0.3)])])
P(C, "Juno Bass", "The Juno-106 bass: saw plus square sub, a quick resonant ladder envelope and a hint of chorus.",
  osc(1, saw=0.8, model="Juno DCO", level=0.7), sub(1, "Pulse", 0.6), env(1, 0, 600, 0.7, 80), env(2, 0.5, 260, 0.1, 100),
  flt(1, "JN LP", 300, 0.3, 0.1, 0.5), chorus(0, 0.3), mods=[("Env 2", F1, 0.35), ("Velocity", F1, 0.12)],
  macros=[BRIGHT(0.3), ("Reso", [(R1, 0.3)]), ("Sub", [("Sub 1 Level", 0.35)])])
P(C, "Funk Wah Bass", "Pulse bass through a resonant bandpass swept by a velocity-sensitive envelope: auto-wah funk. Play with dynamics.",
  voice("Legato", 25), osc(1, pulse=0.85, pw=0.35, level=0.8), sub(1, "Sine", 0.45, out="Direct Out"), env(1, 0.5, 500, 0.6, 80),
  env(2, 5, 280, 0.1, 120), flt(1, "SM BP", 380, 0.45, 0.2, 0.4, volume=1.5),
  mods=[("Env 2", F1, 0.3), ("Velocity", "Env 2 Decay", 0.15), ("Velocity", F1, 0.15)],
  macros=[("Wah", [(F1, 0.3)]), ("Q", [(R1, 0.3)]), ("Width", [("Osc 1 Pulse Width", 0.2)])])
P(C, "Wood Bass", "Osc 2 cross-modulated by Osc 3 with a quickly falling index: a woody, plucked FM-style bass.",
  voice("Mono", 0), osc(1, saw=None), osc(2, sine=0.85, level=0.85), osc(3, sine=0.8, octave=1, level=0), {"osc2_xmod": 0.25},
  env(1, 0, 1100, 0.2, 120), env(3, 0.5, 200, 0, 100), flt(1, "JN LP", 2500, 0, 0, 0.3),
  mods=[("Env 3", "Osc 2 X-Mod", 0.45), ("Velocity", "Osc 2 X-Mod", 0.2)],
  macros=[("Wood", [("Osc 2 X-Mod", 0.35)]), ("Decay", [("Env 1 Decay", 0.3)])])
P(C, "Hoover Bass", "Wide detuned pulse stack with a pitch scoop on every note: the rave hoover, an octave down. Mod wheel adds the scoop depth.",
  voice("Legato", 120, always=True), osc(1, pulse=0.8, pw=0.25, unison=5, detune=35, spread=0.9, level=0.6, octave=-1),
  osc(2, saw=0.8, unison=3, detune=25, spread=0.6, level=0.4), env(1, 0, 0, 1, 160), env(2, 0.5, 220, 0, 100),
  flt(1, "JP-8 LP 24", 1800, 0.15, 0.3, 0.3), lfo(1, "Sine", 0.4, trigger="Free"), chorus(1, 0.4),
  mods=[("Env 2", "Voice Pitch", -0.08), ("LFO 1", "Osc 1 Pulse Width", 0.15), ("Mod Wheel", "Voice Pitch", -0.05)],
  macros=[BRIGHT(0.25), ("Scoop", [("Env 2 Decay", 0.3)]), ("Width", [("Osc 1 Spread", 0.3)])])
P(C, "Synthwave Pulse Bass", "Octave-bouncing pulse bass with a tight filter and slapback: 80s night-drive basslines. Pair with the arp.",
  osc(1, pulse=0.8, pw=0.45, model="Curtis 3340", level=0.7), osc(2, pulse=0.6, pw=0.3, octave=1, level=0.25),
  env(1, 0, 300, 0.4, 60), env(2, 0.5, 180, 0.05, 80), flt(1, "JP-8 LP 24", 420, 0.25, 0.15, 0.5),
  delay(STEREO, 0.12, 0.2, 0.4, "1/16"), mods=[("Env 2", F1, 0.3), ("Velocity", F1, 0.12)],
  macros=[BRIGHT(0.3), ("Octave", [("Osc 2 Level", 0.5)]), ("Decay", [("Env 1 Decay", 0.3), ("Env 2 Decay", 0.25)])])
P(C, "Dirty Square Bass", "Square wave with a Mini sub, hammered through the MS-20 style lowpass with drive. Snarly and gritty.",
  voice("Mono", 20), osc(1, pulse=0.85, pw=0.5, model="Mini D", level=0.75), sub(1, "Pulse", 0.4, octave=-1),
  env(1, 0, 0, 1, 60), env(2, 0.5, 400, 0.25, 100), flt(1, "MS LP", 500, 0.45, 0.65, 0.4),
  mods=[("Env 2", F1, 0.28), ("Velocity", D1, 0.2)],
  macros=[BRIGHT(0.3), GRIT(0.35), ("Reso", [(R1, 0.3)])])

# ============================================================================ LEADS
C = "Leads"
P(C, "Silver Sync Lead", "Osc 2 hard-synced to a silent Osc 3, its pitch swept by an envelope for the classic tearing scream, doubled by a saw an octave down.",
  voice("Legato", 55), osc(1, saw=0.8, octave=-1, level=0.35), osc(2, saw=0.8, level=0.7), osc(3, sine=0.8, level=0), {"osc2_sync": "on"},
  env(1, 3, 0, 1, 220), env(2, 0.5, 900, 0.25, 300), flt(1, "JN LP", 5200, 0.12, 0, 0.3),
  lfo(1, "Sine", 5.6, delay=450, fade=700), delay(PINGPONG, 0.2, 0.38, 0.45, "1/8D"), reverb(PLATE, 0.16, 1.6),
  mods=[("Env 2", "Osc 2 Pitch Sweep", 0.3), ("Mod Wheel", "Osc 2 Pitch Sweep", 0.2), ("LFO 1", "Voice Pitch", 0.005), ("Velocity", F1, 0.1)],
  macros=[("Sweep", [("Osc 2 Pitch Sweep", 0.25)]), BRIGHT(0.2), ("Vibrato", [("LFO 1 Volume", 0.0)])])
P(C, "Fat Solo", "Three-voice unison Mini saw over a pulse an octave down, warm ladder with a gentle envelope wah, legato glide and delayed vibrato.",
  voice("Legato", 75), osc(1, saw=0.8, model="Mini D", unison=3, detune=11, spread=0.5, level=0.6),
  osc(2, pulse=0.8, pw=0.36, model="Mini D", octave=-1, level=0.45), env(1, 4, 0, 1, 180), env(2, 25, 450, 0.45, 250),
  flt(1, "MG LP 24", 1300, 0.28, 0.3, 0.5), lfo(1, "Sine", 5.2, delay=400, fade=900, volume=0.5),
  delay(PINGPONG, 0.22, 0.4, 0.4, "1/8D"), reverb(HALL, 0.15, 2.2),
  mods=[("Env 2", F1, 0.2), ("LFO 1", "Voice Pitch", 0.004), ("Mod Wheel", "LFO 1 Volume", 0.5), ("Velocity", F1, 0.1)],
  macros=[BRIGHT(0.3), ("Glide Wah", [("Env 2 Attack", 0.3)]), GRIT(0.4)])
P(C, "Breath Flute", "Soft sine/triangle tone with key-tracked breath noise that chuffs on the attack, a gentle swell and human vibrato.",
  voice("Legato", 35), osc(1, sine=0.8, tri=0.35, level=0.8), noise(1, "White", 0.1, tone=0.25, key=0.6, env="Env 3"),
  env(1, 70, 600, 0.85, 260), env(3, 15, 180, 0.35, 200), flt(1, "JN LP", 3200, 0.08, 0, 0.6),
  lfo(1, "Sine", 4.8, delay=350, fade=800), lfo(2, "Smooth Random", 3),
  delay(PINGPONG, 0.2, 0.42, 0.35, "1/4D"), reverb(VHALL, 0.3, 4.5),
  mods=[("LFO 1", "Voice Pitch", 0.0035), ("LFO 2", "Noise Level", 0.04), ("Mod Wheel", "Noise Level", 0.2),
        ("Aftertouch", "Noise Level", 0.15), ("Velocity", F1, 0.1)],
  macros=[("Breath", [("Noise Level", 0.25)]), BRIGHT(0.25), ATTACK(0.3)])
P(C, "Supersaw Anthem", "Seven-voice supersaw an octave stacked, bright and wide with a big hall and dotted delay. Festival leads in one key press.",
  osc(1, saw=0.8, unison=7, detune=28, spread=1, level=0.5), osc(2, saw=0.8, unison=5, detune=20, spread=1, octave=1, level=0.25),
  env(1, 3, 0, 1, 350), flt(1, "JP-8 LP 24", 6500, 0.1, 0, 0.2), delay(PINGPONG, 0.22, 0.45, 0.5, "1/8D"), reverb(HALL, 0.25, 3),
  mods=[("Velocity", F1, 0.08)], master=-8,
  macros=[BRIGHT(0.15), ("Detune", [("Osc 1 Detune", 0.25), ("Osc 2 Detune", 0.25)]), ("Octave", [("Osc 2 Level", 0.4)])])
P(C, "Chip Square Lead", "12.5 % pulse with instant arpeggio-style vibrato and a tiny glide: 8-bit melodies.",
  voice("Mono", 15), osc(1, pulse=0.8, pw=0.125, level=0.6), env(1, 0, 0, 1, 40), flt(1, "LP 12", 9000),
  lfo(1, "Triangle", 6.5, delay=250, fade=150), delay(STEREO, 0.15, 0.3, 0.6, "1/8"),
  mods=[("LFO 1", "Voice Pitch", 0.006), ("Mod Wheel", "Osc 1 Pulse Width", 0.3)],
  macros=[("Duty", [("Osc 1 Pulse Width", 0.35)]), ("Vibrato", [("LFO 1 Volume", 0.0), ("LFO 1 Rate", 0.15)])])
P(C, "Screaming Res Lead", "Saw into a near self-oscillating Steiner lowpass with drive. Push the mod wheel and it screams.",
  voice("Legato", 60), osc(1, saw=0.8, level=0.7), osc(2, saw=0.8, fine=8, level=0.4), env(1, 2, 0, 1, 200), env(2, 5, 600, 0.5, 300),
  flt(1, "SP LP", 1400, 0.7, 0.5, 0.6), lfo(1, "Sine", 5.5, delay=500, fade=600),
  delay(PINGPONG, 0.18, 0.35, 0.4, "1/8D"), reverb(PLATE, 0.14, 1.5),
  mods=[("Env 2", F1, 0.18), ("Mod Wheel", F1, 0.25), ("LFO 1", "Voice Pitch", 0.004)],
  macros=[BRIGHT(0.3), ("Scream", [(R1, 0.2), (D1, 0.3)])])
P(C, "Glide Sine Lead", "Pure sine with an always-on portamento and wide vibrato: G-funk whistles and theremin-ish lines.",
  voice("Mono", 180, always=True), osc(1, sine=0.85, level=0.75), osc(2, tri=0.5, octave=1, level=0.12),
  env(1, 20, 0, 1, 250), flt(1, "JN LP", 6000), lfo(1, "Sine", 5.8, delay=300, fade=500),
  delay(STEREO, 0.18, 0.35, 0.4, "1/4"), reverb(HALL, 0.2, 2.5),
  mods=[("LFO 1", "Voice Pitch", 0.006), ("Mod Wheel", "LFO 1 Volume", 0.5)],
  macros=[("Glide", [("Env 1 Attack", 0.2)]), ("Body", [("Osc 2 Level", 0.4)])])
P(C, "Formant Talker", "Saw through a formant filter whose vowel is swept by an envelope and the mod wheel: a vocal, talking lead.",
  voice("Legato", 60), osc(1, saw=0.8, unison=2, detune=8, level=0.75), env(1, 5, 0, 1, 200), env(2, 40, 500, 0.3, 300),
  flt(1, "Formant A", 900, 0.5, 0.2, 0.5), lfo(1, "Triangle", 0.8),
  mods=[("Env 2", F1, 0.15), ("Mod Wheel", F1, 0.25), ("LFO 1", F1, 0.04)],
  macros=[("Vowel", [(F1, 0.25)]), ("Talk", [("LFO 1 Rate", 0.3)])])
P(C, "Detuned Pulse Lead", "Two OB pulses slightly apart with slow PWM: a vintage, slightly wobbly lead for melodies that need character.",
  voice("Legato", 40), osc(1, pulse=0.8, pw=0.4, model="OB SEM", drift=0.3, level=0.6), osc(2, pulse=0.8, pw=0.3, model="OB SEM", drift=0.3, fine=12, level=0.5),
  env(1, 5, 0, 1, 220), env(2, 10, 700, 0.4, 250), flt(1, "SM LP", 2200, 0.2, 0.15, 0.5), lfo(1, "Triangle", 0.4, trigger="Free"),
  reverb(PLATE, 0.18, 1.8), mods=[("Env 2", F1, 0.15), ("LFO 1", "Osc 1 Pulse Width", 0.2), ("LFO 1", "Osc 2 Pulse Width", -0.2)],
  macros=[BRIGHT(0.3), ("Wobble", [("Osc 1 Drift", 0.4), ("Osc 2 Drift", 0.4)])])

P("Leads", "Distorted Saw Lead", "Two saws an octave apart slammed into a driven MS-20 style lowpass: aggressive, edgy rock-synth lead.",
  voice("Legato", 50), osc(1, saw=0.8, level=0.65), osc(2, saw=0.8, octave=1, fine=5, level=0.3), env(1, 2, 0, 1, 180),
  env(2, 2, 500, 0.5, 250), flt(1, "MS LP", 2000, 0.35, 0.75, 0.5), lfo(1, "Sine", 5.5, delay=450, fade=600),
  delay(PINGPONG, 0.18, 0.35, 0.4, "1/8D"), reverb(ROOM, 0.15, 1.2),
  mods=[("Env 2", F1, 0.2), ("LFO 1", "Voice Pitch", 0.004), ("Mod Wheel", F1, 0.25)],
  macros=[BRIGHT(0.25), GRIT(0.25), ("Octave", [("Osc 2 Level", 0.4)])])

# ============================================================================ PADS
C = "Pads"
P(C, "Warm Juno Strings", "Saw plus slowly width-modulated pulse through the Juno ladder, a slow filter bloom and Chorus II.",
  osc(1, saw=0.7, pulse=0.55, pw=0.5, model="Juno DCO", drift=0.18, level=0.7), sub(1, "Pulse", 0.3),
  env(1, 650, 1500, 0.88, 1800), env(2, 1100, 2600, 0.55, 2000), flt(1, "JN LP", 1500, 0.16, 0, 0.4),
  lfo(1, "Triangle", 0.55, trigger="Free"), chorus(1, 0.5), reverb(HALL, 0.26, 4.5, 6000, 22),
  mods=[("Env 2", F1, 0.16), ("LFO 1", "Osc 1 Pulse Width", 0.32), ("Mod Wheel", F1, 0.25), ("Velocity", F1, 0.06)],
  macros=[BRIGHT(0.3), ATTACK(0.3), RELEASE(0.25)])
P(C, "Glass Cathedral", "Wide 7-voice supersaw with octave and twelfth partials on top, a slowly breathing State-Machine lowpass and a vast vintage hall.",
  osc(1, saw=0.75, unison=7, detune=22, spread=1, level=0.55), osc(2, sine=0.8, octave=1, level=0.3, pan=-0.35),
  osc(3, tri=0.8, octave=1, semi=7, fine=6, level=0.16, pan=0.35), env(1, 2400, 3000, 1, 4200, ac=-0.3),
  flt(1, "SM LP", 1300, 0.32, 0, 0.3), lfo(2, "Sine", 0.07, trigger="Free"), lfo(3, "Smooth Random", 0.2, trigger="Free"),
  delay(PINGPONG, 0.18, 0.44, 0.38, "1/4D"), reverb(VHALL, 0.4, 8, 7000, 10), master=-7,
  mods=[("LFO 2", F1, 0.12), ("Mod Wheel", F1, 0.3), ("LFO 3", "Osc 3 Level", 0.12), ("Mod Wheel", R1, 0.2)],
  macros=[BRIGHT(0.3), ("Shimmer", [("Osc 2 Level", 0.3), ("Osc 3 Level", 0.25)]), ATTACK(-0.3)])
P(C, "Dark Matter Drift", "Two detuned OB-style saws through a driven 24 dB ladder, dusted with dark pink noise and swept by a slow phaser.",
  osc(1, saw=0.8, model="OB SEM", drift=0.3, level=0.6, pan=-0.25), osc(2, saw=0.8, model="OB SEM", drift=0.3, fine=9, octave=-1, level=0.5, pan=0.25),
  noise(1, "Pink", 0.07, tone=-0.5), env(1, 1300, 2000, 0.9, 3200), env(2, 2000, 3500, 0.35, 2500),
  flt(1, "MG LP 24", 520, 0.28, 0.25, 0.3), phaser(0.08, 0.8, 0.5, 0.7, 0.5, 2), reverb(HALL, 0.3, 5, 4000),
  mods=[("Env 2", F1, 0.24), ("Velocity", F1, 0.12), ("Mod Wheel", D1, 0.5)],
  macros=[BRIGHT(0.3), ("Dust", [("Noise Level", 0.25)]), GRIT(0.5)])
P(C, "Analog Dream", "Detuned saws with slow random filter drift and a long release, a soft focus nostalgic pad.",
  osc(1, saw=0.8, unison=3, detune=14, spread=0.8, drift=0.25, level=0.6), osc(2, tri=0.8, octave=1, level=0.25),
  env(1, 900, 2000, 0.9, 3000), flt(1, "JP-6 LP", 1800, 0.2, 0, 0.3), lfo(1, "Smooth Random", 0.3, trigger="Free"),
  chorus(0, 0.45), reverb(VHALL, 0.35, 5),
  mods=[("LFO 1", F1, 0.06), ("Mod Wheel", F1, 0.3)],
  macros=[BRIGHT(0.3), ("Drift", [("Osc 1 Drift", 0.5)]), RELEASE(0.25)])
P(C, "Choir of Air", "Breathy pulse and noise through a vowel formant filter that slowly morphs: a wordless synthetic choir.",
  osc(1, saw=0.6, pulse=0.5, pw=0.3, unison=3, detune=12, spread=0.8, level=0.6), noise(1, "Pink", 0.12, tone=0.3, key=0.5),
  env(1, 800, 2000, 0.9, 2500), flt(1, "Formant A", 800, 0.45, 0, 0.4), lfo(1, "Triangle", 0.12, trigger="Free"),
  chorus(1, 0.5), reverb(VHALL, 0.4, 6),
  mods=[("LFO 1", F1, 0.1), ("Mod Wheel", F1, 0.2)],
  macros=[("Vowel", [(F1, 0.25)]), ("Breath", [("Noise Level", 0.3)]), ATTACK(0.3)])
P(C, "Slow Sweep Pad", "A long filter envelope draws the sound from a dark rumble to full brightness over several seconds.",
  osc(1, saw=0.8, unison=5, detune=18, spread=1, level=0.55), sub(1, "Pulse", 0.25), env(1, 400, 3000, 0.9, 3000),
  env(2, 6000, 4000, 0.7, 3000, ac=-0.4), flt(1, "MG LP 24", 200, 0.35, 0.1, 0.3), phaser(0.1, 0.6, 0.3, 0.6, 0.35),
  reverb(HALL, 0.3, 5), mods=[("Env 2", F1, 0.45)],
  macros=[("Sweep", [("Env 2 Attack", -0.3)]), ("Reso", [(R1, 0.3)]), BRIGHT(0.25)])
P(C, "Frozen Lake", "Glassy triangles and sines with a cold, slightly detuned shimmer and a cavernous tail. Still, icy, wide.",
  osc(1, tri=0.8, sine=0.5, unison=3, detune=9, spread=1, level=0.6), osc(2, sine=0.8, octave=2, level=0.12),
  env(1, 1500, 3000, 1, 5000), flt(1, "SM LP", 4000, 0.15, 0, 0.3), lfo(1, "Sine", 0.15, trigger="Free"),
  chorus(2, 0.25), delay(PINGPONG, 0.25, 0.5, 0.3, "1/2"), reverb(VHALL, 0.45, 10, 9000),
  mods=[("LFO 1", "Osc 2 Level", 0.1)],
  macros=[("Ice", [("Osc 2 Level", 0.3)]), BRIGHT(0.2), ATTACK(-0.3)])
P(C, "Comb Shimmer", "Saws through a key-tracked positive comb filter: metallic, harmonic-rich and tuned, with a slow sweeping comb delay.",
  osc(1, saw=0.8, unison=3, detune=12, spread=0.8, level=0.5), env(1, 700, 2000, 0.9, 2500),
  flt(1, "Comb +", 800, 0.6, 0, 1.0), flt(2, "LP 12", 6000), lfo(1, "Sine", 0.1, trigger="Free"), reverb(VHALL, 0.35, 6),
  mods=[("LFO 1", F1, 0.05)], master=-8,
  macros=[("Ring", [(R1, 0.3)]), ("Tone", [("Filter 2 Cutoff", -0.3)])])
P(C, "PWM Velvet", "Twin pulses with opposite slow PWM through a smooth SEM lowpass: thick, soft, vintage polysynth velvet.",
  osc(1, pulse=0.8, pw=0.5, model="OB SEM", level=0.55, pan=-0.3), osc(2, pulse=0.8, pw=0.5, model="OB SEM", fine=7, level=0.55, pan=0.3),
  env(1, 500, 2000, 0.85, 2000), flt(1, "SM LP", 1600, 0.12, 0, 0.4), lfo(1, "Triangle", 0.35, trigger="Free"),
  lfo(2, "Triangle", 0.27, trigger="Free"), chorus(0, 0.35), reverb(HALL, 0.28, 4),
  mods=[("LFO 1", "Osc 1 Pulse Width", 0.35), ("LFO 2", "Osc 2 Pulse Width", 0.35), ("Mod Wheel", F1, 0.3)],
  macros=[BRIGHT(0.3), ("Motion", [("LFO 1 Rate", 0.25), ("LFO 2 Rate", 0.25)]), ATTACK(0.3)])
P(C, "Tape Memories", "Wobbly detuned saws with pitch drift and a warbling tape delay: a worn VHS-era pad.",
  osc(1, saw=0.8, unison=2, detune=10, drift=0.6, level=0.6), osc(2, tri=0.6, octave=1, drift=0.6, level=0.2),
  noise(1, "Pink", 0.04, tone=-0.6), env(1, 600, 2000, 0.9, 2500), flt(1, "JN LP", 2200, 0.1, 0.15, 0.3),
  lfo(1, "Smooth Random", 1.2, trigger="Free"), delay(TAPE, 0.3, 0.5, 0.35, "1/4D"), reverb(ROOM, 0.25, 1.5),
  mods=[("LFO 1", "Voice Pitch", 0.003)],
  macros=[("Wow", [("LFO 1 Volume", 0.0), ("Osc 1 Drift", 0.4)]), ("Hiss", [("Noise Level", 0.2)]), BRIGHT(0.3)])

# ============================================================================ KEYS
C = "Keys"
P(C, "Velvet EP", "Tine-style electric piano: sine body with fast-decaying octave bark and a 19th tine on their own envelopes, auto-pan, chorus and plate.",
  osc(1, sine=0.85, level=0.8), osc(2, tri=0.8, octave=1, level=0.25, env="Env 3"), osc(3, sine=0.8, octave=2, semi=7, level=0.18, env="Env 4"),
  env(1, 2, 2800, 0.22, 420, dc=0.4), env(3, 1, 380, 0.05, 200), env(4, 0.5, 120, 0, 80), flt(1, "JN LP", 5000, 0, 0, 0.5),
  chorus(0, 0.3), trem(4.5, 0.32, 1.0), reverb(PLATE, 0.17, 1.8),
  mods=[("Velocity", "Osc 2 Level", 0.45), ("Velocity", F1, 0.12), ("Velocity", "Osc 3 Level", 0.2)],
  macros=[("Bark", [("Osc 2 Level", 0.4)]), ("Tine", [("Osc 3 Level", 0.3)]), BRIGHT(0.2)])
P(C, "Analog Poly Keys", "The 80s polysynth comping sound: saw + square, plucky key-tracked lowpass, velocity on brightness, chorus.",
  osc(1, saw=0.75, pulse=0.4, pw=0.42, model="Curtis 3340", drift=0.12, level=0.7), env(1, 1, 1600, 0.35, 380),
  env(2, 0.5, 650, 0.15, 350), flt(1, "JP-8 LP 24", 900, 0.18, 0, 0.55), chorus(0, 0.45), reverb(ROOM, 0.16, 1.2),
  mods=[("Env 2", F1, 0.32), ("Velocity", F1, 0.15), ("Mod Wheel", "Env 2 Decay", 0.3)],
  macros=[BRIGHT(0.3), ("Decay", [("Env 1 Decay", 0.3), ("Env 2 Decay", 0.25)])])
P(C, "Hollow Clav", "Narrow pulse through a resonant bandpass with a fast key-tracked envelope: funky, percussive clav with phaser.",
  osc(1, pulse=0.85, pw=0.22, level=0.85), env(1, 0.5, 550, 0, 110, dc=0.5), env(2, 0.5, 140, 0, 100),
  flt(1, "JP-6 BP", 1100, 0.35, 0, 0.7, volume=1.4), phaser(0.6, 0.6, 0.3, 0.5, 0.5, 0), reverb(SPRING, 0.12, 1.0),
  mods=[("Env 2", F1, 0.28), ("Velocity", F1, 0.12), ("Mod Wheel", "Osc 1 Pulse Width", -0.15)],
  macros=[("Snap", [(F1, 0.25)]), ("Nasal", [("Osc 1 Pulse Width", -0.15)])])
P(C, "House Organ", "Classic 90s house organ: stacked sines and a pulse with a fast click and short decay. Chop chords with it.",
  osc(1, sine=0.8, pulse=0.3, pw=0.5, level=0.7), osc(2, sine=0.8, octave=1, level=0.45), osc(3, sine=0.8, octave=2, level=0.2),
  noise(1, "White", 0.08, env="Env 3"), env(1, 0.5, 450, 0.25, 120), env(3, 0.5, 15, 0, 10), flt(1, "JN LP", 5000, 0, 0.1, 0.3),
  reverb(ROOM, 0.15, 0.8), mods=[("Velocity", "Osc 3 Level", 0.2)],
  macros=[("Decay", [("Env 1 Decay", 0.3)]), ("Click", [("Noise Level", 0.3)])])
P(C, "Drawbar Organ", "Sustained sine drawbars (16', 8', 4', 2 2/3') with key click and a Leslie-like chorus I+II.",
  osc(1, sine=0.8, level=0.6), osc(2, sine=0.8, octave=1, level=0.45), osc(3, sine=0.8, octave=1, semi=7, level=0.3),
  sub(1, "Sine", 0.5), noise(1, "White", 0.06, env="Env 3", tone=0.4), env(1, 2, 0, 1, 40), env(3, 0.5, 12, 0, 10),
  flt(1, "LP 12", 7000), chorus(2, 0.6), reverb(ROOM, 0.18, 1.0),
  macros=[("Upper", [("Osc 3 Level", 0.3), ("Osc 2 Level", 0.2)]), ("Click", [("Noise Level", 0.3)]), ("Bass", [("Sub 1 Level", 0.3)])])
P(C, "Wurly Grit", "Reedy pulse/triangle electric piano with driven bark on hard hits and a tremolo. Dusty soul keys.",
  osc(1, tri=0.8, pulse=0.3, pw=0.3, level=0.75), osc(2, saw=0.5, octave=1, level=0.15, env="Env 3"),
  env(1, 1, 2000, 0.25, 300, dc=0.4), env(3, 0.5, 300, 0, 150), flt(1, "MG LP 24", 2600, 0.1, 0.35, 0.5),
  trem(5.5, 0.35, 0.3), reverb(SPRING, 0.15, 1.2),
  mods=[("Velocity", D1, 0.4), ("Velocity", "Osc 2 Level", 0.4)],
  macros=[GRIT(0.4), ("Bark", [("Osc 2 Level", 0.4)])])
P(C, "Soft Synth Piano", "Round triangle and sine with a hammer-like noise tick and natural decay. A gentle, intimate synthetic piano.",
  osc(1, tri=0.8, sine=0.5, level=0.75), osc(2, saw=0.4, octave=1, level=0.1), noise(1, "Pink", 0.06, env="Env 3", key=0.4),
  env(1, 1, 3500, 0.0, 500, dc=0.6), env(3, 0.5, 30, 0, 20), env(2, 0.5, 900, 0.2, 400), flt(1, "JN LP", 1600, 0.05, 0, 0.6),
  reverb(HALL, 0.2, 2.2), mods=[("Env 2", F1, 0.2), ("Velocity", F1, 0.2)],
  macros=[BRIGHT(0.25), ("Hammer", [("Noise Level", 0.3)]), ("Sustain", [("Env 1 Sustain", 0.4)])])
P(C, "Toy Piano", "Bright, short sine/triangle tines with an inharmonic upper partial: a tiny detuned toy piano.",
  osc(1, tri=0.8, octave=1, level=0.6), osc(2, sine=0.8, octave=2, semi=5, fine=-14, level=0.2, env="Env 3"),
  env(1, 0.5, 700, 0, 300, dc=0.5), env(3, 0.5, 150, 0, 100), flt(1, "LP 12", 8000), reverb(ROOM, 0.18, 0.9),
  mods=[("Velocity", "Osc 2 Level", 0.3)],
  macros=[("Clang", [("Osc 2 Level", 0.4)]), ("Decay", [("Env 1 Decay", 0.3)])])
P(C, "Harpsi Synth", "Bright pulse with a sharp plucked filter and an octave above: baroque-ish synthesized harpsichord.",
  osc(1, pulse=0.8, pw=0.2, level=0.6), osc(2, saw=0.8, octave=1, level=0.3), env(1, 0.5, 1200, 0, 300, dc=0.5),
  env(2, 0.5, 250, 0.1, 200), flt(1, "SM LP", 2500, 0.15, 0, 0.6), reverb(PLATE, 0.15, 1.4),
  mods=[("Env 2", F1, 0.3)], macros=[BRIGHT(0.25), ("Octave", [("Osc 2 Level", 0.3)])])
P(C, "Combo Organ", "Buzzy square/pulse combo organ with fast vibrato: 60s garage and surf.",
  osc(1, pulse=0.8, pw=0.5, level=0.55), osc(2, pulse=0.8, pw=0.25, octave=1, level=0.3), env(1, 2, 0, 1, 50),
  flt(1, "LP 24", 3500, 0.1, 0.2), lfo(1, "Sine", 6.5, trigger="Free"), reverb(SPRING, 0.2, 1.6),
  mods=[("LFO 1", "Voice Pitch", 0.003)],
  macros=[("Vibrato", [("LFO 1 Volume", 0.0)]), BRIGHT(0.3)])

# ============================================================================ PLUCKS
C = "Plucks"
P(C, "Trance Pluck", "Supersaw stab with a fast filter envelope and ping-pong delay: the uplifting trance pluck.",
  osc(1, saw=0.8, unison=7, detune=24, spread=1, level=0.55), env(1, 0.5, 400, 0, 250), env(2, 0.5, 180, 0, 150, dc=0.5),
  flt(1, "JP-8 LP 24", 400, 0.2, 0, 0.4), delay(PINGPONG, 0.28, 0.45, 0.5, "1/8D"), reverb(HALL, 0.25, 2.5),
  mods=[("Env 2", F1, 0.4), ("Velocity", F1, 0.1)], master=-7,
  macros=[BRIGHT(0.3), ("Length", [("Env 1 Decay", 0.3), ("Env 2 Decay", 0.3)])])
P(C, "Glass Pluck", "Sine and octave triangle with a bright transient and long glassy tail through plate and delay.",
  osc(1, sine=0.8, level=0.6), osc(2, tri=0.8, octave=1, level=0.3), osc(3, sine=0.8, octave=2, semi=7, level=0.15, env="Env 3"),
  env(1, 0.5, 1200, 0, 600, dc=0.5), env(3, 0.5, 80, 0, 60), flt(1, "SM LP", 6000), delay(PINGPONG, 0.22, 0.4, 0.5, "1/8D"),
  reverb(PLATE, 0.25, 2.5), macros=[("Sparkle", [("Osc 3 Level", 0.35)]), ("Length", [("Env 1 Decay", 0.3)])])
P(C, "Pizzicato", "Short string-like saw pluck with a soft attack click: synthetic pizzicato.",
  osc(1, saw=0.8, unison=2, detune=8, level=0.7), env(1, 2, 300, 0, 200), env(2, 0.5, 120, 0, 100),
  flt(1, "JN LP", 600, 0.1, 0, 0.6), reverb(HALL, 0.25, 2.0), mods=[("Env 2", F1, 0.3)],
  macros=[BRIGHT(0.3), ("Length", [("Env 1 Decay", 0.3)])])
P(C, "Kalimba", "Sine tine with a short inharmonic strike from cross-modulation: a thumb piano.",
  osc(1, saw=None), osc(2, sine=0.85, level=0.75), osc(3, sine=0.8, octave=2, semi=3, level=0), {"osc2_xmod": 0.0},
  env(1, 0.5, 900, 0, 400, dc=0.5), env(3, 0.5, 60, 0, 40), flt(1, "JN LP", 5000), reverb(ROOM, 0.2, 1.2),
  mods=[("Env 3", "Osc 2 X-Mod", 0.3), ("Velocity", "Osc 2 X-Mod", 0.1)],
  macros=[("Strike", [("Osc 2 X-Mod", 0.3)]), ("Length", [("Env 1 Decay", 0.3)])])
P(C, "Harp Pluck", "Triangle and saw blend with a smooth key-tracked envelope and a big hall: a synthetic concert harp.",
  osc(1, tri=0.8, saw=0.25, level=0.7), env(1, 1, 2000, 0, 1200, dc=0.5), env(2, 0.5, 400, 0, 300),
  flt(1, "JN LP", 900, 0.1, 0, 0.7), reverb(HALL, 0.3, 3.5), mods=[("Env 2", F1, 0.25), ("Velocity", F1, 0.1)],
  macros=[BRIGHT(0.3), ("Ring", [("Env 1 Decay", 0.3)])])
P(C, "Koto Comb", "Pulse through a resonant key-tracked comb filter: a plucked, twangy string with a woody body.",
  osc(1, pulse=0.8, pw=0.3, level=0.6), noise(1, "White", 0.15, env="Env 3"), env(1, 0.5, 1400, 0, 500, dc=0.5),
  env(3, 0.5, 20, 0, 20), flt(1, "Comb +", 600, 0.7, 0, 1.0), flt(2, "LP 12", 5000), reverb(PLATE, 0.2, 1.8), master=-8,
  macros=[("Twang", [(R1, 0.25)]), ("Tone", [("Filter 2 Cutoff", 0.3)])])
P(C, "Muted Guitar", "Very short, slightly driven pulse pluck: palm-muted guitar for funk and disco lines.",
  osc(1, pulse=0.8, pw=0.4, saw=0.4, level=0.7), env(1, 0.5, 180, 0, 60), env(2, 0.5, 90, 0, 60),
  flt(1, "MG LP 24", 700, 0.2, 0.35, 0.6), mods=[("Env 2", F1, 0.3), ("Velocity", F1, 0.15)],
  macros=[("Mute", [("Env 1 Decay", 0.3)]), GRIT(0.4)])
P(C, "Bubble Pluck", "Resonant sweep down on a sine-ish saw: liquid bubble blips for melodic house.",
  osc(1, saw=0.8, level=0.6), env(1, 0.5, 300, 0, 150), env(2, 0.5, 120, 0, 80, dc=0.6),
  flt(1, "SM LP", 300, 0.65, 0, 0.5), delay(PINGPONG, 0.22, 0.4, 0.5, "1/16D"),
  mods=[("Env 2", F1, 0.5)], macros=[("Bubble", [(R1, 0.25)]), BRIGHT(0.25)])
P(C, "Short Stab Pluck", "Detuned saw chord stab with a tight snap and room: fits chord-pumping house and garage.",
  osc(1, saw=0.8, unison=3, detune=16, spread=0.8, level=0.6), env(1, 0.5, 220, 0, 120), env(2, 0.5, 140, 0, 100),
  flt(1, "JP-6 LP", 700, 0.15, 0, 0.4), reverb(ROOM, 0.2, 1.0), mods=[("Env 2", F1, 0.35)],
  macros=[BRIGHT(0.3), ("Length", [("Env 1 Decay", 0.3)])])
P(C, "Dub Chord Pluck", "Filtered stab drowned in tape echo and spring: dub techno chords.",
  osc(1, saw=0.8, pulse=0.5, pw=0.4, unison=2, detune=10, level=0.6), env(1, 0.5, 260, 0, 200), env(2, 0.5, 160, 0, 150),
  flt(1, "JN LP", 500, 0.25, 0.1, 0.3), flt(2, "LP 24", 20000), flt(3, "JN HP", 20), delay(TAPE, 0.35, 0.6, 0.3, "1/4D"),
  reverb(SPRING, 0.25, 2.0), mods=[("Env 2", F1, 0.3), ("Mod Wheel", F1, 0.2)],
  macros=[BRIGHT(0.3), ("Thin", [("Filter 3 Cutoff", 0.3)])])

# ============================================================================ BRASS
C = "Brass"
P(C, "Poly Brass 80s", "Saw brass with the signature filter envelope swell on every chord: the 80s poly brass stab and pad.",
  osc(1, saw=0.8, unison=2, detune=10, model="OB SEM", level=0.65), osc(2, saw=0.8, fine=7, level=0.4),
  env(1, 30, 600, 0.85, 350), env(2, 60, 500, 0.5, 300), flt(1, "SM LP", 700, 0.15, 0.1, 0.4), chorus(0, 0.3), reverb(HALL, 0.2, 2.0),
  mods=[("Env 2", F1, 0.3), ("Velocity", F1, 0.12)], macros=[BRIGHT(0.3), ("Swell", [("Env 2 Attack", 0.3)])])
P(C, "Soft Horns", "Mellow, slow-blooming horn section with a hint of breath. Warm and lyrical.",
  osc(1, saw=0.8, unison=3, detune=9, spread=0.6, level=0.55), noise(1, "Pink", 0.05, env="Env 3", key=0.5),
  env(1, 120, 800, 0.85, 400), env(2, 180, 700, 0.6, 400), env(3, 40, 200, 0.1, 100),
  flt(1, "MG LP 24", 500, 0.1, 0.1, 0.5), reverb(HALL, 0.25, 2.5),
  mods=[("Env 2", F1, 0.25), ("Velocity", F1, 0.15)], macros=[BRIGHT(0.25), ("Breath", [("Noise Level", 0.2)]), ATTACK(0.25)])
P(C, "Brass Stab", "Punchy, bright saw brass hit with a fast filter blip. Short and loud for hits and accents.",
  osc(1, saw=0.8, unison=3, detune=14, spread=0.8, level=0.6), osc(2, saw=0.8, octave=-1, level=0.3),
  env(1, 5, 350, 0.3, 200), env(2, 15, 250, 0.2, 200), flt(1, "JP-8 LP 24", 900, 0.15, 0.2, 0.4), reverb(PLATE, 0.2, 1.4),
  mods=[("Env 2", F1, 0.35), ("Velocity", F1, 0.15)], macros=[BRIGHT(0.25), ("Length", [("Env 1 Decay", 0.3)])])
P(C, "Synth Trumpet", "Monophonic saw trumpet with a lip-like pitch scoop, filter bloom and delayed vibrato. Solo brass lines.",
  voice("Legato", 40), osc(1, saw=0.8, level=0.75), env(1, 25, 0, 1, 180), env(2, 40, 400, 0.6, 200), env(3, 0.5, 80, 0, 50),
  flt(1, "MG LP 24", 900, 0.15, 0.2, 0.5), lfo(1, "Sine", 5.5, delay=500, fade=600), reverb(HALL, 0.2, 2.0),
  mods=[("Env 2", F1, 0.3), ("Env 3", "Voice Pitch", -0.02), ("LFO 1", "Voice Pitch", 0.004), ("Velocity", F1, 0.15)],
  macros=[BRIGHT(0.3), ("Scoop", [("Env 3 Decay", 0.3)]), ("Vibrato", [("LFO 1 Volume", 0.0)])])
P(C, "Swell Brass", "Brass that crescendos slowly from nothing: film-score swells. Hold the chord.",
  osc(1, saw=0.8, unison=3, detune=12, spread=0.8, level=0.6), env(1, 1500, 1000, 0.9, 900, ac=-0.4), env(2, 2000, 1000, 0.7, 900),
  flt(1, "SM LP", 400, 0.15, 0.1, 0.4), reverb(HALL, 0.3, 3.5), mods=[("Env 2", F1, 0.35)],
  macros=[("Swell", [("Env 1 Attack", -0.3), ("Env 2 Attack", -0.3)]), BRIGHT(0.25)])
P(C, "OB Brass", "Two fat OB-SEM saws, a growly filter envelope and drive: the Jump-style brass synth stab.",
  osc(1, saw=0.8, model="OB SEM", level=0.6), osc(2, saw=0.8, model="OB SEM", fine=10, level=0.55), osc(3, pulse=0.8, pw=0.5, octave=-1, level=0.25),
  env(1, 8, 800, 0.8, 300), env(2, 20, 450, 0.5, 300), flt(1, "SM LP", 800, 0.2, 0.3, 0.4), chorus(0, 0.25), reverb(HALL, 0.18, 2.0),
  mods=[("Env 2", F1, 0.33), ("Velocity", F1, 0.12)], macros=[BRIGHT(0.3), GRIT(0.4)])
P(C, "Tuba Low", "Deep, round low brass with a soft blat on the attack. Bass lines in brass sections.",
  voice("Legato", 30), osc(1, saw=0.8, octave=-1, level=0.7), sub(1, "Sine", 0.4), env(1, 30, 0, 1, 200),
  env(2, 30, 300, 0.4, 200), flt(1, "MG LP 24", 250, 0.15, 0.25, 0.5), reverb(HALL, 0.15, 2.0),
  mods=[("Env 2", F1, 0.25), ("Velocity", F1, 0.12)], macros=[BRIGHT(0.25), ("Blat", [("Env 2 Decay", 0.3)])])
P(C, "Fanfare", "Bright, triumphant layered saws with octave and fifth: heroic fanfares.",
  osc(1, saw=0.8, unison=3, detune=14, spread=1, level=0.5), osc(2, saw=0.8, octave=1, level=0.25), osc(3, saw=0.8, semi=7, level=0.15),
  env(1, 15, 600, 0.8, 400), env(2, 25, 500, 0.55, 400), flt(1, "JP-8 LP 24", 1200, 0.12, 0.1, 0.3), reverb(HALL, 0.28, 3.0),
  mods=[("Env 2", F1, 0.3)], master=-7, macros=[BRIGHT(0.25), ("Fifth", [("Osc 3 Level", 0.3)])])
P(C, "Muted Brass", "Bandpassed, nasal brass like a muted trumpet section. Intimate jazz voicings.",
  osc(1, saw=0.8, unison=2, detune=8, level=0.7), env(1, 20, 500, 0.8, 250), env(2, 30, 300, 0.5, 250),
  flt(1, "SM BP", 900, 0.35, 0.1, 0.6, volume=1.5), reverb(ROOM, 0.2, 1.2),
  mods=[("Env 2", F1, 0.2)], macros=[("Mute", [(F1, -0.2)]), ("Nasal", [(R1, 0.3)])])
P(C, "Detroit Stab", "Minor-chord-ready saw/pulse stab with resonant snap and delay: techno brass stabs.",
  osc(1, saw=0.8, pulse=0.5, pw=0.3, level=0.6), env(1, 1, 300, 0.1, 200), env(2, 0.5, 200, 0.05, 150),
  flt(1, "JP-6 LP", 800, 0.4, 0.2, 0.4), delay(PINGPONG, 0.25, 0.45, 0.45, "1/8D"), reverb(HALL, 0.2, 2.0),
  mods=[("Env 2", F1, 0.35)], macros=[BRIGHT(0.3), ("Reso", [(R1, 0.25)])])

# ============================================================================ STRINGS
C = "Strings"
P(C, "String Machine", "Divide-down string ensemble: thin bright saws through chorus I+II. The classic Solina wash.",
  osc(1, saw=0.8, unison=2, detune=6, level=0.6), osc(2, saw=0.8, octave=1, level=0.3), env(1, 200, 1000, 1, 900),
  flt(1, "JN LP", 4000, 0, 0, 0.2), flt(3, "JN HP", 150), chorus(2, 0.6), reverb(HALL, 0.25, 3),
  macros=[BRIGHT(0.25), ATTACK(0.3), ("Octave", [("Osc 2 Level", 0.3)])])
P(C, "Ensemble Strings", "Full string section: wide unison saws, gentle bow attack, and a big hall.",
  osc(1, saw=0.8, unison=7, detune=16, spread=1, level=0.55), env(1, 350, 1500, 0.9, 1200), env(2, 400, 1500, 0.7, 1200),
  flt(1, "MG LP 24", 1800, 0.05, 0, 0.4), lfo(1, "Sine", 5, delay=500, fade=1000), reverb(HALL, 0.3, 3.5),
  mods=[("Env 2", F1, 0.12), ("LFO 1", "Voice Pitch", 0.002), ("Velocity", F1, 0.1)],
  macros=[BRIGHT(0.25), ATTACK(0.3), RELEASE(0.25)])
P(C, "Cello Solo", "Monophonic bowed saw with a slow bow-in, formant-ish body bandpass and vibrato. Expressive low lines.",
  voice("Legato", 60), osc(1, saw=0.8, level=0.75), noise(1, "Pink", 0.04, key=0.5), env(1, 150, 0, 1, 300),
  flt(1, "JN LP", 2500, 0.1, 0, 0.4), flt(2, "BP 12", 600, 0.2, 0, 0.6), {"filter_routing": "Parallel"},
  lfo(1, "Sine", 5.2, delay=400, fade=600), reverb(HALL, 0.25, 2.5),
  mods=[("LFO 1", "Voice Pitch", 0.004), ("Mod Wheel", "LFO 1 Volume", 0.5)],
  macros=[("Bow", [("Env 1 Attack", 0.3)]), ("Rosin", [("Noise Level", 0.2)]), BRIGHT(0.25)])
P(C, "Slow Strings", "Very slow-attack, dark strings that swell under everything. Film underscore.",
  osc(1, saw=0.8, unison=5, detune=14, spread=1, level=0.55), env(1, 1800, 2000, 1, 3000), flt(1, "MG LP 24", 1000, 0.05, 0, 0.4),
  lfo(1, "Smooth Random", 0.2, trigger="Free"), reverb(VHALL, 0.35, 5),
  mods=[("LFO 1", F1, 0.04)], macros=[BRIGHT(0.3), ATTACK(-0.3)])
P(C, "Bright Violins", "High, airy, detuned saw violins with vibrato and shimmer. Use above C4.",
  osc(1, saw=0.8, unison=5, detune=12, spread=1, level=0.55), env(1, 250, 1000, 0.9, 900), flt(1, "JP-8 LP 24", 6000, 0.1, 0, 0.2),
  flt(3, "JN HP", 400), lfo(1, "Sine", 5.8, delay=400, fade=800), reverb(HALL, 0.3, 3),
  mods=[("LFO 1", "Voice Pitch", 0.003)], macros=[BRIGHT(0.2), ("Vibrato", [("LFO 1 Volume", 0.0)])])
P(C, "Tremolo Strings", "Strings with a fast, tempo-synced volume tremolo: tense, cinematic.",
  osc(1, saw=0.8, unison=5, detune=14, spread=1, level=0.55), env(1, 150, 1000, 1, 800), flt(1, "MG LP 24", 2500, 0.05, 0, 0.3),
  lfo(1, "Triangle", 8, sync="on", division="1/16"), reverb(HALL, 0.3, 3),
  mods=[("LFO 1", "Voice Level", 0.2)], macros=[("Tremolo", [("LFO 1 Volume", 0.0)]), BRIGHT(0.25)])
P(C, "Low Strings", "Dark, heavy low string section with a weighty sub. Basses and celli in unison.",
  osc(1, saw=0.8, unison=5, detune=12, spread=0.8, level=0.55), sub(1, "Saw", 0.3), env(1, 300, 1000, 1, 1000),
  flt(1, "MG LP 24", 900, 0.05, 0.1, 0.3), reverb(HALL, 0.25, 3), macros=[BRIGHT(0.3), ("Weight", [("Sub 1 Level", 0.3)])])
P(C, "Solina Lush", "String machine with phaser: the 70s space-rock wash.",
  osc(1, saw=0.8, unison=3, detune=8, level=0.6), osc(2, saw=0.8, octave=1, level=0.25), env(1, 300, 1000, 1, 1500),
  flt(1, "JN LP", 3500, 0, 0, 0.2), chorus(2, 0.5), phaser(0.15, 0.8, 0.5, 0.6, 0.55, 1), reverb(HALL, 0.3, 4),
  macros=[BRIGHT(0.25), ATTACK(0.3)])
P(C, "Chamber Strings", "Smaller, more intimate section: fewer voices, closer room, more bow noise.",
  osc(1, saw=0.8, unison=3, detune=10, spread=0.6, level=0.6), noise(1, "Pink", 0.03, key=0.5), env(1, 180, 1000, 0.9, 700),
  flt(1, "MG LP 24", 2200, 0.05, 0, 0.4), lfo(1, "Sine", 5.4, delay=500, fade=700), reverb(ROOM, 0.25, 1.5),
  mods=[("LFO 1", "Voice Pitch", 0.003), ("Velocity", F1, 0.12)], macros=[BRIGHT(0.25), ("Rosin", [("Noise Level", 0.2)])])
P(C, "Synth Strings 80s", "PWM-based synth strings with chorus: the OB-Xa / Prophet style string pad.",
  osc(1, pulse=0.8, pw=0.5, level=0.55), osc(2, saw=0.8, fine=7, level=0.45), env(1, 250, 1000, 0.9, 1200),
  flt(1, "SM LP", 2500, 0.1, 0, 0.3), lfo(1, "Triangle", 0.5, trigger="Free"), chorus(0, 0.5), reverb(HALL, 0.25, 3),
  mods=[("LFO 1", "Osc 1 Pulse Width", 0.35)], macros=[BRIGHT(0.25), ATTACK(0.3)])

# ============================================================================ BELLS
C = "Bells"
def bell(name, desc, ratio_oct, ratio_semi, fine, xmod, decay, xenv, extra=(), mods=(), macros=None, fx=None):
    parts = [osc(1, saw=None), osc(2, sine=0.85, level=0.75), osc(3, sine=0.8, octave=ratio_oct, semi=ratio_semi, fine=fine, level=0),
             {"osc2_xmod": xmod}, env(1, 0.5, decay, 0, decay * 0.6, dc=0.6), env(3, 0.5, xenv, 0, xenv * 0.6),
             flt(1, "LP 12", 12000)]
    parts += list(extra)
    parts += fx if fx is not None else [reverb(HALL, 0.3, 3.5)]
    P(C, name, desc, *parts, mods=[("Env 3", "Osc 2 X-Mod", 0.3), ("Velocity", "Osc 2 X-Mod", 0.15)] + list(mods),
      macros=macros if macros is not None else [("Metal", [("Osc 2 X-Mod", 0.3)]), ("Decay", [("Env 1 Decay", 0.3)])])
bell("Crystal Bell", "Cross-modulated sine bell at a 3.5:1 ratio with a long ringing tail.", 1, 7, 0, 0.1, 4000, 800)
bell("Tubular Bell", "Low, clangy inharmonic orchestral chime.", 1, 2, 15, 0.2, 6000, 1500, fx=[reverb(HALL, 0.3, 4.5)])
bell("Music Box", "Tiny, bright and delicate: high ratio and a short decay. Play above C5.", 2, 0, 0, 0.05, 1500, 300,
     extra=[osc(1, tri=0.5, octave=1, level=0.15)], fx=[reverb(ROOM, 0.25, 1.4)])
bell("Gamelan", "Inharmonic metallophone with a beating detune, Javanese gong-ish ring.", 1, 4, 30, 0.25, 3500, 1200,
     extra=[osc(1, sine=0.4, fine=6, level=0.3)], fx=[reverb(HALL, 0.25, 3)])
P(C, "Ring Mod Bell", "Sine and triangle multiplied by a ring modulator for clangorous, robotic bell tones.",
  osc(1, sine=0.8, tri=0.3, level=0.7), env(1, 0.5, 2500, 0, 1500, dc=0.6), ringmod(780, 0.1, 0.5, 0, 0.6),
  reverb(HALL, 0.3, 3.5), macros=[("Decay", [("Env 1 Decay", 0.3)])])
bell("Glass Mallet", "Soft-mallet glass: a clean sine with a hint of FM bite on hard hits.", 2, 0, 0, 0.0, 1800, 200,
     fx=[delay(PINGPONG, 0.2, 0.35, 0.5, "1/8D"), reverb(PLATE, 0.25, 2.2)])
P(C, "Vibraphone", "Sine bars with a motor tremolo and soft mallet.",
  osc(1, sine=0.85, level=0.75), osc(2, sine=0.8, octave=2, level=0.1, env="Env 3"), env(1, 0.5, 3500, 0, 1200, dc=0.6),
  env(3, 0.5, 300, 0, 200), trem(5.5, 0.4, 0.5), reverb(ROOM, 0.25, 1.5), mods=[("Velocity", "Osc 2 Level", 0.3)],
  macros=[("Mallet", [("Osc 2 Level", 0.3)]), ("Decay", [("Env 1 Decay", 0.3)])])
P(C, "Marimba", "Short, woody sine bars with a quick 4th-harmonic strike.",
  osc(1, sine=0.85, level=0.8), osc(2, sine=0.8, octave=2, level=0.25, env="Env 3"), env(1, 0.5, 700, 0, 300, dc=0.6),
  env(3, 0.5, 60, 0, 40), reverb(ROOM, 0.2, 1.0), mods=[("Velocity", "Osc 2 Level", 0.3)],
  macros=[("Mallet", [("Osc 2 Level", 0.3)]), ("Decay", [("Env 1 Decay", 0.3)])])
bell("Church Bell", "Huge, slow, inharmonic bell with a minor-third hum. Long, majestic tail.", 0, 3, 20, 0.35, 8000, 3000,
     extra=[osc(1, sine=0.4, octave=-1, level=0.3)], fx=[reverb(VHALL, 0.35, 8)])
P(C, "Celesta", "Sweet, high bell-piano with an octave sparkle.",
  osc(1, sine=0.8, tri=0.3, octave=1, level=0.7), osc(2, sine=0.8, octave=3, level=0.08, env="Env 3"),
  env(1, 0.5, 1800, 0, 700, dc=0.6), env(3, 0.5, 120, 0, 80), reverb(HALL, 0.28, 2.5),
  macros=[("Sparkle", [("Osc 2 Level", 0.3)]), ("Decay", [("Env 1 Decay", 0.3)])])

# ============================================================================ ARPS
C = "Arps"
P(C, "Classic Up 16ths", "Hold a chord: a plucky saw climbs it in 16ths across two octaves.",
  arp("Up", "1/16", 2, 0.5), osc(1, saw=0.8, level=0.7), env(1, 0.5, 250, 0, 120), env(2, 0.5, 150, 0, 100),
  flt(1, "JP-8 LP 24", 700, 0.25, 0, 0.4), delay(PINGPONG, 0.2, 0.4, 0.45, "1/8D"), reverb(HALL, 0.2, 2),
  mods=[("Env 2", F1, 0.35)], macros=[BRIGHT(0.3), ("Gate", [("Env 1 Decay", 0.3)])])
P(C, "Trance Gate Arp", "Supersaw chord-mode arp with a rhythmic 16-step gate pattern and accents.",
  arp("Chord", "1/16", 1, 0.6, rests=(3, 6, 11, 14), accents=(1, 5, 9, 13)), osc(1, saw=0.8, unison=7, detune=24, spread=1, level=0.5),
  env(1, 0.5, 200, 0.2, 80), flt(1, "JP-8 LP 24", 2500, 0.15, 0, 0.3), delay(PINGPONG, 0.2, 0.35, 0.5, "1/8D"), reverb(HALL, 0.25, 2.5),
  mods=[("Velocity", F1, 0.2)], master=-7, macros=[BRIGHT(0.3)])
P(C, "Random Sparkle", "Random-order bell arp over three octaves with long ping-pong echoes. Hold a chord and let it twinkle.",
  arp("Random", "1/16", 3, 0.3), osc(1, sine=0.8, tri=0.3, octave=1, level=0.6), osc(2, sine=0.8, octave=3, level=0.08),
  env(1, 0.5, 400, 0, 300, dc=0.6), delay(PINGPONG, 0.35, 0.55, 0.5, "1/8D"), reverb(VHALL, 0.35, 5),
  macros=[("Sparkle", [("Osc 2 Level", 0.3)]), ("Decay", [("Env 1 Decay", 0.3)])])
P(C, "Octave Bass Arp", "Octave-jumping synth bass, 1/16 up over two octaves: italo and synthwave drive.",
  arp("Up", "1/16", 2, 0.45), osc(1, saw=0.8, level=0.7), sub(1, "Pulse", 0.35), env(1, 0.5, 200, 0.2, 60),
  env(2, 0.5, 120, 0, 80), flt(1, "MG LP 24", 400, 0.3, 0.2, 0.5), mods=[("Env 2", F1, 0.3)],
  macros=[BRIGHT(0.3), ("Sub", [("Sub 1 Level", 0.3)])])
P(C, "Synthwave Arp", "Up/down pulse arp in 1/16 with gated chorus and lush delay: neon nights.",
  arp("Up / Down", "1/16", 2, 0.5), osc(1, pulse=0.8, pw=0.4, level=0.6), osc(2, saw=0.8, fine=6, level=0.35),
  env(1, 0.5, 300, 0.1, 200), env(2, 0.5, 200, 0, 150), flt(1, "JP-6 LP", 1200, 0.2, 0, 0.4), chorus(0, 0.4),
  delay(PINGPONG, 0.25, 0.45, 0.5, "1/8D"), reverb(HALL, 0.22, 2.5), mods=[("Env 2", F1, 0.25)],
  macros=[BRIGHT(0.3), ("Length", [("Env 1 Decay", 0.3)])])
P(C, "Chord Stabber", "Whole chord retriggered as a syncopated stab pattern: house chord pumping.",
  arp("Chord", "1/8", 1, 0.3, steps=8, rests=(2, 5, 7)), osc(1, saw=0.8, pulse=0.4, pw=0.4, unison=3, detune=12, spread=0.8, level=0.55),
  env(1, 0.5, 250, 0, 120), env(2, 0.5, 150, 0, 100), flt(1, "JN LP", 800, 0.2, 0, 0.3), reverb(ROOM, 0.2, 1.0),
  mods=[("Env 2", F1, 0.3)], macros=[BRIGHT(0.3), ("Length", [("Env 1 Decay", 0.3)])])
P(C, "Dotted Delay Arp", "Eighth-note arp feeding a dotted-eighth delay: the classic cascading guitar-style echo pattern.",
  arp("Up", "1/8", 1, 0.4), osc(1, saw=0.6, pulse=0.5, pw=0.3, level=0.6), env(1, 0.5, 300, 0, 200), env(2, 0.5, 200, 0, 150),
  flt(1, "SM LP", 1500, 0.15, 0, 0.4), delay(STEREO, 0.35, 0.5, 0.5, "1/8D", width=0.3), reverb(HALL, 0.2, 2.5),
  mods=[("Env 2", F1, 0.25)], macros=[BRIGHT(0.3)])
P(C, "Pluck Cascade", "Diverging arp of glassy plucks with swing and three octaves.",
  arp("Diverge", "1/16", 3, 0.4, swing=0.3), osc(1, tri=0.8, sine=0.4, level=0.65), env(1, 0.5, 350, 0, 250, dc=0.5),
  flt(1, "JN LP", 5000), delay(PINGPONG, 0.25, 0.45, 0.5, "1/8D"), reverb(PLATE, 0.25, 2.2),
  macros=[("Swing", [("Env 1 Decay", 0.3)])])
P(C, "Acid Arp", "Resonant acid line generated by an up/down arp with accents. Tweak the cutoff macro live.",
  arp("Up & Down", "1/16", 2, 0.5, accents=(1, 4, 7, 11, 14)), osc(1, saw=0.8, level=0.7), env(1, 0.5, 300, 0.4, 60),
  env(2, 0.5, 180, 0, 100), flt(1, "LP 18", 350, 0.75, 0.4, 0.3), delay(TAPE, 0.15, 0.35, 0.4, "1/8D"),
  mods=[("Env 2", F1, 0.4), ("Velocity", F1, 0.15)], macros=[("Cutoff", [(F1, 0.35)]), ("Reso", [(R1, 0.2)]), GRIT(0.5)])
P(C, "Converge Arp", "Outside-in arpeggio of mellow saw pluck, triplet feel.",
  arp("Converge", "1/8 T", 2, 0.5), osc(1, saw=0.8, unison=2, detune=8, level=0.65), env(1, 0.5, 350, 0.1, 200),
  env(2, 0.5, 220, 0, 150), flt(1, "JN LP", 900, 0.15, 0, 0.4), chorus(0, 0.3), reverb(HALL, 0.25, 2.5),
  mods=[("Env 2", F1, 0.3)], macros=[BRIGHT(0.3)])

# ============================================================================ FX
C = "FX"
P(C, "Riser", "Hold a note: noise and saws sweep up in pitch and brightness over ~6 seconds. Build-ups.",
  osc(1, saw=0.8, unison=5, detune=30, spread=1, level=0.4), noise(1, "White", 0.4), env(1, 2000, 0, 1, 1500),
  env(2, 6000, 0, 1, 1500, ac=-0.5), flt(1, "SM LP", 300, 0.3, 0, 0), delay(PINGPONG, 0.25, 0.5, 0.5, "1/8"),
  reverb(HALL, 0.35, 5), mods=[("Env 2", F1, 0.6), ("Env 2", "Voice Pitch", 0.25)],
  macros=[("Time", [("Env 2 Attack", 0.3)]), ("Noise", [("Noise Level", 0.3)])])
P(C, "Downlifter", "Pitch and filter fall away over two seconds with a noise tail. Transitions and drops.",
  osc(1, saw=0.8, unison=5, detune=25, spread=1, level=0.45), noise(1, "White", 0.3), env(1, 5, 2500, 0, 1500),
  env(2, 0.5, 2500, 0, 1500), flt(1, "SM LP", 300, 0.25, 0, 0), reverb(HALL, 0.35, 5),
  mods=[("Env 2", F1, 0.5), ("Env 2", "Voice Pitch", 0.3)], macros=[("Time", [("Env 2 Decay", 0.3), ("Env 1 Decay", 0.3)])])
P(C, "Wind", "Bandpassed pink noise with a slow random gust sweep. Ambient beds.",
  osc(1, saw=None), noise(1, "Pink", 0.7), noise(2, "White", 0.2, pan=0.5), env(1, 1500, 0, 1, 2500), flt(1, "BP 12", 800, 0.5),
  lfo(1, "Smooth Random", 0.25, trigger="Free"), lfo(2, "Smooth Random", 0.4, trigger="Free"), reverb(HALL, 0.4, 5),
  mods=[("LFO 1", F1, 0.2), ("LFO 2", "Noise Pan", 0.6)], macros=[("Gust", [(F1, 0.3), ("LFO 1 Rate", 0.3)]), ("Howl", [(R1, 0.35)])])
P(C, "Laser Zap", "Fast pitch drop on a sync-ed pulse: pew pew.",
  osc(1, pulse=0.8, pw=0.3, level=0.6), env(1, 0.5, 250, 0, 100), env(2, 0.5, 200, 0, 100, dc=0.6), flt(1, "JN LP", 8000),
  delay(PINGPONG, 0.25, 0.4, 0.5, "1/16"), mods=[("Env 2", "Voice Pitch", 0.45)],
  macros=[("Zap", [("Env 2 Decay", 0.3)])])
P(C, "Sci-Fi Drone", "Detuned low saws through a slowly moving comb and disperser: deep space ambience.",
  osc(1, saw=0.8, unison=4, detune=30, spread=1, octave=-1, level=0.55), noise(1, "Pink", 0.1), env(1, 2000, 0, 1, 4000),
  flt(1, "Comb -", 200, 0.6, 0, 0.5), flt(2, "LP 24", 3000, 0.2), lfo(1, "Sine", 0.05, trigger="Free"), lfo(2, "Smooth Random", 0.1, trigger="Free"),
  phaser(0.05, 0.8, 0.5, 0.8, 0.5, 3), reverb(VHALL, 0.45, 10), master=-8,
  mods=[("LFO 1", F1, 0.15), ("LFO 2", "Filter 2 Cutoff", 0.15)],
  macros=[("Motion", [("LFO 1 Rate", 0.4)]), ("Tone", [("Filter 2 Cutoff", 0.3)])])
P(C, "Ocean Waves", "Filtered noise rising and falling with a slow LFO: surf on the shore.",
  osc(1, saw=None), noise(1, "Pink", 0.75), noise(2, "White", 0.3), env(1, 1000, 0, 1, 3000), flt(1, "LP 12", 600, 0.1),
  lfo(1, "Sine", 0.12, trigger="Free"), lfo(2, "Smooth Random", 0.3, trigger="Free"), reverb(HALL, 0.35, 4),
  mods=[("LFO 1", F1, 0.3), ("LFO 1", "Voice Level", 0.25), ("LFO 2", "Noise 2 Pan", 0.6)],
  macros=[("Tide", [("LFO 1 Rate", 0.3)]), ("Surf", [("Noise 2 Level", 0.3)])])
P(C, "Arcade Hit", "Arcade noise burst with a pitched blip: retro game impacts and coins.",
  osc(1, pulse=0.8, pw=0.5, octave=1, level=0.4), noise(1, "Arcade", 0.6, rate=12, key=1.0), env(1, 0.5, 300, 0, 100),
  env(2, 0.5, 100, 0, 50), flt(1, "LP 12", 9000), mods=[("Env 2", "Voice Pitch", 0.2)],
  macros=[("Crunch", [("Noise Rate", 0.3)]), ("Length", [("Env 1 Decay", 0.3)])])
P(C, "Alarm", "Square-wave siren with a fast pitch LFO. Rave alarms and klaxons.",
  osc(1, pulse=0.8, pw=0.5, level=0.55), env(1, 1, 0, 1, 150), flt(1, "LP 24", 5000, 0.2), lfo(1, "Triangle", 2.5, trigger="Retrigger"),
  delay(STEREO, 0.2, 0.3, 0.5, "1/8"), mods=[("LFO 1", "Voice Pitch", 0.15)],
  macros=[("Speed", [("LFO 1 Rate", 0.3)]), ("Depth", [("LFO 1 Volume", 0.0)])])
P(C, "Disperser Chirp", "Saw blips smeared through the Disperser filter: hard, metallic zappy chirps.",
  osc(1, saw=0.8, level=0.7), env(1, 0.5, 300, 0, 150), flt(1, "Disperser", 400, 0.6, 0, 0.5), reverb(PLATE, 0.2, 1.5),
  macros=[("Chirp", [(F1, 0.3)]), ("Ring", [(R1, 0.3)])])
P(C, "Thunder Rumble", "Low pink noise and a sub swell with a long random rumble. Play low notes.",
  osc(1, saw=None), sub(1, "Sine", 0.6), noise(1, "Pink", 0.8, tone=-0.6), env(1, 300, 4000, 0.3, 3000),
  flt(1, "MG LP 24", 250, 0.2, 0.4), lfo(1, "S&H", 6, trigger="Free"), lfo(2, "Smooth Random", 0.5, trigger="Free"), reverb(HALL, 0.4, 6),
  mods=[("LFO 1", F1, 0.08), ("LFO 2", "Voice Level", 0.3)],
  macros=[("Crack", [(F1, 0.35)]), ("Distance", [("Env 1 Attack", 0.3)])])

exec(open(os.path.join(os.path.dirname(os.path.abspath(__file__)), 'more.py')).read())
exec(open(os.path.join(os.path.dirname(os.path.abspath(__file__)), 'jn60.py')).read())
exec(open(os.path.join(os.path.dirname(os.path.abspath(__file__)), 'objp.py')).read())
exec(open(os.path.join(os.path.dirname(os.path.abspath(__file__)), 'cosmos.py')).read())

# ---------------------------------------------------------------- write
def fmt(v):
    if isinstance(v, float):
        s = f"{v:.4f}".rstrip("0").rstrip(".")
        return s if s not in ("", "-0") else "0"
    return str(v)

def main(root):
    import json
    gains = json.load(open(os.path.join(os.path.dirname(os.path.abspath(__file__)), 'gains.json')))
    seen = set()
    for cat, name, desc, params, macros in PATCHES:
        assert (cat, name) not in seen, name
        seen.add((cat, name))
        if f'{cat}/{name}' in gains: params['master_gain'] = gains[f'{cat}/{name}']
        lines = ['<?xml version="1.0" encoding="UTF-8"?>',
                 f'<AptumPreset name={quoteattr(name)} category={quoteattr(cat)} author="Aptum Factory" version="1">',
                 f"  <Description>{escape(desc)}</Description>"]
        for i, m in enumerate(macros):
            lines.append(f'  <Macro index="{i + 1}" name={quoteattr(m)}/>')
        for slot, pts in params.pop("_curves", []):
            lines.append(f'  <Curve slot="{slot}" points="' + ";".join(f"{x:g},{y:g}" for x, y in pts) + '"/>')
        for k, v in params.items():
            lines.append(f'  <Param id="{k}" value={quoteattr(fmt(v))}/>')
        lines.append("</AptumPreset>")
        d = os.path.join(root, cat)
        os.makedirs(d, exist_ok=True)
        with open(os.path.join(d, name + ".aptpreset"), "w") as f:
            f.write("\n".join(lines) + "\n")
    from collections import Counter
    print(Counter(c for c, *_ in PATCHES))

main(sys.argv[1])
