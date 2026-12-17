# OB-JP category (exec'd by gen.py): Jupiter-8 and Oberheim (SEM / OB-Xa) style patches.
# Jupiter-8 flavour: 2 oscs on the "Curtis 3340" model, JP-8 LP 12/24 filter, Env 1 = amp, Env 2 = filter, optional sync / x-mod / arp.
# Oberheim flavour: 2 oscs on the "OB SEM" model, SM LP / BP / Notch / HP (SEM state-variable), PWM from LFO 1, big brass and strings.
C = "OB-JP"
JPM, OBM = "Curtis 3340", "OB SEM"
LPF = "JP-8 LP 24"; LP12 = "JP-8 LP 12"
PW1 = "Osc 1 Pulse Width"; PW2 = "Osc 2 Pulse Width"

def PP(name, desc, *parts, fe=0.0, vel=0.1, wheel=0.2, mods=(), macros=None, master=None):
    routes = list(mods)
    if fe: routes.append(("Env 2", F1, fe))
    if vel: routes.append(("Velocity", F1, vel))
    if wheel: routes.append(("Mod Wheel", F1, wheel))
    P(C, name, desc, *parts, mods=routes, macros=macros or [BRIGHT(0.3), ("Reso", [(R1, 0.3)]), ("Release", [("Env 1 Release", 0.3)])], master=master)

def sync3(): return osc(3, sine=0.8, level=0)

# ================================================================ JUPITER-8
PP("Save A Prayer Arp", "Duran Duran-style rising arpeggio: two detuned saws, open filter, dotted echoes and a soft hall. Hold a chord.",
   osc(1, saw=0.8, model=JPM, level=0.5), osc(2, saw=0.7, model=JPM, fine=7, level=0.45), env(1, 1, 250, 0.4, 220), env(2, 1, 250, 0.2, 200),
   flt(1, LPF, 3600, 0.12, 0, 0.5), arp("Up", "1/16", 2, 0.6), chorus(1, 0.35), delay(STEREO, 0.25, 0.4, 0.5, "1/8D"), reverb(HALL, 0.2, 2.4), fe=0.15)
PP("Hungry Wolf Arp", "Driving up-and-down 16th arp with a saw/pulse pair and a quick filter pump. Rio-era dance floor.",
   osc(1, saw=0.8, model=JPM, level=0.5), osc(2, pulse=0.7, pw=0.4, model=JPM, fine=-6, level=0.4), env(1, 0, 180, 0.3, 120), env(2, 0, 150, 0.1, 100),
   flt(1, LPF, 1600, 0.25, 0, 0.5), arp("Up / Down", "1/16", 2, 0.5), chorus(0, 0.3), delay(STEREO, 0.15, 0.3, 0.45, "1/8"), fe=0.3)
PP("Take On Me Riff", "Bright, bouncy detuned-saw riff voice: fast pluck on the filter, light echo. Play it high and fast.",
   osc(1, saw=0.8, model=JPM, level=0.5), osc(2, saw=0.75, model=JPM, fine=9, octave=1, level=0.3), env(1, 0, 260, 0.55, 140), env(2, 0, 200, 0.3, 140),
   flt(1, LPF, 2800, 0.15, 0, 0.6), chorus(1, 0.35), delay(STEREO, 0.18, 0.3, 0.5, "1/8D"), fe=0.2)
PP("Jupiter Strings", "The classic Jupiter-8 string pad: two detuned saws, slow attack, chorus II. Warm and huge.",
   osc(1, saw=0.8, model=JPM, level=0.5), osc(2, saw=0.8, model=JPM, fine=10, level=0.5), env(1, 380, 400, 0.9, 700), env(2, 300, 600, 0.6, 600),
   flt(1, LP12, 2400, 0.05, 0, 0.5), chorus(1, 0.55), reverb(HALL, 0.25, 3), fe=0.15, vel=0.05)
PP("Jupiter Brass", "Punchy poly brass: saws an octave apart swell into a bright filter. Stabs or held chords.",
   osc(1, saw=0.8, model=JPM, level=0.5), osc(2, saw=0.8, model=JPM, fine=8, octave=-1, level=0.5), env(1, 40, 300, 0.8, 160), env(2, 70, 400, 0.4, 200),
   flt(1, LPF, 700, 0.12, 0, 0.5), chorus(0, 0.3), reverb(PLATE, 0.15, 1.6), fe=0.38)
