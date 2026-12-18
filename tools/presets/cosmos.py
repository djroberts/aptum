# Patches built around the Cosmos reverb, the Waveshaper and the VCA Compressor (exec'd by gen.py).
# Slot order: 1 chorus, 2 Waveshaper, 3 flanger, 4 VCA Compressor, 5 delay, 6 Cosmos - so the chain reads
# colour -> shape -> dynamics -> echo -> space.

def cosmos(mix=0.35, decay=8, swell=0.0, pre=0, motion=0.34, tone=20000):
    return {"fx6_type": "Cosmos", "fx6_on": "on", "fx6_mode": 0, "fx6_mix": mix, "fx6_p1": ei(decay, 1, 120),
            "fx6_p2": swell, "fx6_p3": round(math.sqrt(pre / 500), 4), "fx6_p4": motion, "fx6_p5": ei(tone, 1000, 20000)}

def shaper(points, smooth=0.0, floor_db=-54, pre_db=0, post_db=0, mix=1.0, dc=False):
    """points: transfer curve in level space (x = input level, y = output level, 0..1 = floor..0 dB)."""
    return {"_curves": [(2, points)], "fx2_type": "Waveshaper", "fx2_on": "on", "fx2_mode": 1 if dc else 0, "fx2_mix": mix,
            "fx2_p1": smooth, "fx2_p2": round((floor_db + 96) / 84, 4), "fx2_p3": round((pre_db + 24) / 48, 4),
            "fx2_p4": round((post_db + 24) / 48, 4)}

def comp(thresh_db=-20, ratio=3, attack=10, release=200, makeup_db=0, mix=1.0, rms=False):
    return {"fx4_type": "VCA Compressor", "fx4_on": "on", "fx4_mode": 1 if rms else 0, "fx4_mix": mix,
            "fx4_p1": round((thresh_db + 60) / 60, 4), "fx4_p2": ei(ratio, 1, 20), "fx4_p3": ei(attack, 0.1, 100),
            "fx4_p4": ei(release, 5, 2500), "fx4_p5": round(makeup_db / 24, 4)}

# transfer curves
SQUASH   = [(0, 0), (0.3, 0.46), (0.65, 0.84), (1, 1)]                       # lifts quiet detail: tape-style squash
GATE     = [(0, 0), (0.4, 0.04), (0.62, 0.5), (1, 1)]                        # expander: tails and noise vanish
STAIRS   = [(0, 0), (0.2, 0), (0.21, 0.25), (0.45, 0.25), (0.46, 0.55), (0.7, 0.55), (0.71, 0.85), (1, 1)]   # bit-crush levels
HOLLOW   = [(0, 0), (0.45, 0.8), (0.72, 0.35), (1, 1)]                       # loud parts fold back down: dirty, hollow
HOTEDGE  = [(0, 0), (0.55, 0.5), (0.85, 0.97), (1, 1)]                       # hard-knee push into the top
WARM     = [(0, 0), (0.5, 0.62), (0.8, 0.9), (1, 1)]                         # soft, even saturation
SPIKY    = [(0, 0), (0.5, 0.2), (0.8, 0.95), (0.9, 0.55), (1, 1)]            # peaks over-emphasised then dropped: gritty

# ============================================================================ PADS
C = "Pads"
P(C, "Event Horizon", "Wide detuned saws under a slow tide of filter, swallowed by a 40 second Cosmos cloud. Hold a chord and let it bloom.",
  osc(1, saw=0.8, unison=5, detune=16, spread=0.9, drift=0.3, level=0.5), osc(2, tri=0.8, octave=-1, level=0.3),
  env(1, 1800, 2500, 0.9, 5000), flt(1, "JP-6 LP", 1500, 0.15, 0, 0.3), lfo(1, "Smooth Random", 0.12, trigger="Free"),
  chorus(0, 0.4), cosmos(0.55, 40, 0.5, 30, 0.45, 9000), master=-8,
  mods=[("LFO 1", F1, 0.1), ("Mod Wheel", F1, 0.3)],
  macros=[BRIGHT(0.3), ("Release", [("Env 1 Release", 0.2)]), ("Drift", [("Osc 1 Drift", 0.5)])])
P(C, "Deep Field", "A hollow triangle and sine chord with a dark filter and Cosmos at 25 seconds: the cold quiet between stars.",
  osc(1, tri=0.8, sine=0.4, unison=3, detune=9, spread=0.8, level=0.55), osc(2, sine=0.8, octave=-1, level=0.4),
  env(1, 2500, 2000, 0.85, 6000), flt(1, "SM LP", 1100, 0.1, 0, 0.3), lfo(1, "Triangle", 0.07, trigger="Free"),
  cosmos(0.6, 25, 0.7, 80, 0.3, 6000), master=-6,
  mods=[("LFO 1", F1, 0.08), ("Mod Wheel", F1, 0.35)],
  macros=[BRIGHT(0.35), ("Swell", [("Env 1 Attack", 0.3)]), RELEASE(0.2)])
P(C, "Velvet Compression", "Warm PWM saws pumping gently through the VCA compressor, then a bright Cosmos wash. Tight, glossy 80s pad.",
  osc(1, saw=0.7, pulse=0.5, pw=0.4, unison=3, detune=11, spread=0.7, level=0.55), osc(2, saw=0.7, fine=7, level=0.35),
  env(1, 400, 1500, 0.85, 1800), flt(1, "JP-8 LP 24", 2200, 0.15, 0, 0.35), lfo(1, "Triangle", 0.5, trigger="Free"),
  chorus(1, 0.45), comp(-26, 4, 25, 350, 6, 1.0, True), cosmos(0.3, 6, 0.2, 15, 0.3, 14000), master=-8,
  mods=[("LFO 1", "Osc 1 Pulse Width", 0.15), ("Mod Wheel", F1, 0.3)],
  macros=[BRIGHT(0.3), ("Detune", [("Osc 1 Detune", 0.3)]), RELEASE(0.2)])
