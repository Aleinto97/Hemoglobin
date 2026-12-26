#!/bin/sh
# Uses the hemo of this folder the way agents do, and leaves pictures in out/.
set -eux
mkdir -p out site
cat > site/index.html <<'PAGE'
<!doctype html><html lang=en><title>Tasks</title><style>body { font: 16px system-ui; margin: 24px } p { margin: 6px 0 }</style>
<h1>Tasks</h1><form onsubmit="event.preventDefault(); list.insertAdjacentHTML('beforeend', '<li>' + n.value); n.value = ''"><input id=n aria-label=New> <button>Add</button></form><ul id=list></ul>
<p style="font-family: sans-serif">sans-serif: Helvetica AVAWA fi</p><p style="font-family: serif">serif: Times fi</p><p style="font-family: monospace">monospace: Menlo 0O</p>
<p>العربية عربي، עברית, Русский, Ελληνικά, 中文字体, 日本語の文字, 한국어, ไทยน้ำ, हिन्दी क्षत्रिय, বাংলা, தமிழ், తెలుగు, ಕನ್ನಡ, മലയാളം, ქართული, Հայերեն</p>
<p style="font-size: 32px">😀 👍🏽 👩‍👩‍👧 🇸🇪 ❤️ 1️⃣ ∑ ∫ ≠ → ★</p>
<canvas id=c width=200 height=40></canvas><script>c.getContext('2d').fillRect(0, 0, 200, 40)</script>
PAGE
python3 -m http.server 8765 --directory site > /dev/null 2>&1 &
server=$!
trap 'kill $server; ./hemo quit || true' EXIT
sleep 1
./hemo --once open http://127.0.0.1:8765/ then fill '#n' 'Buy bread' then press Enter then screenshot out/once.png | tee out/once.txt
grep -q 'Buy bread' out/once.txt
./hemo --size 800x600@2 open http://127.0.0.1:8765/ then screenshot out/session.png then pdf out/page.pdf
# Some of the processes that it runs in, with their memory.
ps -axo pid,ppid,rss,%cpu,command | grep '[h]emo' | tee out/processes.txt
./hemo open https://example.com/ then screenshot out/example.png
./hemo open https://en.wikipedia.org/wiki/Hemoglobin then screenshot out/wikipedia.png then text | head -5
./hemo open https://news.ycombinator.com/ then screenshot out/news.png | tail -3
./hemo quit
sleep 1
# Nothing stays behind.
! ps -axo command | grep '[h]emo --'
printf '%s\n' '{"jsonrpc":"2.0","id":1,"method":"initialize","params":{"protocolVersion":"2025-06-18","capabilities":{},"clientInfo":{"name":"try","version":"1"}}}' '{"jsonrpc":"2.0","id":2,"method":"tools/list"}' | ./hemo mcp | cut -c1-300
