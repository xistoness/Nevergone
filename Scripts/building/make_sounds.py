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

# --- The building itself ---
# Wind through what is broken: low air that rises and falls.
sec = 12.0; u = t(sec); wave_ = lambda k, p: .5 + .5 * np.sin(2 * np.pi * k * u / sec + p)
gust = .35 + .65 * wave_(1, 0) * wave_(2, 1.3)
save('WindLoop', band(noise(sec), 60, 420) * gust + .22 * band(noise(sec), 420, 900) * gust ** 3, .4, True)
# Water that drips, never at the same time twice in a row.
sec = 9.0; x = np.zeros(int(sec * SR))
for at, f in ((.3, 1250), (1.9, 1180), (3.2, 1320), (3.42, 900), (5.6, 1220), (7.1, 1290), (7.9, 1150)):
    a = int(at * SR); k = int(.12 * SR); v = np.arange(k) / SR
    x[a:a + k] += np.sin(2 * np.pi * np.cumsum(f + 500 * np.exp(-v / .012)) / SR) * np.exp(-v / .022)
save('DripLoop', x + .004 * band(noise(sec), 500, 4000), .5, True)
# Wood and plaster that settle.
for i, (sec, f, n) in enumerate(((1.5, 210, 26), (2.1, 150, 34), (1.1, 290, 18)), 1):
    x = np.zeros(int(sec * SR)); at = np.cumsum(rng.uniform(.4, 1.6, n)); at = at / at[-1] * (sec - .2)
    for a_ in at:
        a = int(a_ * SR); k = int(.05 * SR); v = np.arange(k) / SR; g = f * rng.uniform(.85, 1.2)
        x[a:a + k] += (np.sin(2 * np.pi * g * v) + .5 * np.sin(2 * np.pi * g * 2.7 * v)) * np.exp(-v / .009) * rng.uniform(.3, 1)
    save('Creak%d' % i, band(x, 90, 2600), .5)
# Somebody on the floor who still breathes: in, a rattle, and out.
sec = 5.2; u = t(sec); breath = np.zeros(len(u))
for at, d, p in ((.2, 1.3, .7), (2.0, 1.9, 1.0)):
    v = (u - at) / d; breath += p * np.where((v > 0) & (v < 1), np.sin(np.pi * np.clip(v, 0, 1)) ** 1.5, 0)
rattle = .55 + .45 * np.sign(np.sin(2 * np.pi * (23 * u + .7 * np.sin(2 * np.pi * u / sec * 3))))
save('BreathLoop', (band(noise(sec), 260, 1500) + .7 * band(noise(sec), 90, 300)) * breath * rattle, .5, True)
# A passage about to fall in: wood that gives and plaster that trickles.
sec = 2.6; x = .3 * band(noise(sec), 1500, 7000) * np.linspace(.1, 1, int(sec * SR)) ** 2
for a_ in sorted(rng.uniform(0, 2.4, 44) ** .8 * 2.4 / 2.4 ** .8):
    a = int(a_ * SR); k = int(.08 * SR); v = np.arange(k) / SR; g = rng.uniform(120, 330)
    x[a:a + k] += np.sin(2 * np.pi * g * v) * np.exp(-v / .014) * (.25 + .75 * a_ / 2.4)
save('CollapseWarn', x, .8)
# And falling.
sec = 3.4; u = t(sec); x = band(noise(sec), 30, 260) * np.exp(-u / .7) * 2.2 + .5 * band(noise(sec), 260, 4200) * np.exp(-u / .5)
for a_ in rng.exponential(.55, 40):
    a = int(min(a_, 2.9) * SR); k = int(.16 * SR); v = np.arange(k) / SR; g = rng.uniform(70, 420)
    x[a:a + k] += (np.sin(2 * np.pi * g * v) * np.exp(-v / .03) + .4 * noise(.16)[:k] * np.exp(-v / .012)) * rng.uniform(.2, .8)
save('Collapse', x, .95)

# --- What falls over: a first blow, and what is left of it settling ---
def ring(sec, modes, d): u = t(sec); return sum(a * np.sin(2 * np.pi * f * u) * np.exp(-u / (d * k)) for f, a, k in modes)
def blows(sec, at, one):
    x = np.zeros(int(sec * SR))
    for a_, much in at:
        h = one(much); a = int(a_ * SR); k = min(len(h), len(x) - a); x[a:a + k] += h[:k] * much
    return x
