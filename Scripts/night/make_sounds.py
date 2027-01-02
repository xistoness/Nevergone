# Synthesizes the sounds the project does not have. Runs with a normal Python
# (numpy), before build_assets.py: python Scripts/night/make_sounds.py
import os, wave
import numpy as np

SR = 44100
OUT = os.path.join(os.path.dirname(__file__), '..', '..', 'Saved', 'Automation', 'Sounds')
os.makedirs(OUT, exist_ok=True)
rng = np.random.default_rng(7)

def t(sec): return np.arange(int(sec * SR)) / SR
def noise(sec): return rng.uniform(-1, 1, int(sec * SR))
def band(x, lo, hi):
    f = np.fft.rfft(x); fr = np.fft.rfftfreq(len(x), 1 / SR)
    g = 1 / (1 + (fr / hi) ** 6) * (1 - 1 / (1 + (fr / max(lo, 1)) ** 6))
    return np.fft.irfft(f * g, len(x))
def env(sec, attack, decay): x = t(sec); return np.minimum(1, x / attack) * np.exp(-np.maximum(0, x - attack) / decay)
def tone(sec, f0, f1, curve=1.0):
    x = np.linspace(0, 1, int(sec * SR)); f = f0 + (f1 - f0) * x ** curve
    return np.sin(2 * np.pi * np.cumsum(f) / SR)
def place(total, parts):
    out = np.zeros(int(total * SR))
    for at, x in parts:
        i = int(at * SR); n = min(len(x), len(out) - i); out[i:i + n] += x[:n]
    return out
def tail(x, sec, wet, tone_hi=2500):
    # A dull outdoor echo: the dry sound convolved with decaying noise.
    ir = band(noise(sec), 80, tone_hi) * np.exp(-t(sec) * 5 / sec)
    n = len(x) + len(ir); y = np.fft.irfft(np.fft.rfft(x, n) * np.fft.rfft(ir, n), n)
    dry = np.zeros(n); dry[:len(x)] = x
    return dry + y / (np.abs(y).max() + 1e-9) * wet * np.abs(x).max()
def save(name, x, peak=0.9, drive=1.0):
    x = np.tanh(x / (np.abs(x).max() + 1e-9) * drive); x = x / np.abs(x).max() * peak
    n = min(400, len(x)); x[-n:] *= np.linspace(1, 0, n)
    with wave.open(os.path.join(OUT, name + '.wav'), 'wb') as w:
        w.setnchannels(1); w.setsampwidth(2); w.setframerate(SR); w.writeframes((x * 32767).astype('<i2').tobytes())

def shot(crack, body, low, sec, echo):
    x = band(noise(sec), 700, 9000) * env(sec, .0004, crack) + band(noise(sec), 120, 1400) * env(sec, .001, body) * 1.4 \
        + tone(sec, low * 2.4, low, .3) * env(sec, .001, body * 1.5) * 1.2
    return tail(x, echo, .32)
save('PistolFire', shot(.012, .045, 75, .35, .9), .8, 2.5)
save('ShotgunFire', shot(.022, .11, 48, .6, 1.5), .95, 3.2)
save('TurretFire', shot(.014, .05, 58, .22, .5), .8, 2.8)

def click(f, d, sec=.09): return band(noise(sec), f * .6, f * 1.6) * env(sec, .0005, d) + np.sin(2 * np.pi * f * t(sec)) * env(sec, .0005, d * .8) * .5
save('DryFire', click(2600, .008), .4)
save('PistolReload', place(1.3, [(.05, click(1500, .012)), (.12, click(800, .02)), (.7, click(1100, .02)), (.95, click(2100, .012)), (1.05, click(1500, .02))]), .5)
save('ShotgunReload', place(2.6, [(.1 + i * .42, np.concatenate([click(900, .02), click(650, .03)])) for i in range(4)] + [(1.95, click(1300, .03)), (2.12, click(850, .04))]), .55)
save('WeaponSwap', place(.35, [(0, band(noise(.2), 300, 2500) * env(.2, .05, .05) * .5), (.18, click(1200, .015))]), .35)

