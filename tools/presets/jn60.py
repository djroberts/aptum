# JN-60 category (exec'd by gen.py): a Juno-style subset of Aptum.
# Rules: Osc 1 only (saw + pulse, Juno DCO model), Sub 1 (pulse or saw, Juno DCO model), one envelope (Env 1 drives
# amp AND, via the mod matrix, filter 1 cutoff), one JN LP filter, chorus I / II / I+II plus the odd delay or reverb.
# "Gate" patches use Env 1 as a pure gate (attack 0, sustain 1) with a static filter. No LFOs, no second osc.

C = "JN-60"

def J(saw=0.8, pulse=None, pw=0.5, sublvl=0.0, subwave="Pulse", level=0.7, **kw):
    d = osc(1, saw=saw, pulse=pulse, pw=pw, model="Juno DCO", level=level, **kw)
    if sublvl: d.update(sub(1, subwave, sublvl, model="Juno DCO"))
    return d

def JP(name, desc, *parts, env_amt=0.0, vel=0.1, wheel=0.2, macros=None, mods=(), master=None):
    routes = list(mods)
    if env_amt: routes.append(("Env 1", F1, env_amt))
    if vel: routes.append(("Velocity", F1, vel))
    if wheel: routes.append(("Mod Wheel", F1, wheel))
    P(C, name, desc, *parts, mods=routes, macros=macros or [BRIGHT(0.3), ("Reso", [(R1, 0.3)]), ("Sub", [("Sub 1 Level", 0.3)])], master=master)

# ------------------------------------------------------------------ bass
JP("Sweet Dreams Bass", "Eurythmics-style 80s synth bass: saw with a square sub, tight filter pluck, no frills.",
   J(0.8, sublvl=0.6), env(1, 0, 260, 0.35, 70), flt(1, "JN LP", 260, 0.3, 0, 0.5), chorus(0, 0.2), env_amt=0.32)
JP("Blue Monday Bass", "Relentless pulse bass in the spirit of New Order: narrow pulse, saw sub, short and punchy.",
   J(None, 0.85, pw=0.3, sublvl=0.5, subwave="Saw"), env(1, 0, 180, 0.1, 50), flt(1, "JN LP", 320, 0.2, 0, 0.5), delay(STEREO, 0.12, 0.25, 0.4, "1/8"), env_amt=0.3)
JP("Silence Bass", "Long, smooth sustained saw bass with a square sub. The Depeche-style walking line.",
   J(0.8, sublvl=0.55), env(1, 2, 700, 0.8, 90), flt(1, "JN LP", 380, 0.15, 0, 0.5), chorus(0, 0.25), env_amt=0.2)
JP("Acid Juno Bass", "A Juno does acid: high resonance, quick snap and a short glide. Overlap notes to slide.",
   J(0.8, sublvl=0.3), voice("Legato", 60), env(1, 0, 320, 0.1, 80), flt(1, "JN LP", 250, 0.85, 0.2, 0.3), env_amt=0.45,
   macros=[("Cutoff", [(F1, 0.35)]), ("Reso", [(R1, 0.2)]), ("Sub", [("Sub 1 Level", 0.3)])])
JP("Stranger Bass", "Brooding saw and pulse drone bass with a slow-opening filter. Night-time synth scores.",
   J(0.7, 0.6, pw=0.45, sublvl=0.6), env(1, 80, 1500, 0.85, 300), flt(1, "JN LP", 220, 0.25, 0, 0.5), chorus(2, 0.3), env_amt=0.35)
JP("Gate Pulse Bass", "Pure gate: square and sub hold at a fixed filter. On/off pumping basslines.",
   J(None, 0.85, pw=0.5, sublvl=0.6), env(1, 0, 0, 1, 25), flt(1, "JN LP", 650, 0.15, 0, 0.5), vel=0.1, wheel=0.3)
# ------------------------------------------------------------------ leads
JP("Axel F Lead", "Bright, plucky mono lead in the spirit of the Beverly Hills Cop theme: saw plus pulse, chorus II.",
   J(0.7, 0.6, pw=0.35), voice("Mono", 20), env(1, 0, 400, 0.65, 120), flt(1, "JN LP", 1800, 0.2, 0, 0.5), chorus(1, 0.5), delay(STEREO, 0.15, 0.3, 0.4, "1/8D"), env_amt=0.2,
   macros=[BRIGHT(0.3), ("Reso", [(R1, 0.3)]), ("Width", [("Osc 1 Pulse Width", 0.2)])])
JP("Riff Lead", "Bright, singing riff lead with a touch of glide. Pop hooks from the 80s.",
   J(0.8, 0.4, pw=0.4), voice("Legato", 45), env(1, 3, 0, 1, 180), flt(1, "JN LP", 3400, 0.18, 0, 0.5), chorus(1, 0.45), delay(PINGPONG, 0.2, 0.35, 0.45, "1/8D"), reverb(PLATE, 0.12, 1.6), wheel=0.25)
