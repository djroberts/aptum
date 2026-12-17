# Second batch of factory patches (exec'd by gen.py, shares its helpers and globals).

# ============================================================================ BASS
C = "Bass"
P(C, "Moog Sub", "The big Moog sub: saw and square into a heavy 24 dB ladder with a gentle envelope. Fat and round.",
  voice("Mono", 20), osc(1, saw=0.8, pulse=0.5, pw=0.5, level=0.65), sub(1, "Sine", 0.5), env(1, 0, 0, 1, 100), env(2, 0.5, 350, 0.4, 150),
  flt(1, "MG LP 24", 240, 0.25, 0.2, 0.5), mods=[("Env 2", F1, 0.25), ("Velocity", F1, 0.1)],
  macros=[BRIGHT(0.3), ("Reso", [(R1, 0.25)]), ("Sub", [("Sub 1 Level", 0.3)])])
P(C, "FM Punch Bass", "Cross-modulated sines with a fast-falling index: a punchy, slightly metallic FM bass.",
  voice("Mono", 0), osc(1, saw=None), osc(2, sine=0.85, level=0.85), osc(3, sine=0.8, octave=1, level=0), {"osc2_xmod": 0.2},
  env(1, 0, 450, 0.5, 100), env(3, 0.5, 120, 0.1, 80), flt(1, "JN LP", 3500),
  mods=[("Env 3", "Osc 2 X-Mod", 0.4), ("Velocity", "Osc 2 X-Mod", 0.15)],
  macros=[("FM", [("Osc 2 X-Mod", 0.3)]), ("Punch", [("Env 3 Decay", 0.3)])])
P(C, "Rolling Techno Bass", "Tight, short saw bass with a resonant filter pluck: the one-note rolling groove.",
  voice("Mono", 0), osc(1, saw=0.8, level=0.7), sub(1, "Sine", 0.4), env(1, 0, 180, 0.0, 50), env(2, 0.5, 140, 0, 80),
  flt(1, "LP 24", 280, 0.45, 0.25, 0.5), mods=[("Env 2", F1, 0.3), ("Velocity", F1, 0.1)],
  macros=[("Cutoff", [(F1, 0.3)]), ("Reso", [(R1, 0.25)]), ("Length", [("Env 1 Decay", 0.3)])])
P(C, "Talking Bass", "Pulse bass through a vowel formant filter swept by a tempo-synced LFO: a bass that speaks.",
  voice("Mono", 10), osc(1, saw=0.8, level=0.7), sub(1, "Sine", 0.35, out="Direct Out"), env(1, 0, 0, 1, 80),
  flt(1, "Formant I", 700, 0.5, 0.2, 0.4), lfo(1, "Triangle", 2, sync="on", division="1/4"),
  mods=[("LFO 1", F1, 0.12), ("Mod Wheel", F1, 0.25)], macros=[("Vowel", [(F1, 0.3)]), ("Talk", [("LFO 1 Volume", 0.0)])])
P(C, "Wobble Dub", "Tempo-synced LFO on the filter of a saw and square pair: the 1/8 note dubstep wobble. Mod wheel deepens it.",
  voice("Mono", 0), osc(1, saw=0.8, level=0.6), osc(2, pulse=0.8, pw=0.5, octave=-1, level=0.5), sub(1, "Sine", 0.4), env(1, 0, 0, 1, 80),
  flt(1, "MG LP 24", 500, 0.45, 0.45, 0.3), lfo(1, "Triangle", 2, sync="on", division="1/8", volume=0.5),
  mods=[("LFO 1", F1, 0.35), ("Mod Wheel", "LFO 1 Volume", 0.5)],
  macros=[("Depth", [("LFO 1 Volume", 0.5)]), ("Speed", [("LFO 1 Rate", 0.3)]), GRIT(0.4), BRIGHT(0.25)])
P(C, "Fat Unison Bass", "Five detuned saws an octave down, lowpassed hard: a thick, wide bass that sits in the mix.",
  voice("Mono", 15), osc(1, saw=0.8, unison=5, detune=14, spread=0.6, octave=-1, level=0.65), sub(1, "Sine", 0.4, out="Direct Out"),
  env(1, 0, 400, 0.7, 80), env(2, 0.5, 250, 0.2, 100), flt(1, "MG LP 24", 450, 0.15, 0.2, 0.5),
  mods=[("Env 2", F1, 0.25), ("Velocity", F1, 0.1)], macros=[BRIGHT(0.3), ("Detune", [("Osc 1 Detune", 0.3)]), ("Sub", [("Sub 1 Level", 0.3)])])
P(C, "808 Sub Boom", "Sine with a falling pitch envelope and long decay: the 808 kick-bass. Play low notes.",
  voice("Mono", 0), osc(1, sine=0.9, level=0.85), env(1, 0, 1800, 0, 250, dc=0.4), env(2, 0.5, 90, 0, 60, dc=0.5),
  flt(1, "JN LP", 600), mods=[("Env 2", "Voice Pitch", 0.1), ("Velocity", "Voice Pitch", 0.01)],
  macros=[("Boom", [("Env 1 Decay", 0.3)]), ("Click", [("Env 2 Decay", 0.3)])])
P(C, "Growl Dist Comb", "Detuned saws into a distorted comb filter: metallic, snarling mid bass.",
  voice("Mono", 0), osc(1, saw=0.8, level=0.6, fine=-9), osc(2, saw=0.8, level=0.6, fine=9), sub(1, "Sine", 0.4, out="Direct Out"), env(1, 0, 0, 1, 90),
  flt(1, "Dist Comb", 220, 0.45, 0.5, 1.0), lfo(1, "Sine", 0.3, trigger="Free"),
  mods=[("LFO 1", F1, 0.05), ("Mod Wheel", R1, 0.3)], macros=[("Tune", [(F1, 0.2)]), GRIT(0.4), ("Ring", [(R1, 0.3)])])
P(C, "Soft Tri Bass", "A mellow triangle bass with a little pluck: warm, simple and unobtrusive.",
  osc(1, tri=0.9, level=0.85), sub(1, "Sine", 0.3), env(1, 2, 700, 0.5, 120), env(2, 0.5, 200, 0, 100), flt(1, "JN LP", 800, 0, 0, 0.4),
  mods=[("Env 2", F1, 0.2), ("Velocity", F1, 0.1)], macros=[BRIGHT(0.25), ("Decay", [("Env 1 Decay", 0.3)])])
P(C, "Electro Zap Bass", "Pulse bass with a quick downward pitch zap on each note: electro and breakbeat bass stabs.",
  voice("Mono", 0), osc(1, pulse=0.85, pw=0.4, level=0.7), sub(1, "Pulse", 0.35), env(1, 0, 350, 0.1, 60), env(2, 0.5, 70, 0, 50),
  flt(1, "JP-6 LP", 700, 0.3, 0.2, 0.5), mods=[("Env 2", "Voice Pitch", 0.12), ("Env 2", F1, 0.2)],
  macros=[("Zap", [("Env 2 Decay", 0.3)]), BRIGHT(0.25)])

# ============================================================================ LEADS
C = "Leads"
P(C, "Mono Moog Lead", "Fat, three-saw Moog-style lead: legato glide, filter envelope that opens on each note.",
  voice("Legato", 55), osc(1, saw=0.8, level=0.6), osc(2, saw=0.8, fine=7, level=0.5), osc(3, saw=0.8, octave=-1, fine=-5, level=0.4),
  env(1, 3, 0, 1, 180), env(2, 8, 600, 0.55, 250), flt(1, "MG LP 24", 1100, 0.3, 0.25, 0.5), lfo(1, "Sine", 5.2, delay=450, fade=500),
  delay(PINGPONG, 0.15, 0.35, 0.4, "1/8D"), mods=[("Env 2", F1, 0.22), ("LFO 1", "Voice Pitch", 0.004), ("Mod Wheel", F1, 0.2)],
  macros=[BRIGHT(0.3), ("Glide", [("Env 2 Attack", 0.3)]), GRIT(0.3)])
P(C, "Trance Gate Lead", "Supersaw lead chopped by a tempo-synced tremolo gate: the classic trance gate rhythm.",
  osc(1, saw=0.8, unison=7, detune=26, spread=1, level=0.55), env(1, 3, 0, 1, 250), flt(1, "JP-8 LP 24", 6000, 0.1, 0, 0.2),
  trem(10, 1.0, 0.0, "1/16", wave=2), delay(PINGPONG, 0.2, 0.4, 0.5, "1/8D"), reverb(HALL, 0.22, 2.5), master=-8,
  macros=[BRIGHT(0.2), ("Gate", [("Env 1 Release", 0.3)])])