P(C, "Stairway Pad", "Saws through a stepped Waveshaper curve: the level quantising adds a lo-fi digital grain to a lush Cosmos halo.",
  osc(1, saw=0.8, unison=3, detune=12, spread=0.8, level=0.55), osc(2, pulse=0.6, pw=0.5, octave=1, level=0.2),
  env(1, 700, 1800, 0.85, 3500), flt(1, "SM LP", 2600, 0.15, 0, 0.35), lfo(1, "Smooth Random", 0.2, trigger="Free"),
  shaper(STAIRS, 0.25, -48, -3, 1, 0.55), cosmos(0.4, 10, 0.3, 20, 0.5, 8000), master=-8,
  mods=[("LFO 1", F1, 0.07), ("Mod Wheel", F1, 0.3)],
  macros=[BRIGHT(0.3), ("Crush", [("Filter 1 Drive", 0.4)]), RELEASE(0.2)])
P(C, "Breathing Cathedral", "Slow-attack organ-ish saws and sines. The compressor breathes with the swell and Cosmos widens it into a stone nave.",
  osc(1, saw=0.5, sine=0.7, unison=3, detune=7, spread=0.8, level=0.55), osc(2, sine=0.8, octave=1, level=0.3),
  env(1, 1200, 2000, 0.9, 4000), flt(1, "JN LP", 3000, 0.1, 0, 0.3),
  comp(-30, 6, 60, 800, 8, 1.0, True), cosmos(0.5, 18, 0.4, 40, 0.38, 11000), master=-8,
  mods=[("Mod Wheel", F1, 0.3)], macros=[BRIGHT(0.3), ("Swell", [("Env 1 Attack", 0.3)]), RELEASE(0.2)])

# ============================================================================ STRINGS
C = "Strings"
P(C, "Cosmic Ensemble", "An old string machine chorused and put through 12 seconds of Cosmos: the classic ensemble drifting in space.",
  osc(1, saw=0.8, unison=3, detune=10, spread=0.8, drift=0.2, level=0.55), osc(2, saw=0.7, fine=-9, octave=1, level=0.3),
  env(1, 500, 1500, 0.9, 2200), flt(1, "JP-6 LP", 3600, 0.08, 0, 0.35), chorus(2, 0.55), cosmos(0.38, 12, 0.25, 20, 0.4, 10000), master=-9,
  mods=[("Mod Wheel", F1, 0.3)], macros=[BRIGHT(0.3), ("Release", [("Env 1 Release", 0.25)])])
P(C, "Glued Section", "A big saw section tamed by 4:1 RMS compression: the bow pressure stays even, however many keys you hold.",
  osc(1, saw=0.8, unison=5, detune=13, spread=0.85, level=0.5), osc(2, saw=0.7, fine=6, level=0.3),
  env(1, 220, 1200, 0.9, 900), flt(1, "SM LP", 4200, 0.1, 0, 0.4), chorus(0, 0.35),
  comp(-24, 4, 18, 260, 5, 1.0, True), cosmos(0.18, 3.5, 0, 12, 0.3, 14000), master=-8,
  mods=[("Velocity", F1, 0.15), ("Mod Wheel", F1, 0.25)], macros=[BRIGHT(0.3), ("Bow", [("Env 1 Attack", 0.3)])])
P(C, "Frozen Orchestra", "Slow lush strings that swell out of silence. A long Cosmos swell makes every note bloom a beat after you play it.",
  osc(1, saw=0.8, unison=5, detune=14, spread=0.9, drift=0.2, level=0.5), osc(2, tri=0.7, octave=1, level=0.25),
  env(1, 1400, 1800, 0.9, 4500), flt(1, "JP-6 LP", 2400, 0.1, 0, 0.3), lfo(1, "Smooth Random", 0.15, trigger="Free"),
  chorus(0, 0.4), cosmos(0.5, 30, 0.9, 120, 0.4, 8000), master=-8,
  mods=[("LFO 1", F1, 0.06), ("Mod Wheel", F1, 0.3)], macros=[BRIGHT(0.3), ("Release", [("Env 1 Release", 0.2)])])
P(C, "Tape Squash Strings", "Strings pushed through a lifting transfer curve: quiet detail comes up, like a bright old tape machine saturating.",
  osc(1, saw=0.8, unison=3, detune=9, spread=0.75, drift=0.3, level=0.55), osc(2, saw=0.7, fine=8, level=0.3),
  env(1, 380, 1500, 0.88, 1500), flt(1, "JN LP", 3200, 0.1, 0, 0.35), chorus(1, 0.5),
  shaper(SQUASH, 0.35, -54, -2, 0, 0.7, True), cosmos(0.25, 5, 0.15, 15, 0.3, 9000), master=-9,
  mods=[("Mod Wheel", F1, 0.3)], macros=[BRIGHT(0.3), ("Squash", [("Filter 1 Drive", 0.3)])])
P(C, "Ghost Violins", "Thin high saws, a long swell and a cold Cosmos tail that follows each line like a ghost.",
  osc(1, saw=0.7, unison=3, detune=8, spread=0.7, level=0.5), osc(2, tri=0.7, octave=1, level=0.3),
  env(1, 600, 1500, 0.85, 3000), flt(1, "SM LP", 3800, 0.12, 0, 0.5), lfo(1, "Sine", 5, delay=500, fade=900),
  comp(-26, 3, 40, 500, 4, 1.0, True), cosmos(0.45, 20, 0.5, 60, 0.45, 6500), master=-8,
  mods=[("LFO 1", "Voice Pitch", 0.04), ("Mod Wheel", F1, 0.3)], macros=[BRIGHT(0.3), ("Vibrato", [("LFO 1 Volume", 0.0)])])

# ============================================================================ KEYS
C = "Keys"
P(C, "Space Rhodes", "A mellow tine electric piano with a soft tremolo, floating in an 8 second Cosmos cloud.",
  osc(1, sine=0.8, tri=0.3, level=0.55), osc(2, sine=0.7, octave=2, level=0.15), env(1, 1, 1400, 0.25, 900, dc=0.5), env(2, 0.5, 350, 0.15, 400),
  flt(1, "JN LP", 3500, 0.05, 0, 0.5), chorus(0, 0.35), cosmos(0.38, 8, 0.1, 18, 0.4, 9000), master=-7,
  mods=[("Env 2", F1, 0.2), ("Velocity", F1, 0.2), ("Velocity", "Osc 2 Level", 0.25)],
  macros=[BRIGHT(0.3), ("Bell", [("Osc 2 Level", 0.3)]), RELEASE(0.25)])