PP("Sync Scream", "Osc 2 hard-synced to a silent Osc 3 and swept by the filter envelope: the cutting Jupiter sync lead.",
   osc(1, saw=0.8, model=JPM, octave=-1, level=0.3), osc(2, saw=0.8, model=JPM, level=0.65), sync3(), {"osc2_sync": "on"}, voice("Legato", 40),
   env(1, 2, 0, 1, 200), env(2, 0.5, 700, 0.3, 250), flt(1, LPF, 4500, 0.15, 0, 0.4), delay(PINGPONG, 0.2, 0.38, 0.45, "1/8D"), reverb(PLATE, 0.15, 1.6),
   mods=[("Env 2", "Osc 2 Pitch Sweep", 0.28), ("Mod Wheel", "Osc 2 Pitch Sweep", 0.2)], fe=0.1, wheel=0.0,
   macros=[("Sweep", [("Osc 2 Pitch Sweep", 0.25)]), BRIGHT(0.2), ("Glide", [("Env 2 Decay", 0.3)])])
PP("Xmod Bell Keys", "Cross-modulated sines with a falling index: glassy, clangorous keys. Classic Jupiter metal tones.",
   osc(1, saw=None), osc(2, sine=0.85, model=JPM, level=0.8), osc(3, sine=0.8, octave=1, level=0), {"osc2_xmod": 0.22},
   env(1, 0, 1400, 0, 1500), env(2, 0, 700, 0, 500), flt(1, LP12, 9000, 0, 0, 0.5), delay(PINGPONG, 0.18, 0.4, 0.5, "1/8D"), reverb(PLATE, 0.28, 3),
   mods=[("Env 2", "Osc 2 X-Mod", 0.4), ("Velocity", "Osc 2 X-Mod", 0.15)], vel=0, wheel=0,
   macros=[("Metal", [("Osc 2 X-Mod", 0.3)]), ("Decay", [("Env 1 Decay", 0.3)]), ("Tone", [(F1, 0.2)])])
PP("Jupiter Bass", "Fat Jupiter bass: saw plus pulse an octave down, 24 dB filter with a snappy envelope.",
   osc(1, saw=0.8, model=JPM, octave=-1, level=0.6), osc(2, pulse=0.8, pw=0.5, model=JPM, octave=-1, fine=5, level=0.5), env(1, 0, 500, 0.7, 90), env(2, 0, 300, 0.1, 100),
   flt(1, LPF, 200, 0.3, 0.1, 0.5), fe=0.4, macros=[BRIGHT(0.3), ("Reso", [(R1, 0.3)]), ("Pluck", [("Env 2 Decay", -0.2)])])
PP("Moroder Pulse Bass", "Relentless octave-pulse sequencer bass with the arp: a Giorgio-style Euro-disco engine.",
   osc(1, pulse=0.85, pw=0.5, model=JPM, level=0.6), osc(2, saw=0.6, model=JPM, level=0.3), env(1, 0, 130, 0.2, 60), env(2, 0, 120, 0.05, 60),
   flt(1, LPF, 450, 0.3, 0, 0.5), arp("Up", "1/16", 2, 0.45), fe=0.3, wheel=0.3)
PP("Neon Pad", "Slow, wide, glowing pad: detuned saws, a filter that breathes open, drifts into a big hall.",
   osc(1, saw=0.8, model=JPM, level=0.5), osc(2, saw=0.8, model=JPM, fine=12, octave=-1, level=0.45), env(1, 900, 800, 0.9, 1400), env(2, 1200, 1500, 0.6, 1400),
   flt(1, LPF, 700, 0.15, 0, 0.4), lfo(1, "Sine", 0.12, trigger="Free"), chorus(1, 0.5), reverb(VHALL, 0.4, 6), fe=0.3,
   mods=[("LFO 1", F1, 0.06)])
PP("Jupiter Choir", "Pulse-wave voices with slow swell and a vowel-ish low-pass: the Jupiter 'aah'.",
   osc(1, pulse=0.8, pw=0.5, model=JPM, level=0.5), osc(2, pulse=0.75, pw=0.35, model=JPM, fine=8, level=0.45), env(1, 450, 500, 0.9, 800), env(2, 500, 800, 0.6, 700),
   flt(1, LP12, 1100, 0.2, 0, 0.5), lfo(1, "Smooth Random", 0.4, trigger="Free"), chorus(0, 0.4), reverb(HALL, 0.3, 3.5), fe=0.2,
   mods=[("LFO 1", PW1, 0.1), ("LFO 1", PW2, -0.1)])