P(C, "Vocal Formant Lead", "Saw through an 'oo' formant with a slow filter bloom and vibrato: a human-ish lead.",
  voice("Legato", 60), osc(1, saw=0.8, level=0.7), noise(1, "Pink", 0.04, key=0.5), env(1, 25, 0, 1, 250), env(2, 120, 600, 0.6, 300),
  flt(1, "Formant U", 800, 0.4, 0.1, 0.5), lfo(1, "Sine", 5.5, delay=350, fade=600), reverb(HALL, 0.22, 2.2),
  mods=[("Env 2", F1, 0.15), ("LFO 1", "Voice Pitch", 0.003), ("Mod Wheel", F1, 0.2)],
  macros=[("Vowel", [(F1, 0.25)]), ("Breath", [("Noise Level", 0.25)]), ("Vibrato", [("LFO 1 Volume", 0.0)])])
P(C, "Octave Saw Lead", "Saw lead doubled an octave up with a touch of detune: simple, bright and cutting.",
  voice("Mono", 25), osc(1, saw=0.8, level=0.6), osc(2, saw=0.8, octave=1, fine=6, level=0.35), env(1, 2, 0, 1, 150), env(2, 5, 400, 0.6, 200),
  flt(1, "JP-8 LP 24", 3500, 0.2, 0.15, 0.5), delay(STEREO, 0.15, 0.3, 0.4, "1/8"),
  mods=[("Env 2", F1, 0.15), ("Velocity", F1, 0.12)], macros=[BRIGHT(0.25), ("Octave", [("Osc 2 Level", 0.4)])])
P(C, "Ring Mod Lead", "Sine lead through a ring modulator for a hollow, bell-like robotic lead. Mod wheel adds clang.",
  voice("Legato", 30), osc(1, sine=0.8, tri=0.3, level=0.75), env(1, 3, 0, 1, 200), flt(1, "JN LP", 6000), ringmod(500, 0.0, 0.5, 0.0, 0.35),
  delay(PINGPONG, 0.18, 0.35, 0.45, "1/8D"), reverb(PLATE, 0.18, 1.6), mods=[("Mod Wheel", F1, 0.2)],
  macros=[("Bell", [("Osc 1 Tri Level", 0.4)]), BRIGHT(0.2)])
P(C, "Soft Triangle Lead", "A gentle, rounded triangle lead with a hint of sine and slow vibrato: flute-like and intimate.",
  voice("Legato", 40), osc(1, tri=0.9, sine=0.3, level=0.8), env(1, 25, 0, 1, 250), flt(1, "JN LP", 4000, 0.05, 0, 0.5),
  lfo(1, "Sine", 5, delay=400, fade=700), delay(STEREO, 0.18, 0.35, 0.4, "1/4"), reverb(HALL, 0.25, 3),
  mods=[("LFO 1", "Voice Pitch", 0.003), ("Velocity", F1, 0.1)], macros=[BRIGHT(0.25), ("Vibrato", [("LFO 1 Volume", 0.0)])])
P(C, "Sync Sweep Lead", "Hard sync with an LFO instead of an envelope: a slowly swirling, screaming sync lead.",
  voice("Legato", 50), osc(1, saw=0.8, octave=-1, level=0.3), osc(2, saw=0.8, level=0.7), osc(3, sine=0.8, level=0), {"osc2_sync": "on"},
  env(1, 3, 0, 1, 200), flt(1, "JN LP", 5500, 0.1, 0, 0.3), lfo(1, "Triangle", 0.8, trigger="Free"),
  delay(PINGPONG, 0.2, 0.35, 0.45, "1/8D"), reverb(PLATE, 0.15, 1.5),
  mods=[("LFO 1", "Osc 2 Pitch Sweep", 0.2), ("Mod Wheel", "Osc 2 Pitch Sweep", 0.15)],
  macros=[("Sweep", [("Osc 2 Pitch Sweep", 0.25)]), ("Speed", [("LFO 1 Rate", 0.3)])])
P(C, "Wide Uni Lead", "Five-voice unison saw lead with generous stereo and a soft attack. Great for slow melodies.",
  voice("Legato", 35), osc(1, saw=0.8, unison=5, detune=16, spread=1, level=0.55), env(1, 12, 0, 1, 300), flt(1, "SM LP", 4500, 0.15, 0, 0.4),
  delay(PINGPONG, 0.2, 0.4, 0.45, "1/8D"), reverb(HALL, 0.22, 2.5), mods=[("Velocity", F1, 0.1)],
  macros=[BRIGHT(0.25), ("Detune", [("Osc 1 Detune", 0.3)]), ("Space", [("Osc 1 Spread", 0.2)])])
P(C, "Portamento Pulse Lead", "Narrow pulse with long portamento and PWM: a classic squelchy 70s mono solo.",
  voice("Mono", 150, always=True), osc(1, pulse=0.85, pw=0.3, level=0.7), env(1, 4, 0, 1, 220), env(2, 20, 500, 0.5, 250),
  flt(1, "MG LP 24", 1800, 0.25, 0.2, 0.5), lfo(1, "Triangle", 0.6, trigger="Free"),
  mods=[("Env 2", F1, 0.2), ("LFO 1", "Osc 1 Pulse Width", 0.2), ("Mod Wheel", F1, 0.2)],
  macros=[BRIGHT(0.3), ("PWM", [("Osc 1 Pulse Width", 0.25)])])
P(C, "Dream Lead", "A soaring, reverb-drenched lead with long echoes. Slow notes, long phrases.",
  voice("Legato", 60), osc(1, saw=0.7, tri=0.4, unison=3, detune=10, spread=0.8, level=0.55), env(1, 40, 0, 1, 600), flt(1, "SM LP", 3500, 0.1, 0, 0.4),
  lfo(1, "Sine", 5, delay=500, fade=800), delay(PINGPONG, 0.3, 0.55, 0.4, "1/4D"), reverb(VHALL, 0.4, 6),
  mods=[("LFO 1", "Voice Pitch", 0.003)], macros=[BRIGHT(0.25), ("Space", [("Env 1 Release", 0.3)])])

# ============================================================================ PADS
C = "Pads"
P(C, "Aurora", "Shimmering, slowly shifting wide pad with a high airy sparkle and a long hall. Northern lights.",
  osc(1, saw=0.7, unison=5, detune=18, spread=1, level=0.5), osc(2, tri=0.8, octave=1, level=0.2), osc(3, sine=0.8, octave=2, semi=7, level=0.08),
  env(1, 2200, 2000, 1, 4500), flt(1, "SM LP", 2200, 0.2, 0, 0.4), lfo(1, "Smooth Random", 0.15, trigger="Free"), lfo(2, "Sine", 0.08, trigger="Free"),
  chorus(2, 0.3), reverb(VHALL, 0.4, 8, 9000),
  mods=[("LFO 1", F1, 0.1), ("LFO 2", "Osc 3 Level", 0.15)], macros=[BRIGHT(0.25), ("Shimmer", [("Osc 3 Level", 0.3), ("Osc 2 Level", 0.2)]), ATTACK(-0.3)])
P(C, "Warm Blanket", "A soft, low-passed saw/pulse pad with slow attack: a cozy blanket of sound.",
  osc(1, saw=0.6, pulse=0.4, pw=0.5, model="Juno DCO", unison=2, detune=8, level=0.6), sub(1, "Pulse", 0.2), env(1, 900, 1500, 0.9, 2200),
  flt(1, "JN LP", 1000, 0.1, 0, 0.3), chorus(1, 0.5), reverb(HALL, 0.25, 3.5), mods=[("Mod Wheel", F1, 0.3)],
  macros=[BRIGHT(0.3), ATTACK(0.3), RELEASE(0.25)])