P(C, "Glue Clav", "A funky pulse clav squeezed by a fast compressor: all snap, no spikes.",
  osc(1, pulse=0.8, pw=0.3, level=0.6), osc(2, saw=0.6, octave=1, level=0.2), env(1, 0.5, 380, 0, 80, dc=0.5), env(2, 0.5, 160, 0, 80),
  flt(1, "SM BP", 1800, 0.25, 0.1, 0.6, volume=1.4),
  comp(-22, 6, 1.5, 90, 6, 1.0), cosmos(0.1, 1.5, 0, 0, 0.2), master=-7,
  mods=[("Env 2", F1, 0.4), ("Velocity", F1, 0.25)], macros=[BRIGHT(0.3), ("Pluck", [("Env 1 Decay", -0.2)])])
P(C, "Hollow Fold EP", "An FM-ish electric piano whose loud strikes fold back through the Waveshaper: bark when hit hard, glassy when soft.",
  osc(1, sine=0.8, level=0.55), osc(2, sine=0.7, octave=2, fine=3, level=0.3), env(1, 1, 1300, 0.2, 700, dc=0.5), env(2, 0.5, 280, 0, 200),
  flt(1, "LP 12", 5500), shaper(HOLLOW, 0.3, -54, -6, 3, 0.45), chorus(0, 0.3), cosmos(0.22, 4, 0, 10, 0.3, 12000), master=-8,
  mods=[("Env 2", F1, 0.2), ("Velocity", "Osc 2 Level", 0.4), ("Velocity", "Voice Level", 0.1)],
  macros=[BRIGHT(0.3), ("Bark", [("Osc 2 Level", 0.35)]), RELEASE(0.25)])
P(C, "Cathedral Organ", "A drawbar organ pad sustained into 15 seconds of Cosmos. Play slow chords.",
  osc(1, sine=0.8, saw=0.3, unison=3, detune=4, spread=0.6, level=0.5), osc(2, sine=0.8, octave=1, level=0.3), sub(1, "Sine", 0.3),
  env(1, 40, 300, 0.95, 600), flt(1, "LP 12", 6500, 0, 0, 0.3), lfo(1, "Sine", 6, delay=300, fade=700),
  comp(-24, 3, 30, 300, 3, 1.0, True), cosmos(0.45, 15, 0.1, 20, 0.35, 9000), master=-9,
  mods=[("LFO 1", "Voice Pitch", 0.02), ("Mod Wheel", F1, 0.2)], macros=[BRIGHT(0.3), ("Release", [("Env 1 Release", 0.3)])])
P(C, "Dusty Memory Piano", "A soft piano with a heavily squashed, gated curve and slow Cosmos: a half-remembered upright.",
  osc(1, tri=0.8, sine=0.4, level=0.6), osc(2, pulse=0.5, pw=0.5, octave=1, level=0.12), env(1, 1, 1600, 0.1, 900, dc=0.5), env(2, 0.5, 400, 0.1, 400),
  flt(1, "JN LP", 2800, 0.05, 0, 0.5), noise(1, "Pink", 0.05, tone=-0.5),
  shaper(WARM, 0.4, -54, -2, 0, 0.6), comp(-26, 3, 12, 350, 5, 1.0, True), cosmos(0.3, 7, 0, 25, 0.5, 7000), master=-7,
  mods=[("Env 2", F1, 0.25), ("Velocity", F1, 0.25)], macros=[BRIGHT(0.3), ("Dust", [("Noise Level", 0.25)])])

# ============================================================================ LEADS
C = "Leads"
P(C, "Nebula Lead", "A fat mono saw lead with glide, a pinch of drive and a wide Cosmos send that trails every phrase.",
  voice("Legato", 60), osc(1, saw=0.8, unison=3, detune=10, spread=0.6, level=0.55), osc(2, pulse=0.6, pw=0.4, fine=6, level=0.3),
  env(1, 8, 500, 0.8, 500), flt(1, "SM LP", 2800, 0.2, 0.2, 0.5), lfo(1, "Sine", 5.5, delay=400, fade=600),
  delay(PINGPONG, 0.2, 0.4, 0.4, "1/8D"), comp(-20, 3, 10, 200, 3), cosmos(0.3, 6, 0, 30, 0.4, 11000), master=-7,
  mods=[("LFO 1", "Voice Pitch", 0.03), ("Velocity", F1, 0.2), ("Mod Wheel", F1, 0.3)],
  macros=[BRIGHT(0.35), GRIT(0.5)])
P(C, "Spiky Solo", "A hard-edged pulse lead through a spiky curve: peaks over-emphasised, then dropped. Bitey and electric.",
  voice("Mono", 20), osc(1, pulse=0.8, pw=0.45, level=0.55), osc(2, saw=0.7, fine=-8, level=0.4),
  env(1, 3, 400, 0.85, 220), flt(1, "MG LP 24", 3200, 0.3, 0.3, 0.5), lfo(1, "Triangle", 5, delay=500, fade=600),
  shaper(SPIKY, 0.2, -54, -4, 2, 0.5), delay(STEREO, 0.18, 0.3, 0.4, "1/8"), cosmos(0.15, 3, 0, 0, 0.3), master=-7,
  mods=[("LFO 1", "Voice Pitch", 0.03), ("Velocity", F1, 0.2)], macros=[BRIGHT(0.35), GRIT(0.5)])
P(C, "Glass Whistle", "A pure sine and triangle lead with slow vibrato, long compression and a high airy Cosmos: a theremin in a canyon.",
  voice("Mono", 90), osc(1, sine=0.8, tri=0.3, level=0.65), osc(2, sine=0.6, octave=1, fine=4, level=0.15),
  env(1, 40, 300, 0.9, 500), flt(1, "LP 12", 7000), lfo(1, "Sine", 5.2, delay=600, fade=900),
  comp(-26, 4, 20, 300, 5, 1.0, True), delay(PINGPONG, 0.18, 0.4, 0.45, "1/4D"), cosmos(0.4, 9, 0.1, 40, 0.4, 14000), master=-7,
  mods=[("LFO 1", "Voice Pitch", 0.04), ("Mod Wheel", "LFO 1 Rate", 0.1)], macros=[BRIGHT(0.3), ("Vibrato", [("LFO 1 Volume", 0.0)])])