PP("Don't You Want Lead", "Smooth PWM-ish monosynth lead for sing-along hooks, with delayed vibrato and a touch of delay.",
   osc(1, pulse=0.8, pw=0.4, model=JPM, level=0.55), osc(2, saw=0.7, model=JPM, fine=6, level=0.35), voice("Legato", 40), env(1, 6, 0, 1, 220), env(2, 20, 400, 0.6, 200),
   flt(1, LPF, 2800, 0.15, 0, 0.5), lfo(1, "Sine", 5.2, delay=400, fade=700), delay(STEREO, 0.2, 0.35, 0.4, "1/8D"), reverb(PLATE, 0.15, 1.8),
   mods=[("LFO 1", "Voice Pitch", 0.004), ("Mod Wheel", "LFO 1 Volume", 0.5)], fe=0.15)
PP("PWM Strings", "Pulse-width modulated strings: both pulses shimmer against a slow LFO. Gentle 80s film.",
   osc(1, pulse=0.8, pw=0.5, model=JPM, level=0.5), osc(2, pulse=0.8, pw=0.5, model=JPM, fine=6, level=0.5), env(1, 300, 400, 0.9, 600), env(2, 200, 500, 0.7, 500),
   flt(1, LP12, 2000, 0.1, 0, 0.5), lfo(1, "Triangle", 0.7, trigger="Free"), chorus(1, 0.5), reverb(HALL, 0.25, 3), fe=0.1,
   mods=[("LFO 1", PW1, 0.3), ("LFO 1", PW2, -0.3)], macros=[BRIGHT(0.25), ("PWM Speed", [("LFO 1 Rate", 0.3)]), ("Attack", [("Env 1 Attack", 0.3)])])
PP("Pluck Sequence", "Short, bright detuned pluck for sequences and arps: tight envelope, ping-pong echo.",
   osc(1, saw=0.8, model=JPM, level=0.5), osc(2, pulse=0.7, pw=0.3, model=JPM, fine=7, level=0.35), env(1, 0, 220, 0, 130), env(2, 0, 160, 0, 100),
   flt(1, LPF, 600, 0.25, 0, 0.6), arp("As Played", "1/16", 1, 0.4), delay(PINGPONG, 0.22, 0.4, 0.5, "1/8D"), reverb(ROOM, 0.12, 1.4), fe=0.4)
PP("Dance Stab", "Short resonant chord stab: two saws, quick filter drop, plate reverb. House and Italo.",
   osc(1, saw=0.8, model=JPM, level=0.5), osc(2, saw=0.8, model=JPM, fine=9, level=0.5), env(1, 0, 230, 0, 120), env(2, 0, 200, 0, 100),
   flt(1, LPF, 800, 0.35, 0, 0.5), chorus(1, 0.3), reverb(PLATE, 0.2, 1.8), fe=0.42)
PP("Computer Bleeps", "Random S&H cutoff steps over a 16th random arp: sci-fi data-stream bleeps.",
   osc(1, pulse=0.8, pw=0.3, model=JPM, level=0.5), osc(2, saw=0.6, model=JPM, octave=1, fine=3, level=0.3), env(1, 0, 90, 0, 60), env(2, 0, 80, 0, 60),
   flt(1, LPF, 1300, 0.45, 0, 0.5), arp("Random", "1/16", 3, 0.3), lfo(1, "S&H", 8, trigger="Free"), delay(PINGPONG, 0.25, 0.45, 0.5, "1/8D"),
   mods=[("LFO 1", F1, 0.15)], fe=0.2)
PP("Jet Sweep", "White noise plus saws swept through a slow envelope: the jet-flyby wash. Hold a chord.",
   osc(1, saw=0.6, model=JPM, level=0.3), osc(2, saw=0.6, model=JPM, fine=11, level=0.3), noise(1, "White", 0.5, tone=0.2), env(1, 1500, 1500, 0.8, 2000), env(2, 2500, 2000, 0.3, 2500),
   flt(1, LP12, 300, 0.45, 0, 0.3), reverb(VHALL, 0.35, 5), fe=0.55, wheel=0.3)