P(C, "Dusty Cassette Pad", "Pitch-wobbly, hissy detuned saws through tape delay. Slightly broken, lo-fi memories.",
  osc(1, saw=0.7, unison=2, detune=12, drift=0.7, level=0.55), noise(1, "Pink", 0.06, tone=-0.4), env(1, 700, 1500, 0.9, 2500),
  flt(1, "JN LP", 1800, 0.1, 0.15, 0.3), lfo(1, "Smooth Random", 0.9, trigger="Free"), delay(TAPE, 0.28, 0.5, 0.3, "1/4D"), reverb(ROOM, 0.25, 1.6),
  mods=[("LFO 1", "Voice Pitch", 0.003)], macros=[("Wobble", [("Osc 1 Drift", 0.3)]), ("Hiss", [("Noise Level", 0.2)]), BRIGHT(0.3)])
P(C, "Crystal Palace", "Sparkling saw/triangle blend that evolves through a slow comb: bright and icy.",
  osc(1, saw=0.5, tri=0.5, unison=3, detune=10, spread=1, level=0.5), osc(2, sine=0.8, octave=2, level=0.1), env(1, 1500, 2000, 1, 4000),
  flt(1, "SM LP", 5000, 0.15, 0, 0.3), flt(2, "Comb +", 3000, 0.3, 0, 1.0), lfo(1, "Sine", 0.1, trigger="Free"), reverb(VHALL, 0.4, 7, 10000), master=-8,
  mods=[("LFO 1", "Filter 2 Cutoff", 0.08)], macros=[("Ice", [("Filter 2 Cutoff", 0.2)]), BRIGHT(0.2), ATTACK(-0.3)])
P(C, "Evolving Texture", "Random sample-and-hold movement on filter and pan keeps this pad constantly changing. Hold long chords.",
  osc(1, saw=0.7, unison=4, detune=18, spread=1, level=0.5), osc(2, pulse=0.6, pw=0.4, octave=-1, level=0.3), env(1, 1200, 2000, 1, 3500),
  flt(1, "MG LP 24", 1200, 0.3, 0.1, 0.3), lfo(1, "S&H", 0.4, trigger="Free", smooth=0.8), lfo(2, "Smooth Random", 0.15, trigger="Free"),
  phaser(0.12, 0.7, 0.4, 0.7, 0.4, 2), reverb(VHALL, 0.35, 5),
  mods=[("LFO 1", F1, 0.12), ("LFO 2", "Osc 2 Pulse Width", 0.25), ("LFO 2", "Osc 1 Spread", 0.2)],
  macros=[("Change", [("LFO 1 Rate", 0.35)]), BRIGHT(0.25), ("Depth", [("LFO 1 Volume", 0.0)])])
P(C, "Phase Pad", "A classic phaser-swept string-ish pad: slow, swirling and nostalgic.",
  osc(1, saw=0.8, unison=3, detune=10, level=0.55), osc(2, pulse=0.5, pw=0.5, fine=7, level=0.3), env(1, 600, 1500, 0.9, 1800),
  flt(1, "JN LP", 2400, 0.1, 0, 0.3), phaser(0.18, 0.85, 0.55, 0.6, 0.55, 2), reverb(HALL, 0.22, 3),
  macros=[BRIGHT(0.25), ("Swirl", [("Osc 2 Level", 0.3)]), ATTACK(0.3)])
P(C, "Night Drive Pad", "Warm, detuned analog pad with a slow filter pulse and a dotted delay: neon-lit highways.",
  osc(1, saw=0.8, unison=3, detune=14, model="Curtis 3340", level=0.55), sub(1, "Pulse", 0.2), env(1, 400, 1500, 0.9, 1600),
  flt(1, "JP-8 LP 24", 1400, 0.2, 0, 0.4), lfo(1, "Triangle", 0.25, trigger="Free"), chorus(0, 0.4), delay(PINGPONG, 0.2, 0.4, 0.4, "1/8D"), reverb(HALL, 0.28, 3.5),
  mods=[("LFO 1", F1, 0.07)], macros=[BRIGHT(0.3), ATTACK(0.3), ("Echo", [("Env 1 Release", 0.3)])])
P(C, "Hollow Reed Pad", "Odd-harmonic pulse with a bandpassed body: woody, hollow and a bit mysterious.",
  osc(1, pulse=0.85, pw=0.5, level=0.6), osc(2, pulse=0.6, pw=0.5, octave=1, fine=6, level=0.2), env(1, 500, 1500, 0.9, 1800),
  flt(1, "SM BP", 1100, 0.2, 0, 0.5, volume=1.4), lfo(1, "Triangle", 0.3, trigger="Free"), chorus(0, 0.35), reverb(HALL, 0.25, 3),
  mods=[("LFO 1", "Osc 1 Pulse Width", 0.2)], macros=[("Tone", [(F1, 0.3)]), ("Width", [("Osc 1 Pulse Width", 0.25)]), ATTACK(0.3)])
P(C, "Cinematic Swell", "A slow-rising, widening pad with a rising filter: building tension for film cues.",
  osc(1, saw=0.8, unison=7, detune=22, spread=1, level=0.5), osc(2, saw=0.8, octave=-1, level=0.3), env(1, 3500, 2000, 1, 4000, ac=-0.4),
  env(2, 5000, 3000, 0.8, 3500), flt(1, "MG LP 24", 250, 0.2, 0.1, 0.3), reverb(VHALL, 0.4, 7), master=-8,
  mods=[("Env 2", F1, 0.5)], macros=[("Swell", [("Env 1 Attack", -0.3), ("Env 2 Attack", -0.3)]), BRIGHT(0.25)])
P(C, "Sun Pad", "A bright, open, major-friendly supersaw pad with a high-shelf shimmer: sunrise in a chord.",
  osc(1, saw=0.8, unison=5, detune=16, spread=1, level=0.5), osc(2, saw=0.6, octave=1, level=0.2), env(1, 800, 1500, 0.95, 2000),
  flt(1, "JP-8 LP 24", 4500, 0.1, 0, 0.3), chorus(1, 0.4), reverb(HALL, 0.28, 3.5), master=-7,
  macros=[BRIGHT(0.2), ("Octave", [("Osc 2 Level", 0.4)]), ATTACK(0.3)])

# ============================================================================ KEYS
C = "Keys"
P(C, "Mellow Rhodes", "A soft, round electric piano: sine and triangle with a gentle tine and slow tremolo.",
  osc(1, sine=0.85, tri=0.2, level=0.8), osc(2, sine=0.8, octave=2, semi=7, level=0.12, env="Env 3"), env(1, 2, 3000, 0.15, 500, dc=0.4), env(3, 0.5, 150, 0, 80),
  flt(1, "JN LP", 3500, 0, 0, 0.5), chorus(0, 0.25), trem(4.2, 0.28, 1.0), reverb(PLATE, 0.16, 1.8),
  mods=[("Velocity", "Osc 2 Level", 0.4), ("Velocity", F1, 0.15)], macros=[("Tine", [("Osc 2 Level", 0.3)]), BRIGHT(0.25), ("Decay", [("Env 1 Decay", 0.3)])])
P(C, "FM Piano", "Bell-ish cross-modulated piano with a metallic attack that mellows as it rings. 80s digital piano.",
  osc(1, saw=None), osc(2, sine=0.85, level=0.8), osc(3, sine=0.8, octave=1, level=0), {"osc2_xmod": 0.1}, env(1, 0.5, 2800, 0.0, 450, dc=0.5),
  env(3, 0.5, 400, 0, 200), flt(1, "JN LP", 7000), chorus(0, 0.25), reverb(HALL, 0.15, 1.8),
  mods=[("Env 3", "Osc 2 X-Mod", 0.3), ("Velocity", "Osc 2 X-Mod", 0.15)], macros=[("Bell", [("Osc 2 X-Mod", 0.3)]), ("Decay", [("Env 1 Decay", 0.3)])])
P(C, "Pipe Organ", "Stacked sines and triangles at 16', 8', 4', 2' with a slow wind-on attack: a church pipe organ.",
  osc(1, sine=0.8, tri=0.4, level=0.55), osc(2, sine=0.8, octave=1, level=0.4), osc(3, sine=0.8, octave=2, level=0.25), sub(1, "Sine", 0.4),
  env(1, 40, 0, 1, 250), flt(1, "LP 12", 6000), reverb(VHALL, 0.35, 5), macros=[("Mixture", [("Osc 3 Level", 0.3), ("Osc 2 Level", 0.2)]), ("Bass", [("Sub 1 Level", 0.3)])])
