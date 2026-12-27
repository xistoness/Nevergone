#!/usr/bin/env bash
# Every Nevergone.* test, in groups at the same time. Same coverage as Scripts/test.sh.
source "$1/Scripts/common.sh"
N=Nevergone.
g() { local n="$1" f="$2"; ( [ "$n" = P_Smoke ] || TEST_SLOT_FILE="$PROJECT_DIR/Saved/Automation/$n-none.sav"; run_automation "$f" "$n" > "$PROJECT_DIR/Saved/Automation/$n.txt" 2>&1; echo "$n exit $?" >> "$PROJECT_DIR/Saved/Automation/$n.txt" ) & }
g P_Smoke "${N}Smoke"
g P_Level "${N}Night.Level"
g P_Fight "${N}Night.Grab+${N}Night.Order+${N}Night.Defence+${N}Night.Types"
g P_Rest "${N}Night.Rules+${N}Night.Shelter+${N}Audio+${N}Excursion+${N}UI+${N}World${EXTRA:+$EXTRA}"
wait
cd "$PROJECT_DIR/Saved/Automation"; T=0
for n in P_Smoke P_Level P_Fight P_Rest; do grep -E "Fail|Error|passed|FAIL|exit" $n.txt; T=$((T + $(grep -oE '[0-9]+ passed' $n.txt | grep -oE '^[0-9]+'))); done
echo "TOTAL passed $T; listed in the code: $(grep -rhoE '^IMPLEMENT_[A-Z_]*TEST\(.*"Nevergone\.[^"]+"' "$PROJECT_DIR/Source/Nevergone" | wc -l)"
