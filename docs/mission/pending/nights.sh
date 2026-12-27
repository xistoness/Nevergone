# nights.sh "<scenario>:<night>:<seeds>" ...   in parallel
cd "$1"; shift; source Scripts/night/nightlib.sh
for j in "$@"; do IFS=: read -r s n seeds <<<"$j"; for k in $seeds; do NIGHT_NAME="$s-N$n-$k" run_night $s $k "" -NightNumber=$n & done; done; wait