P(C, "Accordion", "Reedy detuned saw/pulse pairs with a bellows-like swell. Musette and folk chords.",
  osc(1, saw=0.6, pulse=0.4, pw=0.4, level=0.55), osc(2, saw=0.6, pulse=0.4, pw=0.4, fine=11, level=0.55), osc(3, saw=0.5, octave=1, fine=-8, level=0.2),
  env(1, 35, 0, 1, 120), flt(1, "SM BP", 1800, 0.15, 0, 0.5, volume=1.5), reverb(ROOM, 0.2, 1.2), mods=[("Velocity", F1, 0.1)],
  macros=[("Bellows", [("Env 1 Attack", 0.3)]), ("Musette", [("Osc 2 Fine", 0.1)])])
P(C, "Harmonium", "Wheezy, warm sawtooth reed organ with a slow attack and rich low end.",
  osc(1, saw=0.7, pulse=0.3, pw=0.4, level=0.6), osc(2, saw=0.6, fine=9, level=0.4), sub(1, "Pulse", 0.25), env(1, 120, 0, 1, 300),
  flt(1, "MG LP 24", 1800, 0.15, 0.1, 0.4), chorus(0, 0.25), reverb(ROOM, 0.2, 1.4), macros=[BRIGHT(0.3), ("Detune", [("Osc 2 Fine", 0.1)])])
P(C, "Dyno Tines", "A bright, bell-like electric piano with plenty of bark: a rock-friendly tine piano.",
  osc(1, sine=0.8, level=0.75), osc(2, tri=0.8, octave=1, level=0.3, env="Env 3"), osc(3, saw=0.5, octave=2, level=0.08, env="Env 4"),
  env(1, 1, 2500, 0.2, 400, dc=0.4), env(3, 0.5, 250, 0, 120), env(4, 0.5, 60, 0, 40), flt(1, "JN LP", 6000), trem(5, 0.2, 1.0), chorus(0, 0.3),
  mods=[("Velocity", "Osc 2 Level", 0.45), ("Velocity", "Osc 3 Level", 0.2)], macros=[("Bark", [("Osc 2 Level", 0.4)]), ("Bite", [("Osc 3 Level", 0.3)]), BRIGHT(0.2)])
P(C, "Honky Synth Piano", "Slightly detuned saw/pulse piano with a bright pluck: a saloon-ish synthetic upright.",
  osc(1, saw=0.5, pulse=0.5, pw=0.35, level=0.6), osc(2, pulse=0.5, pw=0.35, fine=14, level=0.45), env(1, 1, 1600, 0.0, 300, dc=0.5),
  env(2, 0.5, 300, 0.1, 200), flt(1, "SM LP", 1800, 0.1, 0, 0.6), reverb(ROOM, 0.15, 1.2), mods=[("Env 2", F1, 0.3), ("Velocity", F1, 0.12)],
  macros=[("Honk", [("Osc 2 Fine", 0.1)]), BRIGHT(0.25)])
P(C, "Farfisa Keys", "Buzzy, nasal 60s transistor organ with a fast vibrato: garage-rock keys.",
  osc(1, pulse=0.8, pw=0.5, level=0.55), osc(2, pulse=0.6, pw=0.3, octave=1, level=0.35), sub(1, "Pulse", 0.2), env(1, 2, 0, 1, 50),
  flt(1, "SM BP", 2500, 0.2, 0.1, 0.5, volume=1.4), lfo(1, "Sine", 6.5, trigger="Free"), reverb(SPRING, 0.2, 1.6), mods=[("LFO 1", "Voice Pitch", 0.003)],
  macros=[("Vibrato", [("LFO 1 Volume", 0.0)]), BRIGHT(0.3)])
P(C, "Lo-Fi Keys", "A worn, wobbly piano with pitch drift and a muffled top end: chilled beats and lo-fi hip hop.",
  osc(1, tri=0.8, sine=0.4, drift=0.5, level=0.7), noise(1, "Pink", 0.05, tone=-0.5), env(1, 2, 2400, 0.1, 400, dc=0.5), flt(1, "JN LP", 1500, 0.05, 0.2, 0.5),
  lfo(1, "Smooth Random", 1.5, trigger="Free"), chorus(0, 0.3), reverb(ROOM, 0.2, 1.4), mods=[("LFO 1", "Voice Pitch", 0.003)],
  macros=[("Dust", [("Noise Level", 0.25)]), ("Wobble", [("Osc 1 Drift", 0.4)]), BRIGHT(0.3)])
P(C, "Glass Keys", "Chiming, glassy electric piano: sine and high triangle partials with a clear, airy decay.",
  osc(1, sine=0.8, level=0.7), osc(2, tri=0.8, octave=2, level=0.18, env="Env 3"), env(1, 1, 2800, 0.1, 500, dc=0.4), env(3, 0.5, 350, 0, 150),
  flt(1, "SM LP", 8000), chorus(0, 0.25), delay(PINGPONG, 0.15, 0.3, 0.5, "1/8D"), reverb(PLATE, 0.2, 2.0), mods=[("Velocity", "Osc 2 Level", 0.3)],
  macros=[("Shine", [("Osc 2 Level", 0.3)]), ("Decay", [("Env 1 Decay", 0.3)])])

# ============================================================================ PLUCKS
C = "Plucks"
P(C, "Sitar Twang", "Resonant comb through a buzzy pulse: a plucked, twangy sitar-like drone string.",
  osc(1, pulse=0.8, pw=0.25, level=0.6), noise(1, "White", 0.08, env="Env 3", tone=0.4), env(1, 0.5, 2000, 0, 500, dc=0.5), env(3, 0.5, 30, 0, 20),
  flt(1, "Comb +", 800, 0.65, 0.2, 1.0), flt(2, "LP 12", 5500), reverb(PLATE, 0.2, 1.8), master=-8,
  macros=[("Buzz", [(R1, 0.2)]), ("Tone", [("Filter 2 Cutoff", 0.3)])])
P(C, "Banjo Pick", "A snappy, bright pulse pluck with a nasal bandpass: bluegrass banjo.",
  osc(1, pulse=0.8, pw=0.2, level=0.7), env(1, 0.5, 450, 0, 150, dc=0.5), env(2, 0.5, 100, 0, 60), flt(1, "SM BP", 1800, 0.25, 0, 0.7, volume=1.4),
  reverb(ROOM, 0.15, 1.0), mods=[("Env 2", F1, 0.3), ("Velocity", F1, 0.12)], macros=[("Twang", [(R1, 0.25)]), ("Length", [("Env 1 Decay", 0.3)])])
P(C, "Lute", "Soft triangle and saw pluck with a warm, short body: a mellow lute.",
  osc(1, tri=0.8, saw=0.2, level=0.75), env(1, 1, 900, 0, 350, dc=0.5), env(2, 0.5, 250, 0, 150), flt(1, "JN LP", 1200, 0.1, 0, 0.7),
  reverb(ROOM, 0.2, 1.4), mods=[("Env 2", F1, 0.25), ("Velocity", F1, 0.1)], macros=[BRIGHT(0.25), ("Ring", [("Env 1 Decay", 0.3)])])
P(C, "Ukulele", "Light, bright, short pluck with a tiny chorus: a sparkling ukulele strum.",
  osc(1, tri=0.7, pulse=0.3, pw=0.3, level=0.7), env(1, 0.5, 500, 0, 200, dc=0.5), env(2, 0.5, 120, 0, 80), flt(1, "JN LP", 2500, 0.05, 0, 0.7),
  chorus(0, 0.25), reverb(ROOM, 0.15, 1.0), mods=[("Env 2", F1, 0.25)], macros=[BRIGHT(0.25), ("Ring", [("Env 1 Decay", 0.3)])])
P(C, "Classic House Pluck", "A fat saw pluck with a quick resonant sweep: the sound of a hundred house tracks.",
  osc(1, saw=0.8, unison=2, detune=10, level=0.65), osc(2, pulse=0.6, pw=0.4, octave=-1, level=0.3), env(1, 0.5, 300, 0, 150), env(2, 0.5, 200, 0, 100),
  flt(1, "LP 18", 500, 0.4, 0.2, 0.4), delay(PINGPONG, 0.18, 0.35, 0.45, "1/8D"), reverb(ROOM, 0.15, 1.0), mods=[("Env 2", F1, 0.4)],
  macros=[BRIGHT(0.3), ("Reso", [(R1, 0.25)]), ("Length", [("Env 1 Decay", 0.3), ("Env 2 Decay", 0.3)])])
