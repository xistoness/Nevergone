# Reads the nights of night-check.sh and gives the verdict. See its header for
# what is asked of each one.
import glob, json, os, re, sys

folder = sys.argv[1]
SEEDS = int(sys.argv[2])
# For the bot, by night: the share of wins below which something is broken, well
# under what the curve is tuned for (10, 10, 7, 4 and 3 in 10). Of the last two
# nights none is asked: how many it won is told.
BOT = {1: 0.6, 2: 0.6, 3: 0.3, 4: 0.0, 5: 0.0}
expected = [('Bot', n, s) for n in BOT for s in range(1, SEEDS + 1)] + [('NoFire', 3, s) for s in (1, 2)] + [('Idle', 3, s) for s in (1, 2, 3)]
fails, nights = [], {}

# Not the night's: the engine looking for tools that are not installed.
IGNORED = re.compile(r'GetLastError=126')

print('%-9s %-8s %6s %5s %9s %10s %5s %5s %6s %5s %6s %6s %5s %6s %5s' % ('night', 'outcome', 'time', 'waves', 'C/B/L', 'perim/post', 'grabs', 'resc', 'bites', 'dead', 'shells', 'mater', 'idle', 'moved', 'peak'))

for name, night, seed in expected:
    key = '%s-N%d-%d' % (name, night, seed)
    path = os.path.join(folder, key + '.json')
    if not os.path.exists(path):
        fails.append(key + ': the night did not end')
        continue
    r = nights[(name, night, seed)] = json.load(open(path))
    print('%-9s %-8s %5.1fm %3d/%d %9s %6d/%-3d %5d %5d %6d %5d %6d %6d %4.0fs %6d %5d' % (key, r['outcome'], r['seconds'] / 60, r['wavesStarted'], r['wavesTotal'],
        '%d/%d/%d' % (r['killsCommon'], r['killsBrute'], r['killsLeaper']), r['perimeterLost'], r['postBarriersLost'], r['grabs'], r['rescues'], r['bites'], r['deaths'], r['ammoLeft'].get('Shells', 0), r['materialLeft'],
        r['longestIdle'], r['repositioned'], r['maxAlive']))
    if r['outcome'] not in ('Victory', 'Defeat'):
        fails.append('%s: ended as %s' % (key, r['outcome']))
    if r['longestIdle'] > 30:
        fails.append('%s: a zombie was idle for %.0f s' % (key, r['longestIdle']))
    # The net is for the odd one: many caught in one night are walking nowhere.
    if r['repositioned'] > 3:
        fails.append('%s: %d zombies were stuck and had to be moved' % (key, r['repositioned']))
    # Allies move inside their post: off it only on the way there, and never held.
    if r['longestAllyAway'] > 8:
        fails.append('%s: an ally with no order was off the post for %.0f s' % (key, r['longestAllyAway']))
    if r['longestAllyStuck'] > 3:
        fails.append('%s: an ally was stuck for %.0f s' % (key, r['longestAllyStuck']))
    with open(os.path.join(folder, key + '.log'), encoding='utf-8', errors='replace') as log:
        bad = [l.strip() for l in log if (': Error:' in l or 'nsure condition failed' in l or 'Fatal error' in l) and not IGNORED.search(l)]
    if bad:
        fails.append('%s: %d errors in the log, the first: %s' % (key, len(bad), bad[0][:200]))

def of(name, night=None): return [r for (n, k, _), r in nights.items() if n == name and night in (None, k)]

# Not of one night: of twelve alike, one had none at all and another sixteen.
for name, night in [('Bot', n) for n in BOT if n > 1] + [('Idle', 3)]:
    steps = sum(r['allySteps'] for r in of(name, night))
    if of(name, night) and steps < 3:
        fails.append('%s, night %d: the allies changed spots %d times in %d nights' % (name, night, steps, len(of(name, night))))

print()
print('night  won   dead  minutes of the won ones  most alive   (averages of the bot)')
for night, least in BOT.items():
    played = of('Bot', night)
    if not played:
        continue
    wins = sum(r['outcome'] == 'Victory' for r in played)
    mean = lambda key: sum(r[key] for r in played) / len(played)
    won = [r['seconds'] / 60 for r in played if r['outcome'] == 'Victory']
    print('%5d  %d/%d  %5.1f  %23s  %10d' % (night, wins, len(played), mean('deaths'), '%.1f' % (sum(won) / len(won)) if won else '-', max(r['maxAlive'] for r in played)))
    if wins < least * len(played):
        fails.append('Night %d: the bot won %d of %d; at least %.0f%% wanted' % (night, wins, len(played), least * 100))
print()
for r in of('NoFire'):
    if r['outcome'] != 'Defeat':
        fails.append('NoFire-%d: %s; a defeat wanted' % (r['seed'], r['outcome']))
if of('Idle') and of('NoFire'):
    held, bare = min(r['seconds'] for r in of('Idle')), max(r['seconds'] for r in of('NoFire'))
    print('With allies alone the shelter holds %.1f min at least; with nobody shooting %.1f min at most' % (held / 60, bare / 60))
    if held <= bare:
        fails.append('Allies alone do not hold longer than nobody shooting')

for f in fails: print('FAIL: ' + f)
print('NIGHT CHECK: ' + ('PASS' if not fails else 'FAIL (%d reasons above)' % len(fails)))
sys.exit(1 if fails else 0)