JP("Oxygene Lead", "Soft, rounded pulse lead in the spirit of Jarre: low cutoff, slow attack, a big wash of space.",
   J(None, 0.85, pw=0.5), voice("Legato", 80), env(1, 25, 0, 1, 350), flt(1, "JN LP", 1500, 0.12, 0, 0.5), chorus(0, 0.4), delay(TAPE, 0.25, 0.45, 0.35, "1/4D"), reverb(HALL, 0.28, 3.5), vel=0.12)
JP("Drive Lead", "Neon highway lead: saw and pulse, resonant and open, with ping-pong echoes and a plate.",
   J(0.8, 0.5, pw=0.3, sublvl=0.25), voice("Legato", 30), env(1, 2, 0, 1, 250), flt(1, "JN LP", 4200, 0.3, 0, 0.5), chorus(2, 0.4), delay(PINGPONG, 0.22, 0.4, 0.5, "1/8D"), reverb(PLATE, 0.18, 2))
JP("Chariots Pulse Lead", "Warm, vowel-ish square lead with slow attack and long release. Cinematic solos.",
   J(None, 0.9, pw=0.45), voice("Legato", 90), env(1, 60, 0, 1, 500), flt(1, "JN LP", 1100, 0.2, 0, 0.5), chorus(0, 0.35), reverb(VHALL, 0.3, 4.5), env_amt=0.15)
# ------------------------------------------------------------------ pads and strings
JP("Running Up Pad", "Widescreen saw pad in the spirit of Kate Bush: slow swell, warm filter, I+II chorus and a hall.",
   J(0.8, 0.25, pw=0.5, sublvl=0.25), env(1, 700, 800, 0.9, 900), flt(1, "JN LP", 900, 0.12, 0, 0.4), chorus(2, 0.55), reverb(HALL, 0.3, 3.5), env_amt=0.25,
   macros=[BRIGHT(0.3), ("Attack", [("Env 1 Attack", 0.3)]), ("Release", [("Env 1 Release", 0.3)])])
JP("Rule The World Pad", "Warm, full chord pad with a gentle filter swell: Tears-for-Fears-style washes.",
   J(0.8, 0.3, pw=0.4), env(1, 400, 600, 0.85, 700), flt(1, "JN LP", 1100, 0.1, 0, 0.4), chorus(1, 0.5), reverb(HALL, 0.22, 3), env_amt=0.22)
JP("Don't You Want Strings", "Synth-string stack with chorus I+II: slow-ish attack, soft sustain, pure 80s ensemble.",
   J(0.8, sublvl=0.2), env(1, 220, 400, 0.9, 450), flt(1, "JN LP", 2200, 0.05, 0, 0.5), chorus(2, 0.6), env_amt=0.1)
JP("Juno Strings Ensemble", "The classic Juno ensemble: saw only, chorus I+II drenching the whole chord.",
   J(0.9), env(1, 280, 0, 1, 600), flt(1, "JN LP", 3000, 0.05, 0, 0.5), chorus(2, 0.7), vel=0.05)
JP("Blade Runner Wash", "Dark, slow, enormous: low-cutoff saw wash, vintage hall, long tails. Rain on neon.",
   J(0.8, 0.4, pw=0.5, sublvl=0.4), env(1, 1400, 1500, 0.85, 2000), flt(1, "JN LP", 500, 0.2, 0, 0.3), chorus(2, 0.45), reverb(VHALL, 0.45, 7), env_amt=0.3)
JP("Aah Choir", "Pulse-based vocal pad: closed filter and a mellow swell, a sampler-less 'choir'.",
   J(None, 0.85, pw=0.5, sublvl=0.15), env(1, 350, 500, 0.9, 700), flt(1, "JN LP", 800, 0.2, 0, 0.5), chorus(0, 0.5), reverb(HALL, 0.28, 3), env_amt=0.15)
JP("Countdown Brass", "Big stacked saw/pulse brass with a punchy swell: epic stadium stabs and held chords.",
   J(0.8, 0.5, pw=0.5, sublvl=0.35), env(1, 90, 400, 0.8, 200), flt(1, "JN LP", 650, 0.12, 0, 0.5), chorus(1, 0.4), reverb(HALL, 0.15, 2), env_amt=0.38)
JP("JN Jump Brass", "Fanfare brass stabs in the spirit of Van Halen: fast attack, filter bloom, sharp release.",
   J(0.85, 0.5, pw=0.4, sublvl=0.3), env(1, 25, 300, 0.7, 120), flt(1, "JN LP", 700, 0.15, 0, 0.5), chorus(0, 0.3), reverb(PLATE, 0.1, 1.2), env_amt=0.35)