P(C, "Neon Pluck", "Bright, detuned saw/pulse pluck with chorus and a dotted echo: synthwave arps and leads.",
  osc(1, saw=0.8, level=0.6), osc(2, pulse=0.7, pw=0.4, fine=8, level=0.45), env(1, 0.5, 450, 0, 250), env(2, 0.5, 250, 0, 150),
  flt(1, "JP-8 LP 24", 900, 0.2, 0, 0.5), chorus(0, 0.4), delay(PINGPONG, 0.25, 0.45, 0.45, "1/8D"), reverb(HALL, 0.2, 2.5), mods=[("Env 2", F1, 0.35)],
  macros=[BRIGHT(0.3), ("Length", [("Env 1 Decay", 0.3)])])
P(C, "Ping Pong Pluck", "A simple, clean pluck designed to feed ping-pong delay: rhythmic bouncing echoes.",
  osc(1, tri=0.7, saw=0.3, level=0.7), env(1, 0.5, 250, 0, 120), env(2, 0.5, 120, 0, 80), flt(1, "JN LP", 800, 0.15, 0, 0.6),
  delay(PINGPONG, 0.5, 0.6, 0.5, "1/8D"), reverb(HALL, 0.2, 2.5), mods=[("Env 2", F1, 0.3)],
  macros=[("Echo", [("Env 1 Release", 0.3)]), BRIGHT(0.25)])
P(C, "Sub Pluck", "A deep, round sine/triangle pluck: a melodic sub for low-register hooks.",
  voice("Mono", 10), osc(1, sine=0.9, tri=0.3, level=0.85), env(1, 0.5, 500, 0, 200), env(2, 0.5, 100, 0, 60), flt(1, "JN LP", 600, 0, 0, 0.5),
  mods=[("Env 2", F1, 0.3), ("Env 2", "Voice Pitch", 0.02)], macros=[("Length", [("Env 1 Decay", 0.3)]), BRIGHT(0.2)])
P(C, "Rubber Pluck", "An elastic pluck with a pitch bend at the attack and a resonant filter: boingy and fun.",
  osc(1, saw=0.8, level=0.65), env(1, 0.5, 400, 0, 150), env(2, 0.5, 100, 0, 70, dc=0.4), flt(1, "SM LP", 400, 0.5, 0.1, 0.5),
  mods=[("Env 2", "Voice Pitch", 0.1), ("Env 2", F1, 0.4)], macros=[("Boing", [("Env 2 Decay", 0.3)]), ("Reso", [(R1, 0.25)])])
P(C, "Space Pluck", "A shimmering, reverberant pluck with a long hall tail and a ring-modded edge: sci-fi chimes.",
  osc(1, tri=0.7, sine=0.4, level=0.6), env(1, 0.5, 700, 0, 500, dc=0.5), env(2, 0.5, 250, 0, 150), flt(1, "SM LP", 4000, 0.1),
  ringmod(900, 0.1, 0.5, 0.0, 0.15), delay(PINGPONG, 0.25, 0.5, 0.5, "1/4D"), reverb(VHALL, 0.4, 5),
  mods=[("Env 2", F1, 0.2)], macros=[("Metal", [("Env 1 Decay", 0.2)]), BRIGHT(0.25)])

# ============================================================================ BRASS
C = "Brass"
P(C, "Trombone Solo", "A dark, mellow solo trombone with a slow attack and gentle swell. Slides in with legato.",
  voice("Legato", 70), osc(1, saw=0.8, level=0.7), sub(1, "Sine", 0.2), env(1, 40, 0, 1, 200), env(2, 70, 500, 0.65, 250),
  flt(1, "MG LP 24", 600, 0.15, 0.2, 0.5), lfo(1, "Sine", 5, delay=500, fade=600), reverb(HALL, 0.2, 2.2),
  mods=[("Env 2", F1, 0.25), ("LFO 1", "Voice Pitch", 0.003), ("Velocity", F1, 0.12)], macros=[BRIGHT(0.3), ("Slide", [("Env 2 Attack", 0.3)]), ("Vibrato", [("LFO 1 Volume", 0.0)])])
P(C, "French Horn", "Round, warm horn with a soft attack, filtered high end and a touch of room.",
  osc(1, saw=0.7, tri=0.4, unison=2, detune=7, level=0.65), env(1, 90, 0, 1, 250), env(2, 130, 600, 0.6, 300), flt(1, "MG LP 24", 450, 0.1, 0.1, 0.5),
  reverb(HALL, 0.25, 2.5), mods=[("Env 2", F1, 0.25), ("Velocity", F1, 0.12)], macros=[BRIGHT(0.25), ATTACK(0.3), RELEASE(0.25)])
P(C, "Synth Sax", "A reedy, breathy pulse/saw lead with formant coloring and growl: a lyrical synth saxophone.",
  voice("Legato", 45), osc(1, saw=0.6, pulse=0.5, pw=0.4, level=0.65), noise(1, "Pink", 0.05, key=0.6), env(1, 18, 0, 1, 180), env(2, 30, 500, 0.6, 200),
  flt(1, "SM BP", 1500, 0.3, 0.2, 0.6, volume=1.5), lfo(1, "Sine", 5.4, delay=400, fade=500), reverb(ROOM, 0.2, 1.4),
  mods=[("Env 2", F1, 0.2), ("LFO 1", "Voice Pitch", 0.003), ("Mod Wheel", D1, 0.4)],
  macros=[BRIGHT(0.25), ("Breath", [("Noise Level", 0.25)]), ("Growl", [(D1, 0.4)])])
P(C, "Big Band Stab", "Tight, punchy, four-voice unison brass hit with a bright snap: swing and funk stabs.",
  osc(1, saw=0.8, unison=4, detune=10, spread=0.7, level=0.6), osc(2, saw=0.8, octave=1, level=0.2), env(1, 4, 250, 0.2, 150), env(2, 8, 150, 0.1, 150),
  flt(1, "JP-8 LP 24", 1000, 0.15, 0.2, 0.4), reverb(ROOM, 0.2, 1.4), mods=[("Env 2", F1, 0.35), ("Velocity", F1, 0.15)],
  macros=[BRIGHT(0.3), ("Length", [("Env 1 Decay", 0.3)])])
P(C, "Flugelhorn", "A velvety, round flugelhorn: soft sine/triangle core with a touch of saw for body.",
  voice("Legato", 50), osc(1, tri=0.7, saw=0.3, level=0.75), env(1, 40, 0, 1, 250), env(2, 60, 500, 0.7, 250), flt(1, "JN LP", 1400, 0.1, 0, 0.5),
  lfo(1, "Sine", 5, delay=450, fade=600), reverb(HALL, 0.22, 2.2), mods=[("Env 2", F1, 0.2), ("LFO 1", "Voice Pitch", 0.003)],
  macros=[BRIGHT(0.25), ("Vibrato", [("LFO 1 Volume", 0.0)])])
P(C, "Brass Pad", "A slow-attack sustained brass section pad with a filter bloom: long, warm, orchestral.",
  osc(1, saw=0.8, unison=4, detune=12, spread=0.8, level=0.55), env(1, 500, 1500, 0.9, 1200), env(2, 700, 1500, 0.65, 1000),
  flt(1, "SM LP", 600, 0.15, 0.1, 0.4), reverb(HALL, 0.3, 3.5), mods=[("Env 2", F1, 0.3)],
  macros=[BRIGHT(0.25), ATTACK(0.3), RELEASE(0.25)])
P(C, "Jump Brass", "The fat polysynth brass fanfare: two detuned saws, a sharp filter envelope and a hint of chorus.",
  osc(1, saw=0.8, model="OB SEM", level=0.6), osc(2, saw=0.8, model="OB SEM", fine=9, level=0.55), env(1, 6, 1000, 0.85, 300), env(2, 12, 350, 0.45, 250),
  flt(1, "SM LP", 700, 0.15, 0.25, 0.4), chorus(0, 0.25), reverb(HALL, 0.15, 2.0), mods=[("Env 2", F1, 0.35), ("Velocity", F1, 0.12)],
  macros=[BRIGHT(0.3), GRIT(0.4)])
