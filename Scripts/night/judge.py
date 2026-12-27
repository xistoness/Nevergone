# Reads the nights of night-check.sh and gives the verdict. See its header for
# what is asked of each one.
import glob, json, os, re, sys

folder = sys.argv[1]
# For the bot, by night: wins wanted out of the 4 seeds (least, most), and how
# long a win takes, in minutes. Wide enough for the seeds to differ.
AVERAGE = {1: (3.7, 5.3), 3: (6.7, 8.3), 5: (9.7, 12.3)}
BOT = {1: (3, 4, 3.0, 6.5), 3: (2, 4, 5.5, 9.5), 5: (1, 4, 8.5, 13.5)}
expected = [('Bot', n, s) for n in BOT for s in range(1, 5)] + [('NoFire', 3, s) for s in (1, 2)] + [('Idle', 3, s) for s in (1, 2, 3)]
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
        '%d/%d/%d' % (r['killsCommon'], r['killsBrute'], r['killsLeaper']), r['perimeterLost'], r['postBarriersLost'], r['grabs'], r['rescues'], r['bites'], r['deaths'], r['shellsLeft'], r['materialLeft'],
        r['longestIdle'], r['repositioned'], r['maxAlive']))
    if r['outcome'] not in ('Victory', 'Defeat'):
        fails.append('%s: ended as %s' % (key, r['outcome']))
    if r['longestIdle'] > 30:
        fails.append('%s: a zombie was idle for %.0f s' % (key, r['longestIdle']))
    # Allies move inside their post: off it only on the way there, and never held.
    if r['longestAllyAway'] > 8:
        fails.append('%s: an ally with no order was off the post for %.0f s' % (key, r['longestAllyAway']))
    if r['longestAllyStuck'] > 3:
        fails.append('%s: an ally was stuck for %.0f s' % (key, r['longestAllyStuck']))
    if name != 'NoFire' and night > 1 and r['allySteps'] < 3:
        fails.append('%s: the allies changed spots %d times' % (key, r['allySteps']))
    with open(os.path.join(folder, key + '.log'), encoding='utf-8', errors='replace') as log:
        bad = [l.strip() for l in log if (': Error:' in l or 'nsure condition failed' in l or 'Fatal error' in l) and not IGNORED.search(l)]
    if bad:
        fails.append('%s: %d errors in the log, the first: %s' % (key, len(bad), bad[0][:200]))

def of(name, night=None): return [r for (n, k, _), r in nights.items() if n == name and night in (None, k)]

print()
for night, (least, most, short, long) in BOT.items():
    wins = [r for r in of('Bot', night) if r['outcome'] == 'Victory']
    print('Night %d: the bot won %d of %d' % (night, len(wins), len(of('Bot', night))) + (', in %.1f min on average' % (sum(r['seconds'] for r in wins) / len(wins) / 60) if wins else ''))
    if not least <= len(wins) <= most:
        fails.append('Night %d: the bot won %d; %d to %d wanted' % (night, len(wins), least, most))
    # And the average, as asked for: 4 to 5, 7 to 8 and 10 to 12 minutes.
    low, high = AVERAGE[night]
    mean = sum(r['seconds'] for r in wins) / max(1, len(wins)) / 60
    if wins and not low <= mean <= high:
        fails.append('Night %d: wins of %.1f min on average; %.1f to %.1f wanted' % (night, mean, low, high))
    for r in wins:
        if not short * 60 <= r['seconds'] <= long * 60:
            fails.append('Bot-N%d-%d: a win in %.1f min; %.1f to %.1f wanted' % (night, r['seed'], r['seconds'] / 60, short, long))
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
