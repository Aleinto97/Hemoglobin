#!/bin/bash
# Opens the window of the hemo in this folder, uses it as a person does, and leaves pictures of the screen in out/.
set -u
mkdir -p out site
sw_vers; system_profiler SPDisplaysDataType | sed -n 1,40p
cat > site/index.html <<'PAGE'
<!doctype html><html lang=en><title>Tasks</title><style>body { font: 16px system-ui; margin: 24px } p { margin: 6px 0 } .long { height: 3000px; background: linear-gradient(#fff, #9cf) }</style>
<h1>Tasks</h1><form onsubmit="event.preventDefault(); list.insertAdjacentHTML('beforeend', '<li>' + n.value); n.value = ''"><input id=n aria-label=New> <button>Add</button></form><ul id=list></ul>
<p id=log>nothing yet</p><p style="font-size: 32px">😀 Grüße, 日本語</p><div class=long></div>
<script>for (const t of ['keydown', 'mousedown', 'wheel', 'compositionupdate']) addEventListener(t, e => log.textContent = `${t} ${e.key ?? e.button ?? e.data} ${e.code ?? ''} ${e.metaKey ? 'meta' : ''} ${e.deltaY ?? ''} scrolled ${scrollY}`)</script>
PAGE
python3 -m http.server 8765 --directory site > /dev/null 2>&1 &
server=$!
trap 'kill $server; pkill hemo; cp ~/Library/Logs/DiagnosticReports/*hemo* out/ 2>/dev/null' EXIT
sleep 1
n=0
shot() { n=$((n + 1)); screencapture -x "out/$(printf %02d $n)-$1.png" || echo "no picture of $1"; }
hands() { osascript -l JavaScript .github/mac-hands.js "$@"; }
./hemo http://127.0.0.1:8765/ > out/hemo.txt 2>&1 &
hemo=$!
sleep 2; shot after-2s; sleep 5; shot page
ps -axo pid,ppid,rss,command | grep '[h]emo'
osascript -e 'tell application "System Events" to get {name, position, size} of every window of (every process whose name is "hemo")'
osascript -e 'tell application "System Events" to get name of every menu bar item of menu bar 1 of (first process whose name is "hemo")'
kill -0 $hemo || { echo "hemo is gone:"; cat out/hemo.txt; exit 1; }