P(C, "Squashed Supersaw", "Seven saws shoved into a lifting curve and squeezed by the compressor: modern, loud, sidechain-pumped anthem.",
  osc(1, saw=0.8, unison=7, detune=24, spread=1.0, level=0.5), osc(2, saw=0.7, octave=1, fine=5, level=0.25),
  env(1, 6, 300, 0.9, 300), flt(1, "SM LP", 6500, 0.1, 0.1, 0.5),
  shaper(SQUASH, 0.3, -54, -3, 0, 0.5), comp(-18, 4, 6, 130, 5), cosmos(0.22, 4, 0, 10, 0.3, 14000), master=-9,
  mods=[("Mod Wheel", F1, 0.2)], macros=[BRIGHT(0.3), ("Detune", [("Osc 1 Detune", 0.3)])])
P(C, "Infinite Sustain Lead", "A singing saw lead with a long compressed sustain and 10 seconds of Cosmos: notes never quite die.",
  voice("Legato", 80), osc(1, saw=0.8, unison=2, detune=7, spread=0.5, level=0.55), osc(2, tri=0.7, level=0.3),
  env(1, 20, 700, 0.9, 1100), flt(1, "MG LP 24", 2400, 0.25, 0.2, 0.5), lfo(1, "Sine", 5, delay=500, fade=700),
  comp(-30, 8, 15, 600, 8, 1.0, True), cosmos(0.38, 10, 0.2, 30, 0.4, 9000), master=-8,
  mods=[("LFO 1", "Voice Pitch", 0.03), ("Velocity", F1, 0.2)], macros=[BRIGHT(0.35), ("Release", [("Env 1 Release", 0.25)])])

# ============================================================================ BASS
C = "Bass"
P(C, "Squeezed Sub", "A sine sub and a triangle, hammered by the compressor so every note lands at exactly the same weight.",
  voice("Mono", 0), osc(1, sine=0.8, tri=0.3, level=0.85), sub(1, "Sine", 0.4), env(1, 1, 500, 0.85, 90), flt(1, "JN LP", 600, 0.05, 0, 0.3),
  comp(-24, 10, 4, 120, 8, 1.0), master=-5, mods=[("Velocity", F1, 0.1)], macros=[BRIGHT(0.3), ("Sub", [("Sub 1 Level", 0.4)])])
P(C, "Hollow Fold Bass", "Two saws and a pulse sub folded back on themselves by the Waveshaper: a hollow, wooden growl.",
  voice("Mono", 20), osc(1, saw=0.8, level=0.6), osc(2, saw=0.7, fine=7, level=0.4), sub(1, "Pulse", 0.5),
  env(1, 0.5, 500, 0.75, 100), env(2, 0.5, 250, 0.1, 100, dc=0.5), flt(1, "MG LP 24", 500, 0.25, 0.3, 0.4),
  shaper(HOLLOW, 0.25, -54, -5, 2, 0.6, True), comp(-20, 4, 5, 150, 3),
  mods=[("Env 2", F1, 0.3), ("Velocity", F1, 0.15), ("Mod Wheel", D1, 0.4)], master=-6,
  macros=[BRIGHT(0.3), ("Fold", [("Filter 1 Drive", 0.4)]), GRIT(0.4)])
P(C, "Gated Warehouse", "A rolling saw bass with a strong expander curve: gaps between notes are cut dead, then dropped into a dark Cosmos room.",
  voice("Mono", 0), osc(1, saw=0.8, level=0.65), sub(1, "Sine", 0.5), env(1, 0.5, 220, 0.3, 80, dc=0.5), env(2, 0.5, 180, 0.1, 80),
  flt(1, "LP 24", 420, 0.3, 0.3, 0.4), shaper(GATE, 0.15, -48, 0, 2, 1.0), comp(-18, 5, 3, 100, 4), cosmos(0.14, 3, 0, 0, 0.3, 3500), master=-6,
  mods=[("Env 2", F1, 0.4), ("Velocity", F1, 0.15)], macros=[BRIGHT(0.3), ("Pluck", [("Env 2 Decay", -0.25)])])
P(C, "Warm Saturated Mini", "A Mini-style bass pushed through a soft saturation curve for a thick, even-harmonic low end.",
  voice("Legato", 40), osc(1, saw=0.8, model="Mini D", level=0.6), osc(2, pulse=0.6, pw=0.5, model="Mini D", fine=5, level=0.5), sub(1, "Pulse", 0.4),
  env(1, 0, 0, 1, 70), env(2, 0.5, 300, 0.2, 100, dc=0.5), flt(1, "MG LP 24", 280, 0.3, 0.35, 0.5),
  shaper(WARM, 0.5, -54, 3, -2, 0.7, True), comp(-22, 4, 8, 150, 3), mods=[("Env 2", F1, 0.35), ("Velocity", F1, 0.12)], master=-6,
  macros=[BRIGHT(0.3), GRIT(0.5), ("Sub", [("Sub 1 Level", 0.4)])])
P(C, "Dark Matter Drone", "A slow, huge Reese-style saw drone fed into a cold Cosmos tank, the low end held in check by the compressor.",
  voice("Mono", 0), osc(1, saw=0.8, level=0.55, fine=-9, pan=-0.4), osc(2, saw=0.8, level=0.55, fine=9, pan=0.4), sub(1, "Sine", 0.5),
  env(1, 600, 0, 1, 1500), flt(1, "SM LP", 380, 0.2, 0.3, 0.3), lfo(1, "Sine", 0.1, trigger="Free"),
  comp(-24, 5, 20, 300, 5, 1.0, True), cosmos(0.3, 20, 0.3, 20, 0.4, 3000), master=-7,
  mods=[("LFO 1", F1, 0.1), ("Mod Wheel", F1, 0.3)], macros=[BRIGHT(0.3), ("Detune", [("Osc 1 Fine", -0.08), ("Osc 2 Fine", 0.08)])])

