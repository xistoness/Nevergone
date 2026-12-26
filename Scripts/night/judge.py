# Reads the nights of night-check.sh and gives the verdict. See its header for
# what is asked of each one.
import glob, json, os, re, sys

folder = sys.argv[1]
expected = [('Bot', s) for s in range(1, 6)] + [('NoFire', s) for s in range(1, 4)] + [('Idle', s) for s in range(1, 4)]
fails, nights = [], {}

# Not the night's: the engine looking for tools that are not installed.
IGNORED = re.compile(r'GetLastError=126')

print('%-9s %-8s %6s %5s %9s %10s %5s %5s %6s %5s %6s %6s %5s %6s %5s' % ('night', 'outcome', 'time', 'waves', 'C/B/L', 'perim/post', 'grabs', 'resc', 'bites', 'dead', 'shells', 'mater', 'idle', 'moved', 'peak'))

for name, seed in expected:
    key = '%s-%d' % (name, seed)
    path = os.path.join(folder, key + '.json')
    if not os.path.exists(path):
        fails.append(key + ': the night did not end')
        continue
    r = nights[(name, seed)] = json.load(open(path))
    print('%-9s %-8s %5.1fm %3d/%d %9s %6d/%-3d %5d %5d %6d %5d %6d %6d %4.0fs %6d %5d' % (key, r['outcome'], r['seconds'] / 60, r['wavesStarted'], r['wavesTotal'],
        '%d/%d/%d' % (r['killsCommon'], r['killsBrute'], r['killsLeaper']), r['perimeterLost'], r['postBarriersLost'], r['grabs'], r['rescues'], r['bites'], r['deaths'], r['shellsLeft'], r['materialLeft'],
        r['longestIdle'], r['repositioned'], r['maxAlive']))
    if r['outcome'] not in ('Victory', 'Defeat'):
        fails.append('%s: ended as %s' % (key, r['outcome']))
    if r['longestIdle'] > 30:
        fails.append('%s: a zombie was idle for %.0f s' % (key, r['longestIdle']))
    with open(os.path.join(folder, key + '.log'), encoding='utf-8', errors='replace') as log:
        bad = [l.strip() for l in log if (': Error:' in l or 'nsure condition failed' in l or 'Fatal error' in l) and not IGNORED.search(l)]
    if bad:
        fails.append('%s: %d errors in the log, the first: %s' % (key, len(bad), bad[0][:200]))

def of(name): return [r for (n, _), r in nights.items() if n == name]

wins = [r for r in of('Bot') if r['outcome'] == 'Victory']
print('\nBot won %d of %d' % (len(wins), len(of('Bot'))))
if not 3 <= len(wins) <= 5:
    fails.append('Bot won %d of 5; 3 to 5 wanted' % len(wins))
for r in wins:
    if not 8 * 60 <= r['seconds'] <= 15 * 60:
        fails.append('Bot-%d: a win in %.1f min; 8 to 15 wanted' % (r['seed'], r['seconds'] / 60))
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
