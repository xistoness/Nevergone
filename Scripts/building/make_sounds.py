# Synthesizes what the building's devices need and the project has no sound
# for. Runs with a normal Python (numpy), before build_actors.py:
# python Scripts/building/make_sounds.py
import os, wave
import numpy as np

SR = 44100
OUT = os.path.join(os.path.dirname(__file__), '..', '..', 'Saved', 'Automation', 'BuildingSounds')
os.makedirs(OUT, exist_ok=True)
rng = np.random.default_rng(19)

def t(sec): return np.arange(int(sec * SR)) / SR
def noise(sec): return rng.uniform(-1, 1, int(sec * SR))
def band(x, lo, hi):
    # Through the spectrum of the whole clip: what it gives back meets its own start.
    f = np.fft.rfft(x); fr = np.fft.rfftfreq(len(x), 1 / SR)
    return np.fft.irfft(f / (1 + (fr / hi) ** 6) * (1 - 1 / (1 + (fr / lo) ** 6)), len(x))
def save(name, x, peak, loop=False):
    x = x / np.abs(x).max() * peak
    if not loop: x[-400:] *= np.linspace(1, 0, 400)
    with wave.open(os.path.join(OUT, name + '.wav'), 'wb') as w:
        w.setnchannels(1); w.setsampwidth(2); w.setframerate(SR); w.writeframes((x * 32767).astype('<i2').tobytes())

def strokes(sec, rate, f, d):
    # One dull knock per stroke of the engine. Whole strokes in the clip, so that it loops.
    x = np.zeros(int(sec * SR)); n = round(sec * rate); k = int(.09 * SR); u = np.arange(k) / SR
    for i in range(n):
        a = int(i * len(x) / n); hit = (np.sin(2 * np.pi * f * u) + .5 * np.sin(2 * np.pi * f * 2.02 * u)) * np.exp(-u / d) * (1 if i % 2 else .82)
        idx = (a + np.arange(k)) % len(x); x[idx] += hit
    return x
# The generator running: a small engine and the air of its fan.
sec = 4.0
hum = strokes(sec, 24, 62, .022) + .35 * strokes(sec, 48, 190, .008) + .22 * band(noise(sec), 300, 2200)
save('GeneratorLoop', hum, .5, True)
# It starting: three pulls of the cord, and it catches.
sec = 2.6; x = np.zeros(int(sec * SR))
for at, n in ((.0, 5), (.6, 6), (1.2, 30)):
    for i in range(n):
        a = int((at + i * .048) * SR); k = min(int(.09 * SR), len(x) - a); u = np.arange(k) / SR
        x[a:a + k] += (np.sin(2 * np.pi * 70 * u) + .4 * np.sin(2 * np.pi * 210 * u)) * np.exp(-u / .02) * (.6 + .4 * i / n)
x += .25 * band(noise(sec), 400, 3000) * np.clip(t(sec) / 1.4, 0, 1)
save('GeneratorStart', x, .8)
# The radio between two stations: hiss that comes and goes, with a voice nobody makes out.
sec = 6.0; u = t(sec)
wave_ = lambda k, p: .5 + .5 * np.sin(2 * np.pi * k * u / sec + p)
voice = band(noise(sec), 350, 1400) * (wave_(19, 0) * wave_(31, 1) * wave_(7, 2)) ** 1.5
save('RadioLoop', .35 * band(noise(sec), 900, 5200) * (.6 + .4 * wave_(3, .5)) + 1.6 * voice + .06 * np.sin(2 * np.pi * 1000 * u) * wave_(2, 0) ** 6, .35, True)
# The radio coming on: a click and a howl that finds its station.
sec = 1.4; u = t(sec)
howl = np.sin(2 * np.pi * np.cumsum(700 + 900 * np.exp(-u / .25)) / SR) * np.exp(-u / .45)
click = np.zeros(len(u)); click[:300] = rng.uniform(-1, 1, 300) * np.linspace(1, 0, 300)
save('RadioStart', .5 * howl + click + .5 * band(noise(sec), 700, 4800), .7)
print('sounds:', len(os.listdir(OUT)))