# ============================================================================ PLUCKS
C = "Plucks"
P(C, "Cosmic Pluck", "A short bright pluck with a huge 12 second Cosmos tail: every note blossoms into a cloud.",
  osc(1, saw=0.7, pulse=0.4, pw=0.4, level=0.6), osc(2, tri=0.7, octave=1, level=0.2), env(1, 0.5, 380, 0, 300, dc=0.5), env(2, 0.5, 200, 0, 150),
  flt(1, "JP-8 LP 24", 1200, 0.2, 0, 0.6), chorus(0, 0.3), delay(PINGPONG, 0.2, 0.4, 0.45, "1/8D"), cosmos(0.5, 12, 0.1, 10, 0.4, 12000), master=-8,
  mods=[("Env 2", F1, 0.4), ("Velocity", F1, 0.2)], macros=[BRIGHT(0.3), ("Length", [("Env 1 Decay", 0.3)])])
P(C, "Glass Squash Pluck", "A glassy pluck crushed by a fast compressor so the transient stays tight and the tail rises up under it.",
  osc(1, tri=0.7, sine=0.4, level=0.6), osc(2, pulse=0.6, pw=0.5, octave=2, level=0.15), env(1, 0.5, 450, 0, 500, dc=0.5), env(2, 0.5, 150, 0, 100),
  flt(1, "LP 12", 5000, 0, 0, 0.6), comp(-28, 8, 1, 250, 8, 1.0), delay(STEREO, 0.15, 0.3, 0.5, "1/8"), cosmos(0.3, 5, 0, 0, 0.3, 14000), master=-8,
  mods=[("Env 2", F1, 0.25), ("Velocity", F1, 0.2)], macros=[BRIGHT(0.3), ("Length", [("Env 1 Decay", 0.3)])])
P(C, "Bit Stair Pluck", "A pulse pluck through a stair-stepped curve: pixelated dynamics, like an old sampler with too few bits.",
  osc(1, pulse=0.8, pw=0.35, level=0.6), osc(2, saw=0.6, octave=1, level=0.2), env(1, 0.5, 300, 0, 150, dc=0.5), env(2, 0.5, 160, 0, 100),
  flt(1, "SM LP", 2200, 0.2, 0.1, 0.5), shaper(STAIRS, 0.0, -48, 0, 2, 0.6), delay(PINGPONG, 0.18, 0.4, 0.4, "1/8D"), cosmos(0.2, 4, 0, 0, 0.3, 9000), master=-8,
  mods=[("Env 2", F1, 0.35), ("Velocity", F1, 0.2)], macros=[BRIGHT(0.3), ("Crush", [(D1, 0.4)])])
P(C, "Hollow Ping", "A sine-and-saw ping folded through the hollow curve for an odd, wooden mallet tone and a mid-length Cosmos shimmer.",
  osc(1, sine=0.8, level=0.55), osc(2, saw=0.5, octave=1, fine=4, level=0.2), env(1, 0.5, 350, 0, 400, dc=0.5), env(2, 0.5, 120, 0, 100),
  flt(1, "LP 12", 4500), shaper(HOLLOW, 0.3, -54, -5, 3, 0.4), cosmos(0.3, 7, 0, 10, 0.4, 11000), master=-8,
  mods=[("Env 2", F1, 0.25), ("Velocity", "Osc 2 Level", 0.3)], macros=[BRIGHT(0.3), ("Wood", [("Osc 2 Level", 0.3)])])
P(C, "Gated Spacepluck", "A tight chorused pluck, then a gate curve and a reverb: the Cosmos tail is chopped hard by the expander.",
  osc(1, saw=0.8, level=0.6), osc(2, saw=0.7, fine=8, level=0.35), env(1, 0.5, 300, 0, 600, dc=0.5), env(2, 0.5, 180, 0, 100),
  flt(1, "JP-8 LP 24", 1300, 0.2, 0, 0.6), chorus(1, 0.4), shaper(GATE, 0.1, -48, 0, 2, 1.0), cosmos(0.45, 8, 0, 0, 0.35, 12000), master=-8,
  mods=[("Env 2", F1, 0.4), ("Velocity", F1, 0.2)], macros=[BRIGHT(0.3), ("Length", [("Env 1 Decay", 0.3)])])

# ============================================================================ BELLS
C = "Bells"
P(C, "Cosmos Bell", "A glassy sine bell with a bright overtone and a huge Cosmos tail: each strike rings out for half a minute.",
  osc(1, sine=0.8, level=0.55), osc(2, sine=0.7, octave=2, fine=7, level=0.3), env(1, 0.5, 2200, 0, 2200, dc=0.5), env(2, 0.5, 400, 0, 300),
  flt(1, "LP 12", 9000), cosmos(0.5, 30, 0.1, 20, 0.45, 14000), master=-9,
  mods=[("Env 2", "Osc 2 Level", 0.2), ("Velocity", "Osc 2 Level", 0.3)], macros=[BRIGHT(0.3), ("Shimmer", [("Osc 2 Level", 0.3)]), RELEASE(0.3)])
P(C, "Frozen Chimes", "Tiny high chimes into a slow, cold, dark Cosmos: ice crystals suspended in a cave.",
  osc(1, tri=0.7, sine=0.4, octave=2, level=0.55), osc(2, sine=0.7, octave=3, fine=5, level=0.25), env(1, 0.5, 1200, 0, 1500, dc=0.5),
  flt(1, "LP 12", 12000), chorus(0, 0.25), cosmos(0.6, 50, 0.3, 40, 0.5, 7000), master=-10,
  mods=[("Velocity", "Voice Level", 0.1)], macros=[BRIGHT(0.3), RELEASE(0.3)])
P(C, "Squashed Mallet", "A marimba-like mallet through the compressor and a soft curve: round, thick and always at the same level.",
  osc(1, sine=0.8, tri=0.4, level=0.6), osc(2, sine=0.6, octave=2, level=0.2), env(1, 0.5, 450, 0, 250, dc=0.5), env(2, 0.5, 70, 0, 80),
  flt(1, "LP 12", 6000), shaper(WARM, 0.4, -54, 0, 0, 0.5), comp(-26, 6, 1.5, 200, 6, 1.0), cosmos(0.2, 3, 0, 0, 0.3, 12000), master=-8,
  mods=[("Env 2", F1, 0.2), ("Velocity", "Osc 2 Level", 0.3)], macros=[BRIGHT(0.3), ("Decay", [("Env 1 Decay", 0.3)])])
