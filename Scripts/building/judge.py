# Reads the walks of building-check.sh and gives the verdict.
import json, os, re, sys

folder, seeds, versions = sys.argv[1], int(sys.argv[2]), sys.argv[3:]
fails, walks = [], {}

# Not the building's: the engine looking for tools that are not installed, and
# music with no sound device (-benchmark has none).
IGNORED = re.compile(r'GetLastError=126|Failed to create music AudioComponent')

print('%-12s %6s %6s %7s %7s %8s %7s %9s %6s %6s %6s %5s' % ('building', 'built', 'paths', 'main', 'metres', 'seen by', 'tour', 'reached', 'doors', 'closed', 'bolts', 'stuck'))
for version in versions:
    for seed in range(1, seeds + 1):
        key = '%s-%d' % (version, seed)
        path, log = os.path.join(folder, key + '.json'), os.path.join(folder, key + '.log')
        if not os.path.exists(path):
            fails.append(key + ': the walk did not end')
            continue
        r = json.load(open(path))
        walks.setdefault(version, []).append(r)
        print('%-12s %5.2fs %5.2fs %6.0fs %6.0fm %5d/%-2d %6.0fs %6d/%-2d %6d %6d %6d %5d%s' % (key, r['buildSeconds'], r['pathSeconds'], r['mainSeconds'], r['mainMetres'], r['seers'], r['zombies'],
            r['tourSeconds'], r['reached'], r['containers'], r['doorsOpened'], r['doorsClosed'], r['boltsDrawn'], len(r['stuck']), '  reserve' if r['bReserve'] else ''))
        if r['return']:
            print('%19s the way back: %s' % ('', '%s %.0f s after the main thing, on the %s' % (r['return'], r['returnSeconds'], 'way out' if r['returnLap'] == 0 else 'long walk') if r['returnLap'] >= 0 else r['return'] + ', and it never happened'))
        if r['noWay'] or r['reached'] < r['containers'] or not r['tourSeconds']:
            fails.append('%s: no way to %s' % (key, ', '.join(r['noWay']) or 'some of it'))
        if r['bLocked'] and not r['bUnlocked']: fails.append(key + ': the locked room stayed locked')
        for each in r['stuck']:
            fails.append('%s: stuck at %s' % (key, each))
        # Only until it is done: a level closed by hand ends in Errors of the game mode.
        for line in open(log, encoding='utf-8', errors='replace'):
            if '[BuildingBotSubsystem] Done' in line: break
            if (': Error:' in line or 'nsure condition failed' in line or 'Fatal error' in line) and not IGNORED.search(line):
                fails.append('%s: %s' % (key, line.strip()[:220]))
                break

print()
for version, all_of_it in walks.items():
    mean = lambda k: sum(r[k] for r in all_of_it) / len(all_of_it)
    print('%-9s to the main one and out %3.0f s (%3.0f m), seen by %.1f of %.1f; all of it %3.0f s; built in %.2f s' % (version, mean('mainSeconds'), mean('mainMetres'), mean('seers'), mean('zombies'), mean('tourSeconds'), mean('buildSeconds')))
print()
for f in fails[:40]: print('  ' + f)
print('BUILDING CHECK: %s' % ('FAIL (%d)' % len(fails) if fails else 'PASS'))
sys.exit(1 if fails else 0)
