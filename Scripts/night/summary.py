# One line per accelerated night: python Scripts/night/summary.py [folder]
import glob, json, os, sys
for f in sorted(glob.glob(os.path.join(sys.argv[1] if len(sys.argv) > 1 else 'Saved/Automation/Night', '*.json'))):
    r = json.load(open(f))
    print('%-10s %-8s %4.0fs w%d/%d kills %d/%d per-%d post-%d grabs %d sg %d resc %d bite %d dead %d shells %d mat %d rep %d ord %d trap %d expl %d gun %d moved %d idle %.0f max %d' % (
        os.path.basename(f)[:-5], r['outcome'], r['seconds'], r['wavesStarted'], r['wavesTotal'], r['killsCommon'] + r['killsBrute'] + r['killsLeaper'], r['zombiesTotal'], r['perimeterLost'], r['postBarriersLost'],
        r['grabs'], r['safeguardsUsed'], r['rescues'], r['bites'], r['deaths'], r['ammoLeft'].get('Shells', 0), r['materialLeft'], r['repairs'], r['orders'], r['trapKills'], r['explosiveKills'], r['turretKills'], r['repositioned'], r['longestIdle'], r['maxAlive']))
