#!/bin/bash
# What people who know Macs expect of an app besides its windows, tried with the hemo in this folder. Pictures of the screen go to out/.
. .github/mac-tools.sh
count() { echo "$1: $(events "count windows of $US") windows, $(events "get name of every window of $US")"; }
# What a menu of the menu bar offers right now, and what is grey there.
offers() { events "tell $US to get {name, enabled} of every menu item of menu 1 of menu bar item \"$1\" of menu bar 1"; }
costs() { top -l 2 -s 4 -stats pid,ppid,cpu,mem,command | grep hemo | tail -n $(($(pgrep hemo | wc -l))); }
pick() { events "click menu item \"$2\" of menu \"$1\" of menu bar item \"$1\" of menu bar 1 of $US" > /dev/null; }
dock() { events "tell process \"Dock\" to click UI element \"Hemoglobin\" of list 1" > /dev/null; }
make_app; open out/Hemoglobin.app; sleep 5; count 'at first'

echo '--- The app stays without a window'
hands type 'http://127.0.0.1:8765/' key 36 wait 1500 key 17 cmd wait 500 type 'http://127.0.0.1:8765/second.html' key 36 wait 1500; title 'two tabs'
from=$(place); hands click $(at 20 18) wait 1500; count 'after its red button'; shot nothing
for menu in Hemoglobin File Edit View History Window; do echo "$menu: $(offers $menu)"; done
costs; ps -axo pid,ppid,command | grep '[h]emo'
hands key 45 cmd wait 2500; count 'after Command+N'; shot again; echo "it was at $from and is at $(place)"
hands key 13 cmd wait 1200; count 'after Command+W'; dock; sleep 2.5; count 'after a click in the Dock'
hands key 13 cmd wait 1200; open -b io.hemoglobin.hemo http://127.0.0.1:8765/second.html; sleep 3; count 'after a link from elsewhere'
hands key 13 cmd wait 1200 key 37 cmd wait 2500 type 'example' wait 500; count 'after Command+L'; shot place; hands key 53 key 53
hands key 13 cmd wait 1200; pick History 'Show All History'; sleep 3; count 'after the history'; shot history; hands key 53
hands key 13 cmd wait 1200 key 17 cmd shift wait 3000; title 'the last tab again'; hands key 13 cmd wait 1200
pick File 'Open File…'; sleep 4; shot panel; hands key 53 wait 800 key 13 cmd wait 1200
out/Hemoglobin.app/Contents/MacOS/hemo http://127.0.0.1:8765/second.html; sleep 3; count 'after hemo at a terminal'
hands click $(at 20 18) wait 1500 key 12 cmd wait 2500; echo "so many are left after Command+Q without a window: $(pgrep hemo | wc -l)"
open out/Hemoglobin.app; sleep 5; count 'and once more'; shot 'last-time'

echo '--- Private windows are one app with the others'
echo '<!doctype html><script>document.title = document.cookie || "no cookie"; document.cookie = "seen=1"</script>' > site/cookie.html
apps() { echo "in the Dock: $(events 'get name of every process whose background only is false')"; }
go() { hands key 37 cmd wait 300 type "$1" key 36 wait 1200; }
go http://127.0.0.1:8765/cookie.html; hands key 15 cmd wait 800; title 'the cookie of a page'
hands key 45 cmd shift wait 3500; count 'after Shift+Command+N'; shot private; apps; ps -axo pid,ppid,command | grep '[h]emo'
go http://127.0.0.1:8765/cookie.html; title 'the same page in private'; for menu in File Window; do echo "$menu: $(offers $menu)"; done
hands key 50 cmd wait 600; title 'the other window'; hands key 50 cmd wait 600; title 'and back'
hands key 45 cmd wait 2500; count 'after Command+N in a private window'; shot three; hands key 13 cmd wait 1200
open -b io.hemoglobin.hemo http://127.0.0.1:8765/second.html; sleep 2; count 'after a link from elsewhere'
hands key 45 cmd shift wait 3500; count 'with one more private window'; pkill -9 -n -f -- --guest; sleep 1; count 'after that crashed'
out/Hemoglobin.app/Contents/MacOS/hemo --private http://127.0.0.1:8765/cookie.html; sleep 3; count 'after hemo --private'; title 'a third browser'; ps -axo pid,ppid,etime,command | grep '[g]uest'
costs; hands key 12 cmd wait 3000; echo "so many are left after Command+Q: $(pgrep hemo | wc -l)"; ps -axo pid,ppid,command | grep '[h]emo'
out/Hemoglobin.app/Contents/MacOS/hemo --private http://127.0.0.1:8765/cookie.html & sleep 5; count 'hemo --private alone'; apps; shot 'private-alone'; ps -axo pid,ppid,etime,command | grep '[g]uest'
hands key 45 cmd wait 2500; count 'and Command+N'; apps
pkill -9 -f 'running/[0-9]*/hemo --private'; sleep 1; count 'when the browser of the app crashed'; hands key 45 cmd wait 5000; count 'and Command+N'; apps; shot 'after-a-crash'
pkill hemo; sleep 1

echo '--- The bars of the system on a whole screen'
# They come over the window as soon as the mouse is at the upper edge, and our tabs go down with them.
whole() {
  open out/Hemoglobin.app; sleep 4; go http://127.0.0.1:8765/second.html; hands key 17 cmd wait 500; go http://127.0.0.1:8765/cookie.html
  hands key 3 cmd ctrl wait 2500; title "$1: the second tab"; shot "$1"; hands move 500 6 move 500 1 move 500 0 wait 1500; shot "$1-bars"
  hands click 120 $2 wait 700; title 'the first tab, clicked where it is now'; hands move 500 $(($2 + 44)) wait 1500; shot "$1-address"
  hands move 500 400 wait 1500; shot "$1-after"; hands click 120 18 wait 700; title 'the same place without them'; hands click 330 18 wait 700; title 'the second tab again'
  hands key 3 cmd ctrl wait 2500; title 'back'; place; hands key 12 cmd wait 2500
}
low=$(( $(sw_vers -productVersion | cut -d. -f1) > 15 ? 80 : 70 ))
whole full $low
defaults write NSGlobalDomain AppleMenuBarVisibleInFullscreen -bool true; whole always $low; defaults delete NSGlobalDomain AppleMenuBarVisibleInFullscreen

echo '--- The end'
open out/Hemoglobin.app; sleep 4
hands key 12 cmd wait 2500; echo "so many are left: $(pgrep hemo | wc -l)"
rm -r out/Hemoglobin.app