PP("Glide Lead", "Fat mono lead with portamento and a gently wah-ing filter. Slides between notes, 80s solo style.",
   osc(1, saw=0.8, model=JPM, level=0.45), osc(2, pulse=0.7, pw=0.45, model=JPM, fine=7, level=0.4), voice("Legato", 80), env(1, 5, 0, 1, 250), env(2, 40, 500, 0.5, 250),
   flt(1, LPF, 2200, 0.2, 0, 0.5), lfo(1, "Sine", 5, delay=500, fade=600), delay(STEREO, 0.2, 0.4, 0.4, "1/8D"), reverb(PLATE, 0.18, 2),
   mods=[("LFO 1", "Voice Pitch", 0.004), ("Mod Wheel", "LFO 1 Volume", 0.5)], fe=0.2,
   macros=[BRIGHT(0.3), ("Reso", [(R1, 0.3)]), ("Vibrato", [("LFO 1 Volume", 0.0)])])
PP("Sync Bass", "Sync-swept growling bass: osc 2 synced, the envelope sweeps its pitch as the note falls.",
   osc(1, saw=0.8, model=JPM, octave=-1, level=0.4), osc(2, saw=0.8, model=JPM, octave=-1, level=0.6), sync3(), {"osc2_sync": "on"}, voice("Mono", 0),
   env(1, 0, 500, 0.5, 80), env(2, 0, 280, 0.1, 100), flt(1, LPF, 900, 0.2, 0.2, 0.5),
   mods=[("Env 2", "Osc 2 Pitch Sweep", 0.24)], fe=0.2)
PP("Jupiter Glass Keys", "Triangle and sine with a touch of cross-mod: clean, glassy keys with a long tail.",
   osc(1, tri=0.8, model=JPM, level=0.5), osc(2, sine=0.8, model=JPM, octave=1, level=0.3), osc(3, sine=0.8, level=0), {"osc2_xmod": 0.08},
   env(1, 1, 1300, 0.1, 900), env(2, 0, 400, 0, 300), flt(1, LP12, 4500, 0.05, 0, 0.6), chorus(0, 0.35), reverb(PLATE, 0.25, 2.5), fe=0.2, vel=0.2)
PP("Cinematic Stack", "Octave-stacked saws with a slow bloom and delayed echoes: trailer-sized chords.",
   osc(1, saw=0.8, model=JPM, level=0.45), osc(2, saw=0.8, model=JPM, octave=1, fine=8, level=0.3), osc(3, saw=None), env(1, 600, 900, 0.85, 1800), env(2, 800, 1200, 0.5, 1800),
   flt(1, LPF, 900, 0.1, 0, 0.5), chorus(1, 0.4), delay(TAPE, 0.2, 0.45, 0.3, "1/4D"), reverb(VHALL, 0.4, 6), fe=0.3)
PP("Sunrise Arp", "Slow converging arpeggio with long gate and soaked tails. A sun coming up over the city.",
   osc(1, saw=0.7, model=JPM, level=0.45), osc(2, tri=0.7, model=JPM, octave=1, level=0.3), env(1, 4, 500, 0.5, 600), env(2, 2, 500, 0.3, 500),
   flt(1, LPF, 2200, 0.15, 0, 0.5), arp("Converge", "1/8", 2, 0.8), chorus(1, 0.4), delay(PINGPONG, 0.25, 0.45, 0.5, "1/8D"), reverb(HALL, 0.35, 4), fe=0.2)
PP("Sweep Pad Poly", "A slow LFO sweeps the filter back and forth over a four-saw pad: restless, spacious.",
   osc(1, saw=0.8, model=JPM, level=0.45), osc(2, saw=0.8, model=JPM, fine=13, level=0.45), env(1, 700, 600, 0.9, 1400), env(2, 500, 800, 0.7, 900),
   flt(1, LPF, 1000, 0.3, 0, 0.4), lfo(1, "Triangle", 0.18, trigger="Free"), chorus(1, 0.4), reverb(HALL, 0.35, 4.5), fe=0.15,
   mods=[("LFO 1", F1, 0.15)], macros=[BRIGHT(0.25), ("Sweep Speed", [("LFO 1 Rate", 0.3)]), ("Sweep Depth", [("LFO 1 Volume", 0.0)])])