P(C, "Pop Hit", "A super-short, bright brass accent: the single hit on the end of a pop chorus.",
  osc(1, saw=0.8, unison=3, detune=12, spread=0.8, level=0.6), env(1, 3, 180, 0, 80), env(2, 6, 120, 0, 80), flt(1, "JP-8 LP 24", 1600, 0.15, 0.1, 0.4),
  reverb(PLATE, 0.2, 1.4), mods=[("Env 2", F1, 0.3)], macros=[BRIGHT(0.25), ("Length", [("Env 1 Decay", 0.3)])])
P(C, "Soft Horn Section", "A gentle, smooth horn section for ballads: slow attack, low-passed, with a shimmering chorus.",
  osc(1, saw=0.6, tri=0.4, unison=3, detune=9, spread=0.7, level=0.6), env(1, 150, 1000, 0.85, 500), flt(1, "JN LP", 1100, 0.05, 0, 0.5),
  chorus(0, 0.3), reverb(HALL, 0.25, 3), macros=[BRIGHT(0.25), ATTACK(0.3), RELEASE(0.25)])
P(C, "Rising Brass", "Brass that crescendos upward in pitch and brightness: a dramatic rising swell for transitions.",
  osc(1, saw=0.8, unison=4, detune=14, spread=0.8, level=0.55), env(1, 1500, 800, 0.9, 800, ac=-0.4), env(2, 2500, 800, 0.8, 800),
  flt(1, "SM LP", 350, 0.15, 0.15, 0.3), reverb(HALL, 0.3, 3.5), mods=[("Env 2", F1, 0.4), ("Env 2", "Voice Pitch", 0.03)],
  macros=[("Rise", [("Env 2 Attack", -0.3), ("Env 1 Attack", -0.3)]), BRIGHT(0.25)])

# ============================================================================ STRINGS
C = "Strings"
P(C, "Violin Solo", "Monophonic solo violin: bowed saw, a small formant-like bandpass body and expressive vibrato.",
  voice("Legato", 60), osc(1, saw=0.8, level=0.7), noise(1, "Pink", 0.03, key=0.6), env(1, 120, 0, 1, 250), flt(1, "JN LP", 4500, 0.1, 0, 0.5),
  flt(2, "BP 12", 1400, 0.2, 0, 0.6), {"filter_routing": "Parallel"}, lfo(1, "Sine", 5.6, delay=400, fade=600), reverb(HALL, 0.25, 2.5),
  mods=[("LFO 1", "Voice Pitch", 0.004), ("Mod Wheel", "LFO 1 Volume", 0.5), ("Velocity", F1, 0.1)],
  macros=[("Bow", [("Env 1 Attack", 0.3)]), ("Rosin", [("Noise Level", 0.25)]), BRIGHT(0.25)])
P(C, "Viola Warm", "A darker, warmer solo viola: soft attack, low-passed saw, slower vibrato.",
  voice("Legato", 60), osc(1, saw=0.8, level=0.7), env(1, 160, 0, 1, 300), flt(1, "MG LP 24", 1500, 0.1, 0.1, 0.5), lfo(1, "Sine", 5, delay=450, fade=600),
  reverb(HALL, 0.25, 2.5), mods=[("LFO 1", "Voice Pitch", 0.003)], macros=[BRIGHT(0.25), ("Vibrato", [("LFO 1 Volume", 0.0)])])
P(C, "Orchestral Tutti", "A massive, full orchestral string and brass layer: wide unison saws and a long hall.",
  osc(1, saw=0.8, unison=7, detune=18, spread=1, level=0.5), osc(2, saw=0.8, octave=-1, level=0.3), env(1, 250, 1500, 0.9, 1000),
  flt(1, "MG LP 24", 2400, 0.05, 0, 0.4), reverb(HALL, 0.3, 4), master=-7, macros=[BRIGHT(0.25), ATTACK(0.3), RELEASE(0.25)])
P(C, "Staccato Strings", "Short, accented bowed notes: a tight, rhythmic staccato string section.",
  osc(1, saw=0.8, unison=5, detune=12, spread=1, level=0.55), env(1, 8, 250, 0, 100), env(2, 10, 150, 0, 100), flt(1, "MG LP 24", 1500, 0.1, 0, 0.4),
  reverb(HALL, 0.2, 2.0), mods=[("Env 2", F1, 0.25), ("Velocity", F1, 0.1)], macros=[BRIGHT(0.25), ("Length", [("Env 1 Decay", 0.3)])])
P(C, "Tape Strings", "Wobbly, mellotron-flavored string tone: dark, hissy and gloriously imperfect.",
  osc(1, saw=0.7, pulse=0.3, pw=0.5, unison=2, detune=10, drift=0.6, level=0.6), noise(1, "Pink", 0.05, tone=-0.3), env(1, 150, 1000, 0.9, 800),
  flt(1, "JN LP", 2800, 0.1, 0.1, 0.3), lfo(1, "Smooth Random", 1.2, trigger="Free"), chorus(0, 0.3), reverb(ROOM, 0.2, 1.6),
  mods=[("LFO 1", "Voice Pitch", 0.003)], macros=[("Wobble", [("Osc 1 Drift", 0.3)]), ("Hiss", [("Noise Level", 0.25)]), BRIGHT(0.25)])
P(C, "Glissando Strings", "Long portamento between every note, always on: sliding, cinematic string glides.",
  voice("Legato", 250, always=True), osc(1, saw=0.8, unison=4, detune=12, spread=0.9, level=0.55), env(1, 250, 1000, 0.9, 800),
  flt(1, "MG LP 24", 2000, 0.05, 0, 0.4), reverb(HALL, 0.3, 3.5), macros=[BRIGHT(0.25), ("Slide", [("Env 1 Attack", 0.2)])])
P(C, "Epic Cinematic Strings", "Huge, wide, soaring string ensemble with octave layers and a deep reverb: trailer strings.",
  osc(1, saw=0.8, unison=7, detune=20, spread=1, level=0.5), osc(2, saw=0.8, octave=1, unison=3, detune=12, level=0.25), osc(3, saw=0.8, octave=-1, level=0.3),
  env(1, 600, 1500, 1, 1500), flt(1, "MG LP 24", 2200, 0.05, 0, 0.4), reverb(VHALL, 0.35, 6), master=-8,
  macros=[BRIGHT(0.25), ("Octave Up", [("Osc 2 Level", 0.4)]), ("Low End", [("Osc 3 Level", 0.3)])])
P(C, "Lonely Violin", "A sparse, breathy, wavering solo violin with long echo and space: sad, distant lines.",
  voice("Legato", 80), osc(1, saw=0.7, tri=0.3, level=0.7), noise(1, "Pink", 0.05, key=0.6), env(1, 200, 0, 1, 500), flt(1, "JN LP", 3500, 0.1, 0, 0.5),
  lfo(1, "Sine", 5, delay=500, fade=800), delay(STEREO, 0.25, 0.5, 0.35, "1/4D"), reverb(VHALL, 0.4, 6),
  mods=[("LFO 1", "Voice Pitch", 0.004)], macros=[("Breath", [("Noise Level", 0.25)]), BRIGHT(0.25), ("Space", [("Env 1 Release", 0.3)])])
P(C, "Cheap Ensemble", "A thin, cheesy string machine with a lot of chorus: budget 70s ensemble charm.",
  osc(1, saw=0.8, unison=2, detune=8, level=0.6), env(1, 100, 1000, 1, 500), flt(1, "JN LP", 3000, 0, 0, 0.2), flt(3, "JN HP", 200), chorus(2, 0.7),
  macros=[BRIGHT(0.25), ATTACK(0.3)])
P(C, "Spiccato Strings", "Bouncy, light, short bowed notes with a bright tip: a spiccato string section.",
  osc(1, saw=0.8, unison=4, detune=10, spread=1, level=0.55), env(1, 4, 120, 0, 70), env(2, 4, 90, 0, 70), flt(1, "JP-8 LP 24", 1800, 0.1, 0, 0.5),
  reverb(HALL, 0.2, 1.8), mods=[("Env 2", F1, 0.25), ("Velocity", F1, 0.12)], macros=[BRIGHT(0.25), ("Length", [("Env 1 Decay", 0.3)])])

# ============================================================================ BELLS
C = "Bells"
bell("Glockenspiel", "Small bright metal bars: a high, short glockenspiel with a hard strike.", 2, 0, 0, 0.05, 1600, 200,
     extra=[osc(1, tri=0.4, octave=1, level=0.15)], fx=[reverb(PLATE, 0.2, 1.8)])
