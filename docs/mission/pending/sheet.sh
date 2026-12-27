# sheet.sh <prefix> [cols] [width]: contact sheet of the shots, to the scratchpad
W="$(cygpath -w "$PWD/Saved/Automation/Shots")"
pattern="${W}"'\'"${1:?}*.png"
powershell -NoProfile -ExecutionPolicy Bypass -File "$(cygpath -w Scripts/night/sheet.ps1)" "$pattern" "$(cygpath -w "$(dirname "$0")/$1.png")" "${2:-2}" "${3:-900}"