P(C, "Stair Step Music Box", "A music box through the stepped curve: the level quantises, giving a lo-fi digital shimmer in a small Cosmos room.",
  osc(1, tri=0.7, sine=0.4, octave=1, level=0.55), osc(2, sine=0.7, octave=2, level=0.2), env(1, 0.5, 700, 0, 500, dc=0.5),
  flt(1, "LP 12", 8000), shaper(STAIRS, 0.1, -48, 0, 2, 0.5), delay(PINGPONG, 0.18, 0.4, 0.45, "1/8D"), cosmos(0.3, 6, 0, 10, 0.4, 10000), master=-9,
  mods=[("Velocity", "Osc 2 Level", 0.25)], macros=[BRIGHT(0.3), ("Crush", [(D1, 0.4)])])
P(C, "Deep Space Gong", "A low shimmering gong, slow attack and a slow, endless Cosmos: slow reverberations in a vast space.",
  osc(1, tri=0.7, sine=0.4, level=0.5), osc(2, saw=0.4, fine=11, level=0.2), sub(1, "Sine", 0.3), env(1, 25, 3500, 0, 3500, dc=0.5), env(2, 0.5, 800, 0.1, 600),
  flt(1, "SM LP", 2800, 0.2, 0.1, 0.4), comp(-26, 4, 15, 500, 5, 1.0, True), cosmos(0.5, 40, 0.4, 40, 0.5, 6000), master=-9,
  mods=[("Env 2", F1, 0.3), ("Velocity", F1, 0.15)], macros=[BRIGHT(0.3), RELEASE(0.3)])

# ============================================================================ BRASS
C = "Brass"
P(C, "Cosmic Fanfare", "Big detuned saws with a fast swell, then a vast Cosmos hall: a fanfare heard across a canyon.",
  osc(1, saw=0.8, unison=3, detune=9, spread=0.6, level=0.55), osc(2, saw=0.7, fine=6, level=0.3),
  env(1, 60, 600, 0.8, 500), env(2, 40, 500, 0.5, 400), flt(1, "SM LP", 1400, 0.2, 0.15, 0.4), comp(-22, 4, 12, 250, 4, 1.0, True),
  cosmos(0.35, 10, 0.1, 25, 0.35, 11000), master=-8,
  mods=[("Env 2", F1, 0.4), ("Velocity", F1, 0.25), ("Mod Wheel", F1, 0.2)], macros=[BRIGHT(0.35), ("Bite", [("Env 2 Attack", -0.3)]), RELEASE(0.2)])
P(C, "Glue Horns", "A fat horn section glued with slow RMS compression: the unison breathes, hits land together.",
  osc(1, saw=0.8, unison=3, detune=7, spread=0.5, level=0.55), osc(2, saw=0.7, fine=-6, level=0.3),
  env(1, 30, 500, 0.85, 300), env(2, 30, 300, 0.4, 250), flt(1, "JP-8 LP 24", 1400, 0.15, 0.1, 0.4), comp(-24, 5, 15, 300, 5, 1.0, True),
  cosmos(0.2, 3.5, 0, 10, 0.3, 11000), master=-8,
  mods=[("Env 2", F1, 0.35), ("Velocity", F1, 0.2)], macros=[BRIGHT(0.35), ("Bite", [("Env 2 Attack", -0.3)])])
P(C, "Squashed Stab", "A tight pop stab through a squashing curve and a fast compressor: loud, punchy, instant.",
  osc(1, saw=0.8, unison=3, detune=9, level=0.55), osc(2, pulse=0.6, pw=0.45, fine=7, level=0.3),
  env(1, 3, 280, 0, 120), env(2, 3, 220, 0.1, 100), flt(1, "JP-8 LP 24", 1300, 0.2, 0.15, 0.5),
  shaper(SQUASH, 0.25, -54, -2, 0, 0.5), comp(-20, 6, 3, 100, 6, 1.0), cosmos(0.15, 2.2, 0, 0, 0.3, 12000), master=-8,
  mods=[("Env 2", F1, 0.4), ("Velocity", F1, 0.2)], macros=[BRIGHT(0.35), ("Length", [("Env 1 Decay", 0.3)])])
P(C, "Hollow Horn Choir", "A slow horn choir through a folding curve: the louder you play, the more hollow and nasal it gets.",
  osc(1, saw=0.8, unison=3, detune=8, spread=0.6, level=0.5), osc(2, tri=0.7, fine=5, level=0.3),
  env(1, 160, 700, 0.85, 700), env(2, 140, 500, 0.4, 400), flt(1, "SM LP", 1200, 0.2, 0.1, 0.4),
  shaper(HOLLOW, 0.35, -54, -6, 3, 0.4), cosmos(0.38, 8, 0.4, 25, 0.4, 7000), master=-8,
  mods=[("Env 2", F1, 0.3), ("Velocity", F1, 0.2), ("Mod Wheel", F1, 0.3)], macros=[BRIGHT(0.3), ("Swell", [("Env 1 Attack", 0.3)])])
P(C, "Distant Brass Swell", "A slow swell that blooms into a long Cosmos tail: brass heard from the next valley.",
  osc(1, saw=0.8, unison=3, detune=9, spread=0.7, level=0.5), osc(2, saw=0.7, fine=-6, level=0.3), env(1, 900, 800, 0.8, 2000), env(2, 800, 600, 0.5, 1000),
  flt(1, "JP-8 LP 24", 1100, 0.15, 0.1, 0.4), comp(-26, 4, 30, 400, 5, 1.0, True), cosmos(0.5, 15, 0.6, 50, 0.4, 6500), master=-8,
  mods=[("Env 2", F1, 0.4), ("Mod Wheel", F1, 0.2)], macros=[BRIGHT(0.3), ("Swell", [("Env 1 Attack", 0.3)])])