bell("Steel Drum", "A warm, hollow, slightly inharmonic steel pan with a quick strike and short ring.", 0, 7, 8, 0.15, 900, 150,
     extra=[osc(1, sine=0.5, octave=1, level=0.2)], fx=[reverb(ROOM, 0.2, 1.2)])
bell("Handbell", "A pure, round handbell: sine fundamental with a bright strike and a long, clear ring.", 2, 4, 0, 0.1, 3000, 400, fx=[reverb(HALL, 0.25, 2.5)])
P(C, "Wind Chimes", "A shimmering cascade of tiny chimes: random-order arpeggio of high sines in a long reverb.",
  arp("Random", "1/16", 3, 0.3), osc(1, sine=0.8, octave=2, level=0.5), osc(2, sine=0.8, octave=3, semi=4, level=0.1), env(1, 0.5, 1800, 0, 1200, dc=0.5),
  delay(PINGPONG, 0.3, 0.5, 0.5, "1/8D"), reverb(VHALL, 0.4, 6),
  macros=[("Sparkle", [("Osc 2 Level", 0.3)]), ("Decay", [("Env 1 Decay", 0.3)])])
P(C, "Singing Bowl", "A slow-blooming, sustained bowl tone with gentle beating from two close sines.",
  osc(1, sine=0.85, level=0.6), osc(2, sine=0.85, fine=7, level=0.55), osc(3, sine=0.8, octave=1, semi=7, level=0.12), env(1, 600, 2000, 0.8, 4000),
  flt(1, "JN LP", 5000), lfo(1, "Sine", 0.2, trigger="Free"), reverb(VHALL, 0.4, 7), mods=[("LFO 1", "Osc 3 Level", 0.1)],
  macros=[("Beat", [("Osc 2 Fine", 0.1)]), ("Overtone", [("Osc 3 Level", 0.3)])])
bell("Crotales", "Tiny, extremely bright and tuned cymbal-like bells: sparkle for the top of the mix.", 3, 0, 0, 0.12, 1800, 150, fx=[reverb(PLATE, 0.2, 2.0)])
bell("Cowbell Synth", "A short, clanky, dry cowbell built from two inharmonic tones.", 1, 7, 20, 0.2, 300, 60, fx=[reverb(ROOM, 0.1, 0.8)])
bell("Dinner Bell", "A small, bright dinging bell with a quick decay and a hint of metallic edge.", 1, 5, 0, 0.1, 1200, 150, fx=[reverb(ROOM, 0.2, 1.2)])
bell("Tingsha", "Two tiny, clean Tibetan chimes: high, close, beating and pure.", 2, 0, 12, 0.05, 3500, 300, extra=[osc(1, sine=0.4, octave=2, fine=14, level=0.25)], fx=[reverb(HALL, 0.25, 3)])
P(C, "Bell Pad", "A sustained, glassy pad of layered bell tones with slow swell and shimmering reverb.",
  osc(1, sine=0.8, tri=0.3, level=0.5), osc(2, sine=0.8, octave=1, semi=7, level=0.2), osc(3, sine=0.8, octave=2, level=0.1), env(1, 1200, 1500, 1, 3500),
  flt(1, "SM LP", 6000), lfo(1, "Sine", 0.12, trigger="Free"), chorus(2, 0.25), reverb(VHALL, 0.4, 7), mods=[("LFO 1", "Osc 3 Level", 0.1)],
  macros=[("Shimmer", [("Osc 2 Level", 0.3), ("Osc 3 Level", 0.2)]), ATTACK(-0.3)])

# ============================================================================ ARPS
C = "Arps"
P(C, "Pulse Gate Arp", "Pulse arp with a gated rhythm: a punchy 16-step pattern with rests and accents.",
  arp("Up", "1/16", 2, 0.45, rests=(4, 8, 12), accents=(1, 5, 9, 13)), osc(1, pulse=0.8, pw=0.35, level=0.65), env(1, 0.5, 220, 0, 100), env(2, 0.5, 140, 0, 80),
  flt(1, "JP-8 LP 24", 700, 0.25, 0, 0.5), delay(PINGPONG, 0.2, 0.4, 0.45, "1/8D"), mods=[("Env 2", F1, 0.35)],
  macros=[BRIGHT(0.3), ("Length", [("Env 1 Decay", 0.3)])])
P(C, "Italo Disco Arp", "A tight octave-bouncing pluck arp with chorus: instant 80s italo.",
  arp("Up", "1/16", 2, 0.4), osc(1, saw=0.7, pulse=0.4, pw=0.4, level=0.6), env(1, 0.5, 200, 0, 100), env(2, 0.5, 130, 0, 80),
  flt(1, "JP-6 LP", 900, 0.2, 0, 0.5), chorus(0, 0.35), delay(STEREO, 0.15, 0.3, 0.45, "1/16"), mods=[("Env 2", F1, 0.3)], macros=[BRIGHT(0.3)])
P(C, "Chill Pluck Arp", "A soft, slow, wide arp of mellow plucks with a long reverb: chilled lounge patterns.",
  arp("Up / Down", "1/8", 2, 0.5), osc(1, tri=0.7, sine=0.3, level=0.65), env(1, 1, 500, 0, 400, dc=0.5), flt(1, "JN LP", 2500), delay(PINGPONG, 0.25, 0.45, 0.4, "1/8D"),
  reverb(HALL, 0.28, 3), macros=[("Length", [("Env 1 Decay", 0.3)]), BRIGHT(0.25)])
P(C, "Fast 32nd Arp", "Very fast 1/32 notes of a thin saw: a rapid, shimmery blur of an arpeggio.",
  arp("Up", "1/32", 2, 0.5), osc(1, saw=0.7, level=0.55), env(1, 0.5, 90, 0, 60), flt(1, "SM LP", 3000, 0.2, 0, 0.5), delay(PINGPONG, 0.2, 0.4, 0.45, "1/16D"),
  reverb(PLATE, 0.2, 1.8), macros=[BRIGHT(0.25), ("Length", [("Env 1 Decay", 0.3)])])
P(C, "Down Cascade", "A downward arp over three octaves with a long ringing tail: falling, cascading bells.",
  arp("Down", "1/16", 3, 0.4), osc(1, sine=0.8, tri=0.3, level=0.65), osc(2, sine=0.8, octave=2, level=0.1), env(1, 0.5, 600, 0, 500, dc=0.5),
  delay(PINGPONG, 0.3, 0.5, 0.5, "1/8D"), reverb(VHALL, 0.35, 5), macros=[("Sparkle", [("Osc 2 Level", 0.3)]), ("Ring", [("Env 1 Decay", 0.3)])])
P(C, "Latch Pad Arp", "Latched arp over a soft pad: press a chord, release, and it keeps cycling.",
  arp("Up", "1/8", 2, 0.8, latch=True), osc(1, saw=0.7, unison=3, detune=12, level=0.5), env(1, 20, 800, 0.4, 500), flt(1, "JN LP", 1400, 0.15, 0, 0.4),
  chorus(0, 0.35), delay(PINGPONG, 0.2, 0.4, 0.4, "1/8D"), reverb(HALL, 0.28, 3.5), macros=[BRIGHT(0.3), ("Gate", [("Env 1 Release", 0.3)])])
P(C, "Rave Stab Arp", "Fast hoover-ish stabs on a repeating pattern: hardcore and rave chord stabs.",
  arp("Chord", "1/16", 1, 0.35, rests=(2, 4, 7, 10, 12, 15), accents=(1, 5)), osc(1, saw=0.8, unison=5, detune=30, spread=1, level=0.5),
  env(1, 0.5, 200, 0, 80), flt(1, "JP-8 LP 24", 2500, 0.2, 0, 0.3), reverb(ROOM, 0.15, 1.0), master=-8, macros=[BRIGHT(0.3)])
P(C, "Lo-Fi Arp", "A slow, dusty arpeggio with pitch wobble and tape echoes: lo-fi chill loops.",
  arp("Up", "1/8 T", 2, 0.5), osc(1, tri=0.7, sine=0.3, drift=0.5, level=0.65), noise(1, "Pink", 0.03, tone=-0.5), env(1, 1, 500, 0, 300, dc=0.5),
  flt(1, "JN LP", 1500, 0.05, 0.1, 0.5), delay(TAPE, 0.28, 0.45, 0.3, "1/8D"), reverb(ROOM, 0.2, 1.4), macros=[("Dust", [("Noise Level", 0.25)]), BRIGHT(0.3)])