def settling(first, gap, n, less=.62): return [(first + gap * sum(.72 ** j for j in range(i)), less ** i) for i in range(n)]
def tin(much):
    f = rng.uniform(1500, 2900); return ring(.16, ((f, 1, 1), (f * 1.52, .6, .7), (f * 2.31, .4, .5)), .03) + .5 * noise(.16) * np.exp(-t(.16) / .004)
save('FallCans', blows(1.5, sorted((a, rng.uniform(.35, 1)) for a in rng.uniform(0, .7, 11)) + [(a, rng.uniform(.15, .4)) for a in rng.uniform(.6, 1.3, 9)], tin), .9)
def metal(much):
    return ring(.9, ((310, 1, 1), (523, .8, .8), (871, .7, .6), (1430, .5, .4), (2210, .35, .25)), .16) * (.5 + .5 * much) + .8 * noise(.9) * np.exp(-t(.9) / .006)
save('FallMetal', blows(2.0, settling(0, .34, 5), metal), .95)
def shard(much): f = rng.uniform(2600, 6200); return ring(.12, ((f, 1, 1), (f * 1.41, .7, .8)), .02)
crash = lambda lo, hi, d, sec: band(noise(sec), lo, hi) * np.exp(-t(sec) / d)
x = blows(1.4, [(0, 1.0)] + [(a, rng.uniform(.1, .5)) for a in rng.exponential(.18, 26).clip(0, 1.2)], shard); x += 1.6 * crash(1800, 9000, .05, 1.4)
save('FallGlass', x, .9)
x = blows(1.4, [(a, rng.uniform(.1, .35)) for a in rng.exponential(.2, 16).clip(0, 1.2)], lambda much: ring(.1, ((rng.uniform(900, 1900), 1, 1),), .014)); x += 1.8 * crash(120, 900, .06, 1.4) + .8 * crash(900, 4200, .09, 1.4)
save('FallPot', x, .95)
save('FallDull', blows(1.2, settling(0, .26, 5, .6), lambda much: ring(.3, ((128, 1, 1), (243, .5, .6)), .05) + .6 * band(noise(.3), 200, 1500) * np.exp(-t(.3) / .02)), .9)
# --- Who comes in from the street ---
# The glass of a window, all of it, and what goes on falling.
x = blows(2.0, [(0, 1.0), (.03, .9), (.07, .8)] + [(a, rng.uniform(.1, .6)) for a in rng.exponential(.3, 60).clip(0, 1.8)], shard); x += 2.4 * crash(900, 9000, .09, 2.0) + 1.2 * crash(150, 900, .05, 2.0)
save('WindowBreak', x, .95)
# Planks torn off: wood that splits, three times, and falls.
def plank(much): f = rng.uniform(140, 260); return ring(.35, ((f, 1, 1), (f * 2.3, .6, .6), (f * 4.1, .3, .4)), .035) + 1.1 * band(noise(.35), 500, 4200) * np.exp(-t(.35) / .018)
save('PlanksBreak', blows(1.5, [(0, 1.0), (.09, .7), (.3, .9), (.36, .5), (.62, .8), (.95, .4), (1.1, .25)], plank), .95)
# Out in the street, far away and many: one that begins, and the others over it. It is all there is to say that they come.
sec = 5.5; u = t(sec); x = np.zeros(len(u))
for at, f, d, p in ((.0, 210, 3.2, 1.0), (.9, 168, 3.0, .7), (1.3, 255, 2.6, .6), (1.9, 190, 3.2, .7), (2.3, 142, 2.8, .6)):
    v = np.clip((u - at) / d, 0, 1); rise = f * (.72 + .5 * np.sin(np.pi * np.clip(v * 1.25, 0, 1)) ** .7) * (1 + .018 * np.sin(2 * np.pi * 5.2 * u + at * 9)); ph = 2 * np.pi * np.cumsum(rise) / SR
    x += p * np.sin(np.pi * v) ** .8 * sum(np.sin(k * ph) / k ** 1.1 for k in range(1, 9)) * (.75 + .25 * np.sin(2 * np.pi * 27 * u + at))
x = band(x + .25 * band(noise(sec), 300, 1600) * np.abs(x), 130, 1300)
# The walls of the street give it back.
for d_, g_ in ((.19, .4), (.43, .3), (.81, .2)): k = int(d_ * SR); x[k:] += g_ * x[:-k]
save('Howl', x * np.clip((sec - u) / .8, 0, 1), .85)
print('sounds:', len(os.listdir(OUT)))