# ================================================================ OBERHEIM
PP("OB Jump Brass", "The big Oberheim brass hit from Van Halen's Jump: two stacked saws, quick swell, heavy filter bloom.",
   osc(1, saw=0.8, model=OBM, level=0.5), osc(2, saw=0.8, model=OBM, fine=10, level=0.5), env(1, 25, 350, 0.8, 140), env(2, 45, 450, 0.5, 160),
   flt(1, "SM LP", 750, 0.12, 0.1, 0.5), chorus(0, 0.2), reverb(PLATE, 0.12, 1.4), fe=0.4)
PP("Jump Stab", "A shorter, harder fanfare stab: same two-saw OB sound with a snappier envelope and more bite.",
   osc(1, saw=0.8, model=OBM, level=0.5), osc(2, saw=0.8, model=OBM, fine=12, level=0.5), env(1, 8, 220, 0.2, 110), env(2, 10, 220, 0.1, 100),
   flt(1, "SM LP", 900, 0.18, 0.15, 0.5), reverb(PLATE, 0.12, 1.4), fe=0.42)
PP("1999 Hit", "Prince's 1999 synth: two pulses an octave apart, a strong filter envelope and a medium-rate LFO wobbling pitch, cutoff and pulse width around centre. Short release. Hold chords.",
   osc(1, pulse=0.8, pw=0.5, model=OBM, level=0.5), osc(2, pulse=0.8, pw=0.5, model=OBM, octave=1, fine=5, level=0.45), env(1, 8, 500, 0.75, 70), env(2, 10, 600, 0.35, 70),
   flt(1, "SM LP", 650, 0.22, 0.1, 0.5), lfo(1, "Triangle", 5.5, trigger="Free"), chorus(0, 0.25), reverb(PLATE, 0.14, 1.6), fe=0.45,
   mods=[("LFO 1", F1, 0.12), ("LFO 1", "Voice Pitch", 0.006), ("LFO 1", PW1, 0.25), ("LFO 1", PW2, 0.25), ("Mod Wheel", "LFO 1 Volume", 0.5)],
   macros=[BRIGHT(0.3), ("Wobble Speed", [("LFO 1 Rate", 0.3)]), ("Wobble Depth", [("LFO 1 Volume", 0.0)])], master=-12)
PP("Purple Pad", "Warm, slightly woozy chord pad with slow swell and PWM drift, in the Purple Rain mold.",
   osc(1, pulse=0.8, pw=0.45, model=OBM, level=0.5), osc(2, saw=0.8, model=OBM, fine=9, level=0.45), env(1, 450, 700, 0.9, 1100), env(2, 400, 900, 0.6, 900),
   flt(1, "SM LP", 1300, 0.12, 0, 0.5), lfo(1, "Triangle", 0.35, trigger="Free"), chorus(2, 0.4), reverb(HALL, 0.35, 4), fe=0.15,
   mods=[("LFO 1", PW1, 0.15)])
PP("Nineteen Bass", "Punchy funk-synth bass: pulse and saw, tight, no-nonsense. Play on the one.",
   osc(1, pulse=0.8, pw=0.5, model=OBM, octave=-1, level=0.6), osc(2, saw=0.8, model=OBM, octave=-1, fine=4, level=0.45), voice("Mono", 10),
   env(1, 0, 260, 0.6, 70), env(2, 0, 200, 0.1, 80), flt(1, "SM LP", 380, 0.2, 0.15, 0.5), fe=0.35)
PP("Corvette Brass", "Soft-attack brass line in the OB-Xa tradition: a slightly slower bloom, warm and a bit nasal.",
   osc(1, saw=0.8, model=OBM, level=0.5), osc(2, saw=0.8, model=OBM, fine=8, octave=-1, level=0.5), env(1, 60, 400, 0.85, 200), env(2, 100, 600, 0.5, 250),
   flt(1, "SM LP", 600, 0.15, 0.1, 0.5), chorus(0, 0.25), reverb(HALL, 0.15, 2), fe=0.4)
