cd "/e/Game Dev/Game Projects/Nevergone Project/Nevergone"
bash Scripts/build.sh 2>&1 | iconv -f latin1 -t utf-8 | grep -E "error|warning|Result:|FAIL|recusa|Succeeded" | sed 's/.*Source.Nevergone.//' | awk '!s[$0]++' | cut -c1-300 | head -${1:-25}
