#!/bin/bash
# The window for those who don't see it, tried with the hemo in this folder: first what the accessibility API says of it (mac-things.swift), then VoiceOver
# itself, whose words show on the screen as well. Pictures of that go to out/.
. .github/mac-tools.sh
cat > site/voice.html <<'PAGE'
<!doctype html><html lang=en><title>Voice</title><style>body { font: 16px system-ui; margin: 24px } p { width: 420px }</style>
<nav aria-label=Site><a href="/second.html">Home</a> <a href="#news">News below</a></nav>
<main><h1>Tea and more</h1><p id=p>We sell <b>fresh</b> tea, <a href="/second.html">green and black</a>, since 1999. It comes in bags 😀 or loose, as you like it.</p>
<h2 id=news>News</h2><ul><li>First thing<li>Second thing</ul>
<table><caption>Prices</caption><tr><th>Name<th>Price<tr><td>Assam<td>3<tr><td>Sencha<td>5</table>
<form onsubmit="event.preventDefault(); said.textContent = 'Thanks, ' + who.value"><label>Your name <input id=who></label> <label>Password <input type=password value=abc></label> <label><input type=checkbox id=box> Often</label>
<select id=size aria-label=Size><option>Small<option>Large</select> <input id=far type=range aria-label=Amount min=0 max=10 value=4> <button type=button aria-expanded=false onclick="this.setAttribute('aria-expanded', this.getAttribute('aria-expanded') !== 'true')">More</button> <button>Send</button></form>
<textarea id=t aria-label=Notes>One line
and another</textarea><div role=status id=said></div><img alt="A cup" width=40 height=40 src=x.png><details><summary>Where</summary>In town</details>
<iframe title=Map height=80 srcdoc="<h3>Inside</h3><p>of a frame</p>"></iframe></main><footer>The end</footer>
<script>
const tell = () => { document.title = `Voice [${who.value}] ${box.checked} ${size.value} ${far.value} [${t.value.replace(/\n/g, '↩')}] “${getSelection()}” ${document.activeElement.id}` }
for (const type of ['input', 'change', 'submit', 'focusin', 'selectionchange']) document.addEventListener(type, () => setTimeout(tell, 30))
</script>
PAGE
costs() { top -l 2 -s 4 -stats pid,ppid,cpu,mem,command | grep hemo | tail -n $(($(pgrep hemo | wc -l))); }
go() { hands key 37 cmd wait 300 type "$1" key 36 wait 1500; }
things() { /tmp/things "$@" 2>&1 | cut -c1-400; }
limit() { perl -e 'alarm shift; exec @ARGV' "$@"; }
swiftc -o /tmp/things .github/mac-things.swift 2>&1 | grep error
make_app; open out/Hemoglobin.app; sleep 5; go http://127.0.0.1:8765/voice.html; shot page

echo '--- Before anybody asks, and after'; costs
things tree; things tree 3 | tail -1; costs
echo '--- Each kind of thing'
for x in 'AXWebArea ' 'AXHeading ' 'AXLink ' 'AXStaticText We sell' 'AXTextField Your' 'AXTextArea Notes' 'AXCheckBox ' 'AXPopUpButton Size' 'AXSlider ' 'AXButton More' 'AXTable ' 'AXCell ' 'AXRow ' 'AXImage ' 'AXDisclosureTriangle '; do things all "${x%% *}" "${x#* }"; done
echo '--- Looking for things'
for key in AXHeadingSearchKey AXLinkSearchKey AXLandmarkSearchKey AXTableSearchKey AXListSearchKey AXControlSearchKey AXGraphicSearchKey AXFrameSearchKey AXStaticTextSearchKey; do things find $key; done | grep -v '^process'
things read AXStaticText 'We sell'; things read AXHeading ''; things at $(at 100 200); things at $(at 40 60); things focus
echo '--- Using them'
things set AXTextField Your AXValue Ada press AXCheckBox '' does AXSlider '' AXIncrement; title 'filled in'
things watch 2 "osascript -l JavaScript .github/mac-hands.js key 48 key 48"; title 'after Tab'
things watch 2 "osascript -e 'delay 0.2'; /tmp/things press AXButton Send press AXButton More"; title 'sent'
things select AXTextArea Notes 4 8; title 'selected'; things set AXTextArea Notes AXSelectedText word focus; title 'written'
things press AXPopUpButton Size tree 5 | grep -i 'menu\|small\|large'; shot list; hands key 53
go http://127.0.0.1:8765/second.html; things tree | tail -4
echo '--- When nobody asked for a while'; go http://127.0.0.1:8765/voice.html; sleep 32; costs

echo '--- VoiceOver itself'
defaults write com.apple.VoiceOver4/default SCREnableAppleScript -bool YES
for d in com.apple.VoiceOverTraining com.apple.VoiceOver4/default; do defaults write $d doNotShowSplashScreen -bool true; done
sudo -n bash -c 'mkdir -p /private/var/db/Accessibility; printf a > /private/var/db/Accessibility/.VoiceOverAppleScriptEnabled'
vo() { limit 10 osascript -e "tell application \"VoiceOver\" to $1" 2>&1; }
/System/Library/CoreServices/VoiceOver.app/Contents/MacOS/VoiceOverStarter > /dev/null 2>&1 || osascript -e 'tell application "VoiceOver" to activate' &
sleep 8; vo 'get content of last phrase' & sleep 4; shot 'may-it'; hands click 571 340 wait 1500; wait $!
events "set frontmost of $US to true"; sleep 1; hands click $(at 300 20) wait 1500; shot voice
said() { for ((i = 0; i < ${2:-1}; i++)); do hands key $1 wait 900; echo "  $(vo 'get content of last phrase') | $(vo 'tell vo cursor to get text under cursor')"; done; }
echo 'into the page and on from thing to thing'; hands click $(at 40 300) wait 800; echo "  $(vo 'get content of last phrase')"
said '126 ctrl alt cmd shift' ; said '124 ctrl alt' 14; shot 'voice-text'
echo 'from heading to heading, link to link, table, landmark'; said '4 ctrl alt cmd' 3; said '37 ctrl alt cmd' 3; said '17 ctrl alt cmd' 1; shot 'voice-table'
echo 'word by word, line by line'; said '124 ctrl alt cmd' 1
echo 'Tab through the fields, and what is typed'; said '48' 5; shot 'voice-field'; hands click $(at 160 420) wait 500 type 'tea' wait 500; echo "  $(vo 'get content of last phrase')"; said '123' 2
echo 'our own bar'; said '37 cmd' 1; hands type 'exam' wait 900; echo "  $(vo 'get content of last phrase')"; said '125' 2; shot 'voice-bar'; hands key 53 key 53
costs; vo quit; sleep 2; pgrep -fl VoiceOver || echo 'it is off again'
hands key 12 cmd wait 2500; echo "so many are left: $(pgrep hemo | wc -l)"
rm -r out/Hemoglobin.app