PP("Raspberry Lead", "Hard, honky mono lead: pulse plus a detuned saw, bandpass-ish nasal tone, fast glide.",
   osc(1, pulse=0.8, pw=0.3, model=OBM, level=0.55), osc(2, saw=0.8, model=OBM, fine=7, level=0.4), voice("Legato", 30), env(1, 2, 0, 1, 160), env(2, 15, 350, 0.6, 160),
   flt(1, "SM BP", 1800, 0.35, 0.15, 0.5), delay(STEREO, 0.15, 0.3, 0.4, "1/8D"), fe=0.2)
PP("Sawyer Growl", "Rush-style cutting, growling mono lead: octave-split saws with some filter drive and a long glide.",
   osc(1, saw=0.8, model=OBM, level=0.5), osc(2, saw=0.8, model=OBM, octave=-1, fine=5, level=0.5), voice("Legato", 90), env(1, 3, 0, 1, 180), env(2, 20, 400, 0.6, 200),
   flt(1, "SM LP", 1700, 0.3, 0.4, 0.5), lfo(1, "Sine", 5.4, delay=400, fade=600), delay(STEREO, 0.18, 0.35, 0.4, "1/8D"),
   mods=[("LFO 1", "Voice Pitch", 0.004), ("Mod Wheel", "LFO 1 Volume", 0.5)], fe=0.2)
PP("OB Strings", "Oberheim string ensemble: wide detuned saws with slow attack and a woolly chorus.",
   osc(1, saw=0.8, model=OBM, level=0.5), osc(2, saw=0.8, model=OBM, fine=11, level=0.5), env(1, 380, 500, 0.9, 800), env(2, 300, 700, 0.6, 700),
   flt(1, "SM LP", 2600, 0.08, 0, 0.5), chorus(2, 0.55), reverb(HALL, 0.25, 3), fe=0.12, vel=0.05)
PP("Slow Brass Swell", "A big, slow brass swell that blooms from dull to blazing. Epic film-score chords.",
   osc(1, saw=0.8, model=OBM, level=0.5), osc(2, saw=0.8, model=OBM, fine=9, octave=-1, level=0.5), env(1, 450, 900, 0.9, 900), env(2, 700, 900, 0.7, 900),
   flt(1, "SM LP", 380, 0.2, 0.1, 0.5), chorus(0, 0.25), reverb(VHALL, 0.35, 5), fe=0.55)
PP("PWM Warm Pad", "Wide, creamy pulse pad: PWM against an LFO phase-offset between oscillators. Thick and animated.",
   osc(1, pulse=0.8, pw=0.5, model=OBM, level=0.5), osc(2, pulse=0.8, pw=0.5, model=OBM, fine=6, level=0.5), env(1, 600, 700, 0.9, 1200), env(2, 500, 900, 0.6, 1000),
   flt(1, "SM LP", 1500, 0.1, 0, 0.5), lfo(1, "Triangle", 0.45, trigger="Free"), chorus(1, 0.45), reverb(HALL, 0.3, 3.5), fe=0.15,
   mods=[("LFO 1", PW1, 0.35), ("LFO 1", PW2, -0.3)], macros=[BRIGHT(0.25), ("PWM Speed", [("LFO 1 Rate", 0.3)]), ("Attack", [("Env 1 Attack", 0.3)])])
PP("Funk Pulse Bass", "Rubbery 70s-funk pulse bass: a closed lowpass and a sharp envelope. Slap-bass impressions.",
   osc(1, pulse=0.85, pw=0.35, model=OBM, octave=-1, level=0.65), osc(2, saw=0.6, model=OBM, octave=-1, level=0.3), voice("Mono", 10),
   env(1, 0, 220, 0.35, 60), env(2, 0, 150, 0.05, 60), flt(1, "SM LP", 300, 0.35, 0.15, 0.6), fe=0.45)
PP("Hit Me Stab", "A thick, slightly dirty poly stab with the bandpass out: punch for 80s pop and R&B.",
   osc(1, saw=0.8, model=OBM, level=0.5), osc(2, pulse=0.8, pw=0.4, model=OBM, fine=9, level=0.45), env(1, 0, 200, 0.15, 100), env(2, 0, 180, 0.05, 100),
   flt(1, "SM BP", 1400, 0.3, 0.1, 0.5), chorus(1, 0.25), reverb(PLATE, 0.15, 1.6), fe=0.35)