# ============================================================================ ARPS
C = "Arps"
P(C, "Cosmos Arp", "An 8th-note triangle arp, soft and wide, dissolving into a 15 second Cosmos. Hold a chord and drift.",
  arp("Up", "1/8", 2, 0.5), osc(1, tri=0.7, sine=0.3, level=0.6), osc(2, saw=0.5, octave=1, level=0.2), env(1, 1, 420, 0, 500, dc=0.5), env(2, 0.5, 200, 0, 150),
  flt(1, "JP-6 LP", 2400, 0.15, 0, 0.5), chorus(0, 0.35), delay(PINGPONG, 0.22, 0.45, 0.4, "1/8D"), cosmos(0.45, 15, 0.1, 15, 0.4, 11000), master=-8,
  mods=[("Env 2", F1, 0.3)], macros=[BRIGHT(0.3), ("Length", [("Env 1 Decay", 0.3)])])
P(C, "Glue Arp", "A punchy 16th saw arp with a fast compressor: every step lands with exactly the same weight, locked and tight.",
  arp("Up", "1/16", 2, 0.45, accents=(1, 5, 9, 13)), osc(1, saw=0.8, level=0.6), osc(2, pulse=0.6, pw=0.4, octave=1, level=0.2), env(1, 0.5, 200, 0, 100),
  env(2, 0.5, 140, 0, 80), flt(1, "SM LP", 1200, 0.25, 0.1, 0.5), comp(-22, 6, 1.5, 100, 6, 1.0), delay(PINGPONG, 0.2, 0.4, 0.45, "1/8D"),
  cosmos(0.15, 2.5, 0, 0, 0.3, 12000), master=-8, mods=[("Env 2", F1, 0.35)], macros=[BRIGHT(0.3), ("Length", [("Env 1 Decay", 0.3)])])
P(C, "Stair Step Arp", "An arp through the stair-step curve: dynamic quantising gives a crunchy, 8-bit sequence over a Cosmos room.",
  arp("Up & Down", "1/16", 2, 0.4), osc(1, pulse=0.8, pw=0.4, level=0.6), env(1, 0.5, 180, 0, 80), env(2, 0.5, 120, 0, 60),
  flt(1, "JP-8 LP 24", 1500, 0.2, 0, 0.5), shaper(STAIRS, 0.0, -48, 0, 2, 0.6), delay(STEREO, 0.18, 0.35, 0.45, "1/16"), cosmos(0.2, 3, 0, 0, 0.3, 10000),
  master=-8, mods=[("Env 2", F1, 0.35)], macros=[BRIGHT(0.3), ("Crush", [(D1, 0.4)])])
P(C, "Gated Dream Arp", "A gated 16th arp with a strong expander curve, so each note vanishes cleanly before a long Cosmos wash fills the gaps.",
  arp("Random", "1/16", 3, 0.5), osc(1, saw=0.7, pulse=0.4, pw=0.4, level=0.6), env(1, 0.5, 260, 0, 200), env(2, 0.5, 150, 0, 100),
  flt(1, "SM LP", 1800, 0.2, 0, 0.5), chorus(1, 0.3), shaper(GATE, 0.1, -48, 0, 2, 1.0), cosmos(0.5, 10, 0.1, 10, 0.4, 11000), master=-8,
  mods=[("Env 2", F1, 0.35)], macros=[BRIGHT(0.3), ("Length", [("Env 1 Decay", 0.3)])])
P(C, "Infinite Staircase", "A slow, rising pluck arp with the compressor holding a steady level and a long Cosmos tail that stacks into harmony.",
  arp("Up", "1/8", 3, 0.6), osc(1, tri=0.7, sine=0.4, level=0.6), osc(2, saw=0.5, octave=1, fine=5, level=0.2), env(1, 0.5, 500, 0, 600, dc=0.5), env(2, 0.5, 200, 0, 150),
  flt(1, "JN LP", 3000, 0.1, 0, 0.5), comp(-26, 5, 5, 300, 6, 1.0, True), delay(PINGPONG, 0.2, 0.45, 0.4, "1/8D"), cosmos(0.5, 20, 0.15, 15, 0.4, 10000),
  master=-8, mods=[("Env 2", F1, 0.3)], macros=[BRIGHT(0.3), ("Length", [("Env 1 Decay", 0.3)])])

# ============================================================================ FX
C = "FX"
P(C, "Black Hole", "A low saw swell sinking into a 100 second Cosmos with maximum swell and depth: a one-note cinematic singularity.",
  osc(1, saw=0.8, unison=5, detune=22, spread=1.0, level=0.5), sub(1, "Sine", 0.5), env(1, 2500, 3000, 0.8, 8000), flt(1, "SM LP", 500, 0.2, 0.2, 0.3),
  lfo(1, "Smooth Random", 0.1, trigger="Free"), cosmos(0.75, 100, 1.0, 200, 0.7, 3500), master=-8,
  mods=[("LFO 1", F1, 0.2), ("Mod Wheel", F1, 0.4)], macros=[BRIGHT(0.4), ("Swell", [("Env 1 Attack", 0.3)]), RELEASE(0.2)])
P(C, "Crushed Machine Room", "Harsh noise and a saw through a stair and spiky curve, clamped by a fast compressor: a factory heard through a wall.",
  osc(1, saw=0.7, level=0.4), noise(1, "White", 0.35), env(1, 5, 600, 0.3, 300), flt(1, "BP 12", 1400, 0.45, 0.3, 0.5), lfo(1, "S&H", 8, trigger="Free"),
  shaper(SPIKY, 0.1, -54, 0, 2, 1.0), comp(-20, 12, 1, 80, 6, 1.0), cosmos(0.3, 4, 0, 0, 0.5, 6000), master=-8,
  mods=[("LFO 1", F1, 0.2)], macros=[("Machine", [(F1, 0.4)]), ("Grit", [(D1, 0.5)])])
P(C, "Pitch Black Pad", "A low sine drone chord, endless Cosmos and nothing else: absolute dark ambient.",
  osc(1, sine=0.8, tri=0.3, unison=3, detune=6, spread=0.8, level=0.5), sub(1, "Sine", 0.4), env(1, 3000, 3000, 0.9, 10000), flt(1, "SM LP", 700, 0.05, 0, 0.3),
  cosmos(0.7, 60, 0.9, 100, 0.5, 4000), master=-7, mods=[("Mod Wheel", F1, 0.4)], macros=[BRIGHT(0.4), ("Swell", [("Env 1 Attack", 0.3)])])
