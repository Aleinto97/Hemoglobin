#!/bin/sh
# Uses the hemo of this folder on Windows the way agents and test suites do, and leaves pictures in out/.
set -ux
mkdir -p out site
cat > site/index.html <<'PAGE'
<!doctype html><html lang=en><meta charset=utf-8><title>Tasks</title><style>body { font: 16px system-ui; margin: 24px } p { margin: 6px 0 }</style>
<h1>Tasks</h1><form onsubmit="event.preventDefault(); list.insertAdjacentHTML('beforeend', '<li>' + n.value); n.value = ''"><input id=n aria-label=New> <button>Add</button></form><ul id=list></ul>
<p style="font-family: sans-serif">sans-serif: Arial AVAWA fi</p><p style="font-family: serif">serif: Times fi</p><p style="font-family: monospace">monospace: Consolas 0O</p>
<p>العربية عربي، עברית, Русский, Ελληνικά, 中文字体, 日本語の文字, 한국어, ไทยน้ำ, हिन्दी क्षत्रिय, বাংলা, தமிழ், తెలుగు, ಕನ್ನಡ, മലയാളം, ქართული, Հայերեն</p>
<p style="font-size: 32px">😀 👍🏽 👩‍👩‍👧 🇸🇪 ❤️ 1️⃣ ∑ ∫ ≠ → ★</p>
<canvas id=c width=200 height=40></canvas><script>c.getContext('2d').fillRect(0, 0, 200, 40)</script>
PAGE
python -m http.server 8765 --directory site > /dev/null 2>&1 &
server=$!
trap 'kill $server; ./hemo.exe quit' EXIT
processes() { powershell -NoProfile -Command "Get-CimInstance Win32_Process -Filter \"Name='hemo.exe'\" | Format-Table -AutoSize ProcessId, ParentProcessId, PrivatePageCount, WorkingSetSize, KernelModeTime, UserModeTime, CommandLine | Out-String -Width 200"; }
sleep 2
time ./hemo.exe --version
./hemo.exe help | head -5
time ./hemo.exe; echo "status $?"
time timeout 30 ./hemo.exe --once open data:text/html,hello; echo "status $?"
timeout 30 ./hemo.exe --once open http://127.0.0.1:8765/ then fill '#n' 'Buy bread' then press Enter then screenshot out/once.png; echo "status $?"
for i in 1 2 3; do time timeout 30 ./hemo.exe --once open http://127.0.0.1:8765/ > /dev/null; done
timeout 30 ./hemo.exe --size 800x600@2 open http://127.0.0.1:8765/ then screenshot out/session.png then pdf out/page.pdf; echo "status $?"
processes
for i in 1 2 3; do time timeout 30 ./hemo.exe reload > /dev/null; done
for x in https://example.com/ https://en.wikipedia.org/wiki/Hemoglobin https://news.ycombinator.com/ https://www.gov.uk/ https://letsencrypt.org/ https://www.microsoft.com/ https://www.bbc.com/; do
  n=$(echo "$x" | tr -c 'a-z\n' '-'); time timeout 40 ./hemo.exe open "$x" then screenshot "out/$n.png" | cut -c1-300 | head -5; echo "status $?"
done
timeout 20 ./hemo.exe eval 'JSON.stringify([navigator.platform, navigator.userAgent, navigator.languages, Intl.DateTimeFormat().resolvedOptions().timeZone, new Date().toString(), devicePixelRatio])'
processes
timeout 20 ./hemo.exe quit; echo "status $?"
sleep 1
processes
icacls "$LOCALAPPDATA\\Hemoglobin"; find "$LOCALAPPDATA/Hemoglobin" | head -30