PP("Notch Sweep Pad", "The SEM notch filter and an LFO on cutoff make a swirly phaser-like sweep through a chord pad.",
   osc(1, saw=0.8, model=OBM, level=0.5), osc(2, saw=0.8, model=OBM, fine=8, level=0.5), env(1, 500, 600, 0.9, 1100), env(2, 400, 700, 0.7, 800),
   flt(1, "SM Notch", 1500, 0.3, 0, 0.5), lfo(1, "Sine", 0.22, trigger="Free"), chorus(1, 0.4), reverb(HALL, 0.3, 4), fe=0.1,
   mods=[("LFO 1", F1, 0.2)], macros=[BRIGHT(0.25), ("Sweep Speed", [("LFO 1 Rate", 0.3)]), ("Sweep Depth", [("LFO 1 Volume", 0.0)])])
PP("Wah Lead", "Mono lead with a bandpass sweep: an envelope-driven, vocal-ish wah that talks as you play.",
   osc(1, saw=0.8, model=OBM, level=0.5), osc(2, pulse=0.7, pw=0.45, model=OBM, fine=6, level=0.4), voice("Legato", 40), env(1, 4, 0, 1, 180), env(2, 60, 500, 0.4, 200),
   flt(1, "SM BP", 1000, 0.4, 0.1, 0.5), delay(STEREO, 0.18, 0.35, 0.4, "1/8D"), reverb(PLATE, 0.15, 1.8), fe=0.3)
PP("Solo Fire", "Rounded, powerful solo lead: stacked saws, mid cutoff, slow vibrato fade-in and warm echoes.",
   osc(1, saw=0.8, model=OBM, level=0.5), osc(2, saw=0.8, model=OBM, fine=8, level=0.45), voice("Legato", 60), env(1, 8, 0, 1, 260), env(2, 20, 400, 0.7, 250),
   flt(1, "SM LP", 2400, 0.25, 0.15, 0.5), lfo(1, "Sine", 5.3, delay=500, fade=800), delay(TAPE, 0.22, 0.4, 0.4, "1/8D"), reverb(HALL, 0.18, 2.4),
   mods=[("LFO 1", "Voice Pitch", 0.004), ("Mod Wheel", "LFO 1 Volume", 0.5)], fe=0.15)
PP("Moody Bass", "Smooth, dark sustained bass with a slow filter push: brooding 80s ballad low end.",
   osc(1, saw=0.8, model=OBM, octave=-1, level=0.6), osc(2, pulse=0.8, pw=0.5, model=OBM, octave=-1, fine=4, level=0.45), env(1, 4, 600, 0.85, 150), env(2, 10, 700, 0.5, 150),
   flt(1, "SM LP", 260, 0.2, 0.1, 0.5), chorus(0, 0.2), fe=0.3)
PP("OB Choir", "Soft pulse choir with a long attack and a lazy filter: vowel pads, angelic and a bit vintage.",
   osc(1, pulse=0.8, pw=0.5, model=OBM, level=0.5), osc(2, pulse=0.75, pw=0.4, model=OBM, fine=7, level=0.45), env(1, 500, 600, 0.9, 900), env(2, 600, 900, 0.5, 800),
   flt(1, "SM LP", 900, 0.2, 0, 0.5), lfo(1, "Smooth Random", 0.35, trigger="Free"), chorus(0, 0.45), reverb(HALL, 0.35, 4), fe=0.2,
   mods=[("LFO 1", PW1, 0.1)])
PP("Drive Pulse", "Pumping pulse chords for night driving: a locked pair of pulses, medium cutoff, tempo-synced delay.",
   osc(1, pulse=0.8, pw=0.45, model=OBM, level=0.5), osc(2, pulse=0.8, pw=0.3, model=OBM, fine=6, level=0.45), env(1, 3, 300, 0.7, 250), env(2, 4, 400, 0.4, 250),
   flt(1, "SM LP", 1000, 0.15, 0, 0.5), chorus(1, 0.3), delay(STEREO, 0.2, 0.35, 0.45, "1/8D"), fe=0.3)
PP("Pizz Pluck", "Dry, woody plucked synth: pulse and a touch of saw, short fall. Hooks and ostinatos.",
   osc(1, pulse=0.85, pw=0.25, model=OBM, level=0.55), osc(2, saw=0.5, model=OBM, octave=1, level=0.25), env(1, 0, 240, 0, 150), env(2, 0, 180, 0, 100),
   flt(1, "SM LP", 700, 0.2, 0, 0.6), reverb(ROOM, 0.12, 1.2), fe=0.4)
