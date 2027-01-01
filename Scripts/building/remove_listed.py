# Deletes what the approved list names, and nothing else. Plain Python, editor closed:
#   python Scripts/building/remove_listed.py <approved list> [--delete]
# Run removal_list.py right before: every approved package has to be still free in
# the list it writes, or nothing is deleted. Without --delete it only tells.
import os, sys
ROOT = os.path.realpath(os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', '..'))
CONTENT = os.path.join(ROOT, 'Content')
ENDS = ('.uasset', '.umap', '.uexp', '.ubulk')

def read(path): return [l.strip() for l in open(path, encoding='utf-8') if l.strip()]

approved = read(sys.argv[1])
free = set(read(os.path.join(ROOT, 'Saved', 'Automation', 'RemovalPackages.txt')))
held = [p for p in approved if p not in free]
if held:
    print('REFUSED: %d of the approved are in use now' % len(held)); print('\n'.join(held[:20])); sys.exit(1)

files = []
for p in approved:
    base = os.path.normpath(os.path.join(CONTENT, *p[6:].split('/')))
    if not p.startswith('/Game/') or not base.startswith(CONTENT + os.sep): sys.exit('REFUSED: not in Content: ' + p)
    mine = [base + e for e in ENDS if os.path.isfile(base + e)]
    if not mine: sys.exit('REFUSED: no file for ' + p)
    if any(os.path.realpath(f) != f for f in mine): sys.exit('REFUSED: a link: ' + p)
    files += mine
print('%d packages, %d files, %.0f MB' % (len(approved), len(files), sum(map(os.path.getsize, files)) / 1048576.0))
if '--delete' not in sys.argv: sys.exit(0)

for f in files: os.remove(f)
# The folders left with nothing in them, from the inside out.
for folder in sorted({os.path.dirname(f) for f in files}, key=len, reverse=True):
    while folder != CONTENT and os.path.isdir(folder) and not os.listdir(folder):
        os.rmdir(folder); folder = os.path.dirname(folder)
print('DELETED')
