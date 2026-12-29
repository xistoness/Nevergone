# Synthesizes the provisional sounds of the strike. Runs with a normal Python
# (numpy), before build_assets.py: python Scripts/cycle/make_sounds.py
import os, wave
import numpy as np

SR = 44100
OUT = os.path.join(os.path.dirname(__file__), '..', '..', 'Saved', 'Automation', 'CycleSounds')
os.makedirs(OUT, exist_ok=True)
rng = np.random.default_rng(11)

def t(sec): return np.arange(int(sec * SR)) / SR
def noise(sec): return rng.uniform(-1, 1, int(sec * SR))
def band(x, lo, hi):
    f = np.fft.rfft(x); fr = np.fft.rfftfreq(len(x), 1 / SR)
    return np.fft.irfft(f / (1 + (fr / hi) ** 6) * (1 - 1 / (1 + (fr / lo) ** 6)), len(x))
def env(sec, attack, decay): return np.minimum(t(sec) / attack, 1) * np.exp(-np.maximum(t(sec) - attack, 0) / decay)
def save(name, x, peak):
    x = x / np.abs(x).max() * peak
    x[-200:] *= np.linspace(1, 0, 200)
    with wave.open(os.path.join(OUT, name + '.wav'), 'wb') as w:
        w.setnchannels(1); w.setsampwidth(2); w.setframerate(SR); w.writeframes((x * 32767).astype('<i2').tobytes())

# The arm through the air: a hiss that rises and falls.
sec = .32
swing = band(noise(sec), 500, 2600) * np.exp(-((t(sec) - .13) / .055) ** 2) + .5 * band(noise(sec), 250, 900) * np.exp(-((t(sec) - .16) / .07) ** 2)
save('StrikeSwing', swing, .35)
# Landing on a body: a low knock, a dull slap over it.
sec = .4
hit = np.sin(2 * np.pi * (70 * t(sec) + 60 * .03 * (1 - np.exp(-t(sec) / .03)))) * env(sec, .002, .07) + .8 * band(noise(sec), 180, 1400) * env(sec, .001, .03)
save('StrikeHit', hit, .85)
# What was in the hand giving way: a crack and pieces after it.
sec = .7
snap = band(noise(sec), 1200, 7000) * env(sec, .0008, .02) + .6 * band(noise(sec), 300, 1500) * env(sec, .001, .05)
for at, f in ((.09, 2400), (.15, 3100), (.24, 2700), (.33, 3600)):
    n = int(at * SR); k = len(snap) - n
    snap[n:] += .25 * np.sin(2 * np.pi * f * t(sec)[:k]) * np.exp(-t(sec)[:k] / .025)
save('ItemBreak', snap, .6)
# A crate that does not open: the padlock against its strap, four knocks dying out.
sec = .5
rattle = np.zeros(len(t(sec)))
for at, a in ((.0, 1), (.09, .8), (.17, .65), (.27, .4)):
    n = int(at * SR); k = len(rattle) - n; x = t(sec)[:k]
    rattle[n:] += a * (sum(np.sin(2 * np.pi * f * x) * np.exp(-x / d) for f, d in ((1850, .02), (2930, .014), (4310, .01))) * .4 + band(noise(sec), 700, 3500)[:k] * np.exp(-x / .012) + .7 * np.sin(2 * np.pi * 150 * x) * np.exp(-x / .025))
save('CrateLocked', rattle, .5)
# One that does: a click, the bolt, and the strap falling on the wood.
sec = .6
unlock = np.zeros(len(t(sec)))
for at, a, f in ((.0, .6, 3400), (.11, .9, 2100), (.3, 1, 900)):
    n = int(at * SR); k = len(unlock) - n; x = t(sec)[:k]
    unlock[n:] += a * (.5 * np.sin(2 * np.pi * f * x) * np.exp(-x / .018) + band(noise(sec), f * .4, f * 2)[:k] * np.exp(-x / .02))
save('CrateUnlock', unlock, .5)
print('sounds:', len(os.listdir(OUT)))
