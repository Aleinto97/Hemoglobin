#!/bin/bash
# Opens the window of the hemo in this folder, uses it as a person does, and leaves pictures of the screen in out/.
set -u
mkdir -p out site
sw_vers
cat > site/index.html <<'PAGE'
<!doctype html><html lang=en><title>Tasks</title><style>body { font: 16px system-ui; margin: 24px } p { margin: 6px 0 } .long { height: 3000px; background: linear-gradient(#fff, #9cf) }</style>
<h1>Tasks</h1><form onsubmit="event.preventDefault(); list.insertAdjacentHTML('beforeend', '<li>' + n.value); n.value = ''"><input id=n aria-label=New> <button>Add</button></form><ul id=list></ul>
<textarea id=t cols=40 rows=3></textarea> <button onclick="document.documentElement.requestFullscreen()">Fill the screen</button><p style="font-size: 32px">😀 Grüße, 日本語</p><div class=long></div>
<script>
// The title of the window tells what the page has heard.
let last = [], told = 0
const say = text => { last.push(text); last = last.slice(-6); clearTimeout(told); told = setTimeout(() => { document.title = last.join(' | ') + ` [${n.value}] [${t.value}] ${scrollY} ${innerWidth}x${innerHeight}@${devicePixelRatio}` }, 60) }
const mods = e => ['ctrl', 'alt', 'shift', 'meta'].filter(m => e[m + 'Key']).join('+')
for (const type of ['keydown', 'keyup', 'mousedown', 'mouseup', 'contextmenu', 'compositionstart', 'compositionend', 'paste', 'copy']) addEventListener(type, e => say(`${type} ${e.key ?? e.button ?? e.data ?? ''} ${mods(e)}`), true)
for (const type of ['scroll', 'resize', 'fullscreenchange', 'focus', 'blur', 'visibilitychange']) (type === 'visibilitychange' ? document : window).addEventListener(type, () => say(type + (type === 'visibilitychange' ? document.visibilityState : '')))
</script>
PAGE
python3 -m http.server 8765 --directory site > /dev/null 2>&1 &
server=$!
trap 'kill $server; pkill hemo; cp ~/Library/Logs/DiagnosticReports/*hemo* out/ 2>/dev/null' EXIT
sleep 1
n=0
shot() { n=$((n + 1)); screencapture -C -x "out/$(printf %02d $n)-$1.png" || echo "no picture of $1"; }
hands() { osascript -l JavaScript .github/mac-hands.js "$@"; }
events() { osascript -e "tell application \"System Events\" to $1" 2>&1; }
# What the window in front is called: the page writes there what it heard.
title() { sleep 0.4; echo "$1: $(events 'get name of window 1 of (first process whose name is "hemo")')"; }
place() { events 'get {position, size} of window 1 of (first process whose name is "hemo")'; }
./hemo http://127.0.0.1:8765/ > out/hemo.txt 2>&1 &
hemo=$!
sleep 5; shot page; place
# The window begins at 25, 33 or a bit lower.
top=$(place | cut -d, -f2 | tr -d ' ')
at() { echo $((25 + $1)) $((top + $2)); }

# Typing, with accents, and the keys that everybody uses.
hands click $(at 100 174) type 'Buy bread' wait 200 key 36 wait 200 type 'Caf' key 14 alt key 14 wait 100 type ' ' key 0 alt
title typed; shot typed
hands key 0 cmd key 7 cmd wait 200 click $(at 200 235) key 9 cmd wait 200 type ' and more'; title 'cut and pasted'; echo "clipboard: $(pbpaste)"
printf 'from elsewhere' | pbcopy; hands key 9 cmd; title pasted
hands key 123 cmd type '<' key 124 cmd type '>' key 0 ctrl type '(' key 14 ctrl type ')' key 123 alt type '_'; title 'ends of lines'
hands key 51 alt key 51 cmd; title 'deleted'

# The mouse: wheel, right button, and the left one with Control.
hands move $(at 500 500) wheel 0 -300 wait 500; title wheel; shot wheel
hands wheel 0 600 wait 300 right $(at 500 560) wait 400; shot menu; hands key 53
# Shortcuts, tabs and the menu bar.
hands key 17 cmd wait 800; shot 'new-tab'; hands type 'example.com' wait 600; shot 'address'; hands key 53 key 13 cmd wait 300
hands key 3 cmd wait 300 type 'Tasks' wait 500; shot find; hands key 53
hands key 24 cmd key 24 cmd wait 500; title zoomed; hands key 29 cmd wait 300
events 'click menu bar item "File" of menu bar 1 of (first process whose name is "hemo")' > /dev/null & sleep 1; shot 'menu-bar'; hands key 53; wait $!
events 'click menu item "New Window" of menu "File" of menu bar 1 of (first process whose name is "hemo")'; sleep 2; shot 'two-windows'
echo "windows: $(events 'get name of every window of (first process whose name is "hemo")')"
hands key 50 cmd wait 500; title 'the other window'; hands key 50 cmd wait 300 key 13 cmd wait 800
echo "windows: $(events 'get name of every window of (first process whose name is "hemo")')"

# The window itself: moved by its bar, pulled larger, filling the screen, put away.
hands down $(at 500 18) drag $(at 520 60) up $(at 520 60) wait 400; echo "moved: $(place)"
hands down $(at 520 60) drag $(at 500 18) up $(at 500 18) wait 400; echo "moved back: $(place)"
hands down $(at 971 651) drag $(at 700 450) wait 50; shot 'pulls'; hands drag $(at 600 400) up $(at 600 400) wait 500; echo "smaller: $(place)"; title resized; shot 'smaller'
hands down $(at 598 398) drag $(at 971 651) up $(at 971 651) wait 500; echo "larger: $(place)"
hands key 3 cmd ctrl wait 2500; title 'full screen'; shot 'full-screen'; hands move 500 0 wait 1200; shot 'full-screen-bar'; hands move 500 400 key 3 cmd ctrl wait 2500; title 'no longer'; echo "$(place)"
hands click $(at 460 245) wait 2500; title 'page fills it'; shot 'page-full'; hands key 53 wait 2500; title 'and leaves'; echo "$(place)"
hands key 46 cmd wait 1500; echo "put away: $(events 'get value of attribute "AXMinimized" of window 1 of (first process whose name is "hemo")')"; events 'set value of attribute "AXMinimized" of window 1 of (first process whose name is "hemo") to false'; sleep 1
hands key 4 cmd wait 800; echo "hidden: $(events 'get visible of (first process whose name is "hemo")')"; events 'set visible of (first process whose name is "hemo") to true'; events 'set frontmost of (first process whose name is "hemo") to true'; sleep 1; title back

# Dark, and Safari next to it.
events 'tell appearance preferences to set dark mode to true'; sleep 2; shot dark
events 'tell appearance preferences to set dark mode to false'; sleep 1
top -l 1 -stats pid,ppid,mem,command | grep hemo
hands key 12 cmd wait 2000
kill -0 $hemo 2> /dev/null && echo 'still there after Cmd+Q' || echo "ended by Cmd+Q"
cat out/hemo.txt
open -a Safari http://127.0.0.1:8765/; sleep 8; shot safari