P(C, "Time Stretch Whoosh", "A noise whoosh with a rising filter and a swelling Cosmos wash: instant transition fuel.",
  osc(1, saw=None), noise(1, "Pink", 0.7), noise(2, "White", 0.2), env(1, 2500, 0, 1, 2500), env(2, 3000, 500, 0.3, 2000),
  flt(1, "BP 12", 400, 0.3, 0.1), comp(-26, 4, 30, 500, 6, 1.0, True), cosmos(0.55, 15, 0.7, 30, 0.5, 9000), master=-8,
  mods=[("Env 2", F1, 0.7)], macros=[("Rise", [("Env 2 Attack", 0.3)]), ("Air", [("Noise 2 Level", 0.3)])])
P(C, "Hollow Whale", "Two slow sines folded through the hollow curve, sliding under a long Cosmos: a distant whale song in the deep.",
  osc(1, sine=0.8, tri=0.3, level=0.5), osc(2, sine=0.8, octave=1, fine=14, level=0.3), env(1, 500, 1500, 0.8, 3000), flt(1, "LP 12", 3500),
  lfo(1, "Smooth Random", 0.2, trigger="Free"), shaper(HOLLOW, 0.4, -54, -4, 2, 0.6), cosmos(0.55, 30, 0.4, 60, 0.7, 5500), master=-8,
  mods=[("LFO 1", "Voice Pitch", 0.06), ("LFO 1", F1, 0.1)], macros=[("Song", [("LFO 1 Rate", 0.3)]), BRIGHT(0.3)])

# ============================================================================ DIGI BASSES (Disperser)
def disperser(intensity=0.93, feedback=0.0, poles=65, mix=1.0):
    """Slot 3 Disperser: the all-pass cascade smears the low harmonics into a hard, metallic chirp."""
    return {"fx3_type": "Disperser", "fx3_on": "on", "fx3_mode": 0, "fx3_mix": mix, "fx3_p1": intensity,
            "fx3_p2": round(feedback / 0.9, 4), "fx3_p3": round((poles - 2) / 98, 4)}

C = "Bass"
P(C, "Digi Zap Bass", "A short saw bass through a full-depth Disperser: every note starts with a metallic laser chirp, then settles into the sub.",
  voice("Mono", 0), osc(1, saw=0.8, level=0.6), sub(1, "Sine", 0.55), env(1, 0.5, 420, 0.7, 90), flt(1, "LP 24", 900, 0.2, 0.1, 0.4),
  disperser(0.93, 0.0, 70, 0.8), comp(-20, 4, 4, 120, 4), master=-6,
  mods=[("Velocity", F1, 0.15), ("Mod Wheel", "Filter 1 Cutoff", 0.3)], macros=[BRIGHT(0.3), ("Sub", [("Sub 1 Level", 0.4)])])
P(C, "Digi Pluck Bass", "A tight pulse pluck smeared by 40 all-pass stages: a hard, glassy digital snap with a clean low end.",
  voice("Mono", 0), osc(1, pulse=0.8, pw=0.4, level=0.6), sub(1, "Sine", 0.5), env(1, 0.5, 260, 0, 90, dc=0.5), env(2, 0.5, 160, 0, 80),
  flt(1, "SM LP", 700, 0.25, 0.15, 0.5), disperser(0.8, 0.15, 40, 0.7), comp(-20, 5, 2, 100, 4), master=-6,
  mods=[("Env 2", F1, 0.35), ("Velocity", F1, 0.2)], macros=[BRIGHT(0.3), ("Chirp", [("Filter 1 Cutoff", 0.2)])])
P(C, "Resonant Digi Growl", "A Reese-style saw pair with feedback in the Disperser: the smear rings like a metal pipe and the wobble tunes it.",
  voice("Mono", 0), osc(1, saw=0.8, level=0.55, fine=-10, pan=-0.4), osc(2, saw=0.8, level=0.55, fine=10, pan=0.4), sub(1, "Sine", 0.5),
  env(1, 0.5, 0, 1, 90), flt(1, "SM LP", 600, 0.2, 0.4, 0.4), lfo(1, "Sine", 0.5, trigger="Free"),
  disperser(0.85, 0.45, 55, 0.7), comp(-22, 5, 8, 160, 4, 1.0, True), master=-7,
  mods=[("LFO 1", F1, 0.12), ("Mod Wheel", F1, 0.3)], macros=[BRIGHT(0.3), ("Wobble", [("LFO 1 Rate", 0.3)]), GRIT(0.4)])
P(C, "Sine Digi Sub", "A clean sine sub with a trace of Disperser: the attack chirps like a digital kick, the body stays pure.",
  voice("Mono", 0), osc(1, sine=0.85, level=0.85), sub(1, "Sine", 0.4), env(1, 0.5, 400, 0.85, 90), flt(1, "JN LP", 500, 0.05, 0, 0.3),
  disperser(0.95, 0.0, 85, 0.45), comp(-24, 8, 3, 120, 6), master=-5,
  mods=[("Velocity", F1, 0.1)], macros=[("Chirp", [("Filter 1 Cutoff", 0.3)]), ("Sub", [("Sub 1 Level", 0.4)])])
P(C, "Metal Dub Digi", "A deep dub-style saw bass at 100 poles and heavy feedback: a robotic, ringing swoop under a short Cosmos room.",
  voice("Mono", 40), osc(1, saw=0.8, level=0.6), osc(2, pulse=0.6, pw=0.5, fine=5, level=0.4), sub(1, "Pulse", 0.4),
  env(1, 0.5, 600, 0.8, 120), env(2, 0.5, 300, 0.1, 150, dc=0.5), flt(1, "MG LP 24", 450, 0.3, 0.3, 0.4),
  disperser(0.7, 0.6, 100, 0.65), comp(-22, 5, 6, 150, 4), cosmos(0.12, 3, 0, 0, 0.3, 4000), master=-7,
  mods=[("Env 2", F1, 0.35), ("Velocity", F1, 0.12)], macros=[BRIGHT(0.3), ("Ring", [("Filter 1 Drive", 0.4)]), GRIT(0.4)])