def thud(f, d, sec=.4): return tone(sec, f * 1.8, f, .25) * env(sec, .001, d) + band(noise(sec), 200, 2200) * env(sec, .0008, d * .3) * .9
save('BarrierHit', place(.5, [(0, thud(95, .06)), (.03, band(noise(.3), 700, 3500) * env(.3, .001, .03) * .5)]), .8, 1.8)
save('BruteHit', tail(place(.9, [(0, thud(48, .16, .8) * 1.5), (.04, band(noise(.5), 150, 1800) * env(.5, .001, .1))]), .7, .3), .95, 2.5)
save('BruteStep', thud(42, .09, .45), .7, 1.6)
save('Hammer', place(.3, [(0, thud(210, .03, .25)), (0, np.sin(2 * np.pi * 2350 * t(.25)) * env(.25, .0005, .035) * .35)]), .55, 1.4)
# Wood under load: a slow train of tiny cracks sliding in pitch.
crk = [(p, band(noise(.05), 300 + 500 * p, 1200 + 700 * p) * env(.05, .0005, .008) * rng.uniform(.4, 1)) for p in np.cumsum(rng.uniform(.006, .05, 34)) if p < 1.1]
save('BarrierCreak', tail(place(1.3, crk), .35, .5), .75, 1.6)
save('Trap', place(.5, [(0, click(3100, .05, .4)), (.01, click(1900, .06, .4)), (.04, band(noise(.3), 150, 900) * env(.3, .004, .05))]), .6, 1.4)
save('Detonator', place(.6, [(0, click(900, .03)), (.12, np.sign(np.sin(2 * np.pi * 1250 * t(.09))) * .3), (.3, np.sign(np.sin(2 * np.pi * 1250 * t(.09))) * .3)]), .5)
save('Explosion', tail(band(noise(1.6), 20, 900) * env(1.6, .003, .28) + tone(1.6, 95, 26, .4) * env(1.6, .002, .4) * 1.6 + band(noise(1.6), 900, 7000) * env(1.6, .0005, .05), 2.6, .45, 900), .98, 4)
save('Overheat', band(noise(1.4), 2500, 9000) * env(1.4, .04, .45), .4)
save('Bite', place(.7, [(p, band(noise(.09), 250, 2600) * env(.09, .001, .018)) for p in (0, .05, .13, .19, .33, .38)] + [(0, thud(80, .05) * .6)]), .85, 2)

def voice(sec, pitch, formants, rough, breath):
    # Harmonics of a wavering throat through moving formants.
    n = int(sec * SR); x = np.linspace(0, 1, n)
    f0 = np.interp(x, *zip(*pitch)) * (1 + .012 * np.sin(2 * np.pi * 6.3 * t(sec))[:n] + rough * band(rng.uniform(-1, 1, n), 5, 70) * 3)
    ph = 2 * np.pi * np.cumsum(f0) / SR; out = np.zeros(n)
    for h in range(1, 26):
        f = f0 * h; g = sum(a / (1 + ((f - c) / b) ** 2) for c, b, a in formants)
        out += np.sin(ph * h + h) * g / h ** .35
    return out + band(rng.uniform(-1, 1, n), 1200, 7000) * breath
sc = voice(1.7, [(0, 420), (.08, 760), (.45, 880), (.8, 700), (1, 430)], [(950, 160, 1), (1500, 220, .8), (3100, 420, .7)], .09, .35)
sc *= np.interp(np.linspace(0, 1, len(sc)), [0, .04, .7, 1], [0, 1, .85, 0])
save('VictimScream', tail(sc, 1.1, .3), .95, 2.6)
save('Victory', sum(np.sin(2 * np.pi * f * t(5)) * np.interp(t(5), [0, 1.2 + i * .3, 3.2, 5], [0, .5, .4, 0]) for i, f in enumerate((130.8, 196, 261.6, 329.6, 392))), .4)
save('Defeat', sum(np.sin(2 * np.pi * f * t(5)) * np.interp(t(5), [0, .4, 2, 5], [0, .6, .5, 0]) for f in (49, 51.9, 73.4, 77.8)) + band(noise(5), 30, 160) * .4 * np.interp(t(5), [0, 1, 5], [0, 1, 0]), .6)
# An order over: two notes up when done, one falling when dropped, a double buzz when there is no way.
def note(f, sec, d): return (np.sin(2 * np.pi * f * t(sec)) + .3 * np.sin(4 * np.pi * f * t(sec))) * env(sec, .004, d)
save('OrderDone', place(.45, [(0, note(660, .2, .06)), (.11, note(990, .32, .09))]), .4)
save('OrderCancelled', tone(.35, 520, 300, .2) * env(.35, .006, .1), .35)
save('OrderImpossible', place(.4, [(p, np.sign(np.sin(2 * np.pi * 150 * t(.12))) * env(.12, .003, .07)) for p in (0, .16)]), .3)
print('sounds:', len(os.listdir(OUT)))

# --- The rifle and the SMG. Last: the noise of the ones above stays as it was ---
save('RifleFire', shot(.016, .085, 60, .55, 2.0), .92, 3.0)
save('SMGFire', shot(.009, .03, 92, .2, .5), .72, 2.4)
save('RifleReload', place(3.1, [(.15, click(1700, .012)), (.4, click(900, .03))] + [(.85 + i * .32, click(1250, .02)) for i in range(5)] + [(2.6, click(1000, .03)), (2.85, click(1900, .014))]), .5)
save('SMGReload', place(1.9, [(.2, click(1300, .014)), (.35, click(700, .025)), (1.1, click(950, .025)), (1.5, click(1900, .012)), (1.62, click(1400, .02))]), .5)
