# Judges the campaigns of Scripts/cycle-check.sh. Usage: judge.py <folder>
import json, os, re, sys

EXPECTED = ['Story-1', 'Random-1', 'Random-2', 'Random-3', 'Random-4']
folder, faults, reached = sys.argv[1], [], 0


def fault(name, what):
    faults.append(f'{name}: {what}')


for name in EXPECTED:
    path = os.path.join(folder, name + '.json')
    log = os.path.join(folder, name + '.log')
    lines = open(log, encoding='utf-8', errors='replace').read().splitlines() if os.path.exists(log) else []
    errors = sorted({re.sub(r'^\[[^]]*\]\[[^]]*\]', '', l)[:220] for l in lines if re.search(r'(: Error: |Ensure condition failed)', l)})
    for e in errors:
        fault(name, e)
    if not os.path.exists(path):
        fault(name, 'did not finish: no report')
        continue
    r = {k.lower(): v for k, v in json.load(open(path, encoding='utf-8-sig')).items()}
    days = [{k.lower(): v for k, v in e.items()} for e in r['entries']]
    print(f"\n{name}: {r['days']} days, {'over' if r['bover'] else 'still going'}, {r['saveschecked']} saves checked, {r['saveswrong']} wrong")
    print('day played       group ill food shells mater med guard barr mount  notes')
    for e in days:
        extra = f"{'won' if e['bwon'] else 'LOST'} in {e['seconds'] / 60:.1f} min with {e['people']}; " if e['played'] == 'Night' else ''
        print(f"{e['day']:>3} {e['played']:<12} {e['group']:>5} {e['infected']:>3} {e['food']:>4} {e['shells']:>6} {e['material']:>5} {e['medicine']:>3} "
              f"{e['safeguards']:>5} {e['barriers']:>4.2f} {e['mounted']:>5}  {extra}{' '.join(e['notes'])}")
    if r['saveswrong'] or not r['saveschecked']:
        fault(name, 'a save came back different')
    if r['days'] < 3 and not r['bover']:
        fault(name, 'played fewer than three days')
    if name.startswith('Story') and sum(e['alone'] for e in days) < 3:
        fault(name, 'fewer than three days with somebody out alone')
    told = {n for e in days for n in e['notes']}
    if name.startswith('Story'):
        if r['days'] < 3:
            fault(name, 'the story needs three nights')
        for need in ('BittenOutside', 'Joined', 'DiedOutside', 'Ate', 'Spent', 'Found'):
            if need not in told:
                fault(name, f'never happened: {need}')
        by = {(e['day'], e['played']): e for e in days}
        out, prep = by.get((1, 'Excursion')), by.get((1, 'Preparation'))
        night = by.get((1, 'Night'))
        if out and night and night['people'] != out['group']:
            fault(name, f"{out['group']} in the shelter and {night['people']} in the night")
        if (2, 'Excursion') in by:
            fault(name, 'somebody went out on the day nobody goes')

    # The first two nights are light. A defeat from the third on is an end like
    # any other.
    for e in days:
        if e['played'] == 'Night' and not e['bwon'] and e['day'] < 3:
            fault(name, f"lost the night of day {e['day']}")
    reached += any(e['day'] >= 4 for e in days)

# Or the later days, their saves and their excursions would go untried.
print(f'\n{reached} of {len(EXPECTED)} campaigns reached day 4')
if reached < 3:
    fault('Campaigns', f'{reached} reached day 4; at least 3 wanted')

print()
for f in faults:
    print('FAULT ' + f)
print('CYCLE CHECK: ' + ('FAIL' if faults else 'PASS'))
sys.exit(1 if faults else 0)