PP("Soft Keys", "Round, warm, understated keys: the Oberheim as a gentle electric piano substitute.",
   osc(1, tri=0.8, model=OBM, level=0.5), osc(2, pulse=0.6, pw=0.4, model=OBM, fine=4, level=0.3), env(1, 2, 900, 0.3, 300), env(2, 1, 600, 0.1, 250),
   flt(1, "SM LP", 1800, 0.08, 0, 0.7), chorus(0, 0.4), reverb(ROOM, 0.15, 1.6), fe=0.2, vel=0.2)
PP("Heat Wave Brass", "Brighter, funkier brass: faster swell, more resonance. Horns on a Friday night.",
   osc(1, saw=0.8, model=OBM, level=0.5), osc(2, saw=0.8, model=OBM, fine=11, level=0.5), env(1, 15, 300, 0.7, 110), env(2, 25, 300, 0.3, 120),
   flt(1, "SM LP", 900, 0.3, 0.2, 0.5), chorus(0, 0.2), reverb(PLATE, 0.1, 1.2), fe=0.42)
PP("Detroit Stack", "Wide, bright techno chord stack: saws and pulses, filter wide open with a punch of resonance.",
   osc(1, saw=0.8, model=OBM, level=0.45), osc(2, pulse=0.8, pw=0.5, model=OBM, fine=9, octave=1, level=0.35), env(1, 2, 250, 0.4, 200), env(2, 2, 200, 0.2, 200),
   flt(1, "SM LP", 1800, 0.35, 0.15, 0.5), chorus(1, 0.35), delay(PINGPONG, 0.2, 0.4, 0.45, "1/8D"), reverb(HALL, 0.2, 2), fe=0.25)
PP("Wide Unison Lead", "Three-voice unison saw lead on both oscillators: big, thick and slightly unstable. Anthemic.",
   osc(1, saw=0.8, model=OBM, unison=3, detune=12, spread=0.6, level=0.4), osc(2, saw=0.8, model=OBM, unison=3, detune=9, spread=0.6, fine=5, level=0.4),
   voice("Legato", 40), env(1, 4, 0, 1, 260), env(2, 20, 400, 0.7, 250), flt(1, "SM LP", 3000, 0.2, 0.15, 0.5), delay(PINGPONG, 0.2, 0.4, 0.45, "1/8D"), reverb(HALL, 0.2, 2.5), fe=0.15)
PP("OB Ladder Arp", "A rising 8th-note arp with a warm SEM filter and long feedback: tasteful, wide and rhythmic.",
   osc(1, saw=0.8, model=OBM, level=0.5), osc(2, pulse=0.7, pw=0.4, model=OBM, fine=7, level=0.4), env(1, 2, 260, 0.2, 200), env(2, 1, 220, 0.1, 180),
   flt(1, "SM LP", 1000, 0.25, 0.1, 0.5), arp("Up", "1/8", 3, 0.5), chorus(1, 0.3), delay(PINGPONG, 0.25, 0.45, 0.45, "1/8D"), reverb(HALL, 0.2, 2.5), fe=0.4)
PP("Dust Pad", "Dark, gritty pad with a low-pass and a touch of drive: Blade Runner ruins in the rain.",
   osc(1, saw=0.8, model=OBM, level=0.5), osc(2, pulse=0.7, pw=0.4, model=OBM, octave=-1, fine=6, level=0.5), env(1, 1100, 1200, 0.9, 1800), env(2, 1500, 1500, 0.6, 1800),
   flt(1, "SM LP", 450, 0.25, 0.3, 0.4), chorus(1, 0.4), reverb(VHALL, 0.45, 7), delay(TAPE, 0.2, 0.45, 0.3, "1/4D"), fe=0.4)
PP("Dream Wash", "Huge, bright shimmering pad: octave stacks, slow swell, an ocean of reverb. Eyes-closed chords.",
   osc(1, saw=0.8, model=OBM, level=0.4), osc(2, saw=0.8, model=OBM, octave=1, fine=8, level=0.3), env(1, 1300, 1200, 0.9, 2200), env(2, 1500, 1500, 0.8, 2000),
   flt(1, "SM LP", 1500, 0.1, 0, 0.5), chorus(2, 0.5), reverb(VHALL, 0.5, 8), fe=0.2)