P(C, "Bell Arp Dream", "A random-order bell arp that keeps cycling softly: dreamy, glassy, wide.",
  arp("Random", "1/8", 3, 0.3), osc(1, sine=0.8, octave=1, level=0.55), osc(2, tri=0.7, octave=2, level=0.15), env(1, 0.5, 900, 0, 700, dc=0.5),
  delay(PINGPONG, 0.3, 0.55, 0.5, "1/8D"), reverb(VHALL, 0.4, 6), macros=[("Sparkle", [("Osc 2 Level", 0.3)]), ("Ring", [("Env 1 Decay", 0.3)])])
P(C, "Detroit Arp", "A mid-tempo techno arp: 1/16 pulse pattern with a resonant filter and a dub echo.",
  arp("Up & Down", "1/16", 2, 0.45, accents=(1, 4, 8, 12)), osc(1, pulse=0.8, pw=0.3, level=0.6), env(1, 0.5, 200, 0.1, 80), env(2, 0.5, 150, 0, 80),
  flt(1, "JP-6 LP", 600, 0.4, 0.2, 0.4), delay(TAPE, 0.22, 0.45, 0.35, "1/8D"), reverb(HALL, 0.15, 2.0), mods=[("Env 2", F1, 0.35), ("Velocity", F1, 0.15)],
  macros=[("Cutoff", [(F1, 0.3)]), ("Reso", [(R1, 0.2)])])

# ============================================================================ FX
C = "FX"
P(C, "Impact Boom", "A single huge low hit: sine thump with noise burst and long reverb. Play low.",
  osc(1, sine=0.9, level=0.8), noise(1, "Pink", 0.5, tone=-0.3, env="Env 3"), env(1, 0, 1800, 0, 900, dc=0.5), env(2, 0.5, 120, 0, 80), env(3, 0.5, 400, 0, 300),
  flt(1, "MG LP 24", 400, 0.1, 0.3), reverb(HALL, 0.4, 5), mods=[("Env 2", "Voice Pitch", 0.15)],
  macros=[("Boom", [("Env 1 Decay", 0.3)]), ("Crash", [("Noise Level", 0.3)])])
P(C, "Sonar Ping", "A clean sine ping with a long echo: submarine sonar.",
  osc(1, sine=0.9, level=0.7), env(1, 3, 600, 0, 1200, dc=0.5), flt(1, "JN LP", 6000), delay(STEREO, 0.45, 0.65, 0.5, "1/4"), reverb(HALL, 0.35, 5),
  macros=[("Echo", [("Env 1 Release", 0.3)]), ("Ring", [("Env 1 Decay", 0.3)])])
P(C, "Robot Voice", "Pulse and ring modulation with a formant filter: a talking robot.",
  voice("Mono", 20), osc(1, pulse=0.8, pw=0.4, level=0.65), env(1, 4, 0, 1, 80), flt(1, "Formant A", 900, 0.4, 0.2, 0.5), ringmod(200, 0.2, 2.0, 0.3, 0.45, wave=2),
  lfo(1, "S&H", 4, trigger="Free"), mods=[("LFO 1", F1, 0.1)], macros=[("Vowel", [(F1, 0.3)]), GRIT(0.5)])
P(C, "Glitch Sequence", "Fast sample-and-hold pitch and filter jumps on a repeating arp: a glitchy, bleepy sequence.",
  arp("Up", "1/16", 2, 0.3), osc(1, pulse=0.8, pw=0.4, level=0.55), env(1, 0.5, 120, 0, 60), flt(1, "SP LP", 1500, 0.45, 0.2, 0.3), lfo(1, "S&H", 8, sync="on", division="1/16"),
  delay(PINGPONG, 0.2, 0.4, 0.5, "1/16D"), mods=[("LFO 1", F1, 0.3), ("LFO 1", "Osc 1 Pulse Width", 0.2)],
  macros=[("Chaos", [("LFO 1 Volume", 0.0)]), ("Reso", [(R1, 0.3)])])
P(C, "Rain", "A soft, steady patter: high-passed pink noise with slow random movement. Ambient texture.",
  osc(1, saw=None), noise(1, "Pink", 0.5, tone=0.3), noise(2, "White", 0.15, tone=0.5, pan=0.4), env(1, 1500, 0, 1, 2500), flt(1, "BP 12", 4000, 0.15), flt(2, "HP 12", 1200),
  {"filter_routing": "Series"}, lfo(1, "Smooth Random", 0.3, trigger="Free"), lfo(2, "S&H", 8, trigger="Free", smooth=0.8), reverb(ROOM, 0.3, 2.0),
  mods=[("LFO 1", F1, 0.15), ("LFO 2", "Noise Level", 0.2)], macros=[("Intensity", [("Noise Level", 0.3), ("Noise 2 Level", 0.3)]), ("Tone", [(F1, 0.25)])])
P(C, "UFO Flyby", "A wobbling, swooping tone with a fast LFO and a long pitch glide: a flying saucer passing overhead.",
  voice("Mono", 400, always=True), osc(1, sine=0.8, level=0.6), osc(2, tri=0.6, octave=1, level=0.25), env(1, 400, 0, 1, 1200), flt(1, "SM LP", 3000, 0.3),
  lfo(1, "Sine", 7, trigger="Free"), lfo(2, "Triangle", 0.3, trigger="Free"), delay(PINGPONG, 0.3, 0.5, 0.5, "1/4D"), reverb(HALL, 0.3, 4),
  mods=[("LFO 1", "Voice Pitch", 0.04), ("LFO 2", "Voice Pitch", 0.1)], macros=[("Wobble", [("LFO 1 Rate", 0.3)]), ("Swoop", [("LFO 2 Rate", 0.3)])])
P(C, "Static Radio", "Noise through a narrow bandpass with drifting tuning: dialing between stations.",
  osc(1, saw=None), noise(1, "White", 0.5), noise(2, "Arcade", 0.15, rate=-12), env(1, 30, 0, 1, 400), flt(1, "BP 18", 2500, 0.55), lfo(1, "Smooth Random", 0.4, trigger="Free"),
  lfo(2, "S&H", 5, trigger="Free"), mods=[("LFO 1", F1, 0.3), ("LFO 2", "Noise 2 Level", 0.15)],
  macros=[("Tune", [(F1, 0.4)]), ("Static", [("Noise Level", 0.3)])])
P(C, "Whoosh", "A short noise sweep that rises and falls: transition whoosh for swells and cuts.",
  osc(1, saw=None), noise(1, "White", 0.6), env(1, 400, 400, 0.3, 600), env(2, 350, 500, 0.2, 500), flt(1, "SM BP", 300, 0.4), reverb(HALL, 0.3, 3),
  mods=[("Env 2", F1, 0.6)], macros=[("Length", [("Env 2 Attack", 0.3), ("Env 1 Attack", 0.3)]), ("Pitch", [(F1, 0.3)])])
P(C, "Bubble Stream", "Rapid random blips of resonant sine: a bubbling, aquatic stream for ambient scenes.",
  osc(1, sine=0.85, level=0.6), env(1, 0.5, 120, 0, 80, dc=0.5), env(2, 0.5, 60, 0, 40), flt(1, "SM LP", 800, 0.5), lfo(1, "S&H", 10, trigger="Free"),
  delay(PINGPONG, 0.3, 0.5, 0.5, "1/16D"), reverb(HALL, 0.3, 3), mods=[("Env 2", "Voice Pitch", 0.1), ("LFO 1", "Voice Pitch", 0.06)],
  macros=[("Fizz", [("LFO 1 Rate", 0.3)]), ("Depth", [("LFO 1 Volume", 0.0)])])
P(C, "Dial-up Tone", "Fast, ring-modulated chirps and S&H bleeps: the sound of a 56k modem handshake.",
  osc(1, pulse=0.8, pw=0.5, level=0.5), osc(2, sine=0.8, octave=1, level=0.35), env(1, 1, 0, 1, 40), flt(1, "LP 12", 5000),
  ringmod(1200, 0.2, 8.0, 0.6, 0.5, wave=2), lfo(1, "S&H", 14, trigger="Free"), mods=[("LFO 1", "Voice Pitch", 0.15)],
  macros=[("Chirp", [("LFO 1 Rate", 0.3)]), ("Depth", [("LFO 1 Volume", 0.0)])])