# ------------------------------------------------------------------ keys, plucks, stabs
JP("Africa Marimba", "Hollow pulse marimba plucks with a tight delay: a quick 80s tuned-percussion loop.",
   J(None, 0.9, pw=0.2), env(1, 0, 260, 0, 160), flt(1, "JN LP", 900, 0.1, 0, 0.7), delay(STEREO, 0.2, 0.35, 0.4, "1/8D"), reverb(ROOM, 0.15, 1.2), env_amt=0.3)
JP("Popcorn Pluck", "Bouncy, short pulse pluck: the bleepy, cheeky hook sound.",
   J(None, 0.9, pw=0.3), env(1, 0, 130, 0, 80), flt(1, "JN LP", 1600, 0.1, 0, 0.6), chorus(0, 0.25), env_amt=0.1)
JP("Rio Pluck", "Glossy 80s pop pluck: saw/pulse with a quick filter ping and shimmering chorus.",
   J(0.7, 0.5, pw=0.35), env(1, 0, 350, 0, 220), flt(1, "JN LP", 700, 0.25, 0, 0.6), chorus(1, 0.5), delay(STEREO, 0.15, 0.3, 0.45, "1/8D"), env_amt=0.3)
JP("Smooth Keys", "Mellow electric-piano-ish keys: low pulse width, soft decay, light chorus I. Quiet-storm chords.",
   J(None, 0.85, pw=0.4, sublvl=0.15), env(1, 2, 900, 0.3, 280), flt(1, "JN LP", 1000, 0.08, 0, 0.7), chorus(0, 0.4), reverb(ROOM, 0.12, 1.6), env_amt=0.22, vel=0.2)
JP("Pop Stab", "Short, bright chord stab: saw plus pulse, fast decay, big chorus. Italo and house hits.",
   J(0.8, 0.6, pw=0.45, sublvl=0.25), env(1, 0, 240, 0, 110), flt(1, "JN LP", 800, 0.2, 0, 0.5), chorus(1, 0.5), reverb(PLATE, 0.15, 1.5), env_amt=0.4)
JP("Rave Stab", "Hard-hitting stab with the resonance up and a rinse of reverb. Hands in the air.",
   J(0.8, 0.5, pw=0.5, sublvl=0.4), env(1, 0, 180, 0.1, 90), flt(1, "JN LP", 1200, 0.55, 0, 0.5), chorus(0, 0.3), reverb(HALL, 0.22, 2.2), env_amt=0.35)
JP("Glass Bell Pulse", "Very narrow pulse width turned into thin, glassy bells; long delay and plate.",
   J(None, 0.9, pw=0.1), env(1, 0, 900, 0, 1200), flt(1, "JN LP", 2600, 0.15, 0, 0.8), chorus(1, 0.35), delay(PINGPONG, 0.22, 0.4, 0.5, "1/8D"), reverb(PLATE, 0.3, 3), env_amt=0.2)
# ------------------------------------------------------------------ gate, blips, fx
JP("Trance Gate Pad", "Env 1 as a pure gate, chopped by a synced tremolo (square, 1/16): the classic gated-pad sound.",
   J(0.8, 0.4, pw=0.5, sublvl=0.2), env(1, 0, 0, 1, 30), flt(1, "JN LP", 2200, 0.15, 0, 0.5), trem(4.5, 1.0, 1.0, "1/16", wave=2), chorus(2, 0.4), reverb(HALL, 0.15, 2), vel=0.05, wheel=0.3)
JP("Gate Organ", "Gate on/off pulse organ with sub: constant volume, no envelope, just keys and chorus.",
   J(None, 0.85, pw=0.5, sublvl=0.35, subwave="Pulse"), env(1, 0, 0, 1, 15), flt(1, "JN LP", 3000, 0.05, 0, 0.5), chorus(1, 0.45), vel=0.0, wheel=0.25)
JP("Numbers Blip", "Kraftwerk-style staccato blip: tiny pulse bleeps with a metallic echo.",
   J(None, 0.9, pw=0.25), env(1, 0, 70, 0, 40), flt(1, "JN LP", 2800, 0.25, 0, 0.6), delay(STEREO, 0.25, 0.4, 0.5, "1/8"), env_amt=0.15)
JP("Pew Zap", "Laser zap: the envelope sweeps the pitch down fast while the filter closes. Sci-fi FX.",
   J(0.8, 0.4, pw=0.5), env(1, 0, 220, 0, 160), flt(1, "JN LP", 1500, 0.55, 0, 0.0), delay(PINGPONG, 0.2, 0.4, 0.5, "1/8D"),
   mods=[("Env 1", "Voice Pitch", 0.25)], env_amt=0.25,
   macros=[("Pitch Drop", [("Env 1 Decay", 0.3)]), BRIGHT(0.3), ("Reso", [(R1, 0.3)])])
