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
cat > site/fonts.html <<'PAGE'
<!doctype html><html lang=en><meta charset=utf-8><title>Fonts</title><style>body { font: 16px sans-serif; margin: 16px } p { margin: 5px 0 } b { font-weight: 300; font-size: 11px }</style>
<p style="font-family: serif">serif Hamburgefonstiv 0123 <i>italic</i> <strong>bold</strong> <em style="font-weight: 900">black</em></p><p>sans-serif Hamburgefonstiv 0123 <i>italic</i> <strong>bold</strong> <span style="font-weight: 900">black</span></p>
<p style="font-family: system-ui">system-ui Hamburgefonstiv 0123 <span style="font-weight: 300">light</span> <span style="font-weight: 600">semibold</span> <strong>bold</strong> <i>italic</i></p><p style="font-family: monospace">monospace Hamburgefonstiv 0123</p>
<p style="font-family: cursive">cursive Hamburg</p><p style="font-family: fantasy">fantasy Hamburg</p><p style="font-family: Calibri">Calibri Hamburg</p><p style="font-family: Georgia">Georgia Hamburg 0123</p>
<p lang=ja>ja 日本語の文字、直</p><p lang=zh-CN>zh-CN 中文字体，直</p><p lang=zh-TW>zh-TW 中文字體，直</p><p lang=ko>ko 한국어 글자</p><p>none 日本語の文字 中文字体 한국어 직</p>
<p style="font-family: serif">serif 日本語 中文 한국어 עברית العربية</p><p style="font-family: monospace">mono 日本語 中文 한국어 Ελλ Рус</p>
<p>العربية עברית ไทยน้ำ हिन्दी বাংলা தமிழ் ქართული Հայերեն አማርኛ ខ្មែរ ລາວ မြန်မာ བོད ᠮᠣᠩᠭᠣᠯ ᏣᎳᎩ ᓀᐦᐃᔭᐍᐏᐣ සිංහල</p>
<p style="font-size: 26px">😀😃🙂 👍🏽 👩‍👩‍👧 🇸🇪 ❤️ ❤ 1️⃣ #️⃣ ☺ ☺️ ✔ ✔️ ☎ ⌚ ▶ ▶️ © ™ ♫ ⁂ ∑ ∫ √ ≠ → ⇒ ★ ☂ ⚙ 🄰 𝔸 𝒜</p>
PAGE
python -m http.server 8765 --directory site > /dev/null 2>&1 &
server=$!
trap 'kill $server; ./hemo.exe quit' EXIT
processes() { powershell -NoProfile -Command "Get-CimInstance Win32_Process -Filter \"Name='hemo.exe'\" | Format-Table -AutoSize ProcessId, ParentProcessId, @{n='private MB';e={[int](\$_.PrivatePageCount/1MB)}}, @{n='working MB';e={[int](\$_.WorkingSetSize/1MB)}}, @{n='kernel ms';e={\$_.KernelModeTime/1e4}}, @{n='user ms';e={\$_.UserModeTime/1e4}}, ThreadCount, HandleCount, CommandLine | Out-String -Width 200" | grep -v '^\s*$'; }
sleep 2
time ./hemo.exe --version
time timeout 30 ./hemo.exe --once open data:text/html,hello
rm -r "$LOCALAPPDATA/Hemoglobin/Cache"; time timeout 30 ./hemo.exe --once open data:text/html,hello
timeout 30 ./hemo.exe --once open http://127.0.0.1:8765/ then fill '#n' 'Buy bread' then press Enter then screenshot out/once.png | tee out/once.txt
grep 'Buy bread' out/once.txt || echo WRONG
for i in 1 2 3; do time timeout 30 ./hemo.exe --once open http://127.0.0.1:8765/ > /dev/null; done
timeout 30 ./hemo.exe --size 800x600@2 open http://127.0.0.1:8765/ then screenshot out/session.png then pdf out/page.pdf | tail -8
for i in 1 2 3; do time timeout 30 ./hemo.exe reload > /dev/null; done
processes; sleep 5; processes
timeout 30 ./hemo.exe --session fonts open http://127.0.0.1:8765/fonts.html then screenshot out/fonts.png | tail -2; ./hemo.exe --session fonts quit
"/c/Program Files/Google/Chrome/Application/chrome.exe" --headless --hide-scrollbars --window-size=1280,800 --screenshot="$(cygpath -w "$PWD/out/fonts-chrome.png")" http://127.0.0.1:8765/fonts.html 2>&1 | tail -1
"/c/Program Files/Google/Chrome/Application/chrome.exe" --headless --hide-scrollbars --window-size=1280,800 --screenshot="$(cygpath -w "$PWD/out/once-chrome.png")" http://127.0.0.1:8765/ 2>&1 | tail -1
for x in https://example.com/ https://en.wikipedia.org/wiki/Hemoglobin https://news.ycombinator.com/ https://www.cloudflare.com/ https://www.apple.com/ https://www.sectigo.com/ https://www.digicert.com/ https://www.amazon.com/ https://www.entrust.com/ https://www.ssl.com/; do
  n=$(echo "$x" | tr -c 'a-z\n' '-'); time timeout 40 ./hemo.exe open "$x" then screenshot "out/$n.png" | cut -c1-200 | head -3
done
processes; sleep 10; processes
# Films are unpacked by several threads, inside of the locked process.
curl -fsSo site/film.mp4 https://interactive-examples.mdn.mozilla.net/media/cc0-videos/flower.mp4
cat > site/film.html <<'PAGE'
<!doctype html><title>Film</title><video id=v src=film.mp4 muted autoplay width=400></video><canvas id=c width=400 height=225></canvas><p id=p>waiting
<script>v.ontimeupdate = () => { if (!v.currentTime) return; const x = c.getContext('2d'); x.drawImage(v, 0, 0, 400, 225); const d = x.getImageData(0, 0, 400, 225).data; let n = 0; for (let i = 0; i < d.length; i += 4) n += d[i] > 60; p.textContent = `film ${v.videoWidth}x${v.videoHeight}, ${n > 9000 ? 'there is something to see' : 'dark'}` }</script>
PAGE
timeout 40 ./hemo.exe open http://127.0.0.1:8765/film.html then wait 'there is something to see' 15000 then screenshot out/film.png | tail -3
timeout 20 ./hemo.exe quit
sleep 1
processes
# A page that never listens again ends all the same when its browser dies.
echo '<title>Busy</title><script>setTimeout(() => { for (;;); }, 300)</script>' > site/busy.html
timeout 40 ./hemo.exe open http://127.0.0.1:8765/busy.html
processes
powershell -NoProfile -Command "Get-CimInstance Win32_Process -Filter \"Name='hemo.exe'\" | Where-Object CommandLine -like '*--serve*' | ForEach-Object { Stop-Process -Force -Id \$_.ProcessId }"
sleep 1
processes
{ echo '{"jsonrpc":"2.0","id":1,"method":"initialize","params":{"protocolVersion":"2025-06-18","capabilities":{},"clientInfo":{"name":"try","version":"1"}}}'; echo '{"jsonrpc":"2.0","method":"notifications/initialized"}'
  echo '{"jsonrpc":"2.0","id":2,"method":"tools/call","params":{"name":"open","arguments":{"url":"http://127.0.0.1:8765/"}}}'; sleep 5; } | timeout 30 ./hemo.exe mcp | cut -c1-600 | tee out/mcp.txt
echo "status $?"
./hemo.exe driver 4444 > out/driver.txt 2>&1 &
sleep 1
S=$(curl -s -d '{"capabilities":{"alwaysMatch":{"platformName":"windows"}}}' http://127.0.0.1:4444/session | tee out/session.json | sed 's/.*"sessionId":"\([^"]*\)".*/\1/'); cut -c1-600 out/session.json; echo
curl -s -d '{"url":"http://127.0.0.1:8765/"}' "http://127.0.0.1:4444/session/$S/url"; curl -s "http://127.0.0.1:4444/session/$S/title"; curl -s -X DELETE "http://127.0.0.1:4444/session/$S"; echo
processes
kill %2 || true; powershell -NoProfile -Command "Get-CimInstance Win32_Process -Filter \"Name='hemo.exe'\" | ForEach-Object { Stop-Process -Force -Id \$_.ProcessId }"
cat out/driver.txt
npm install --no-save --ignore-scripts --silent puppeteer-core@26.3.0 playwright-core
cat > suite.mjs <<'SUITE'
import puppeteer from 'puppeteer-core'
import { firefox } from 'playwright-core'
const at = 'http://127.0.0.1:8765/', executablePath = process.cwd() + '\\hemo.exe'
const b = await puppeteer.launch({ browser: 'firefox', executablePath })
const p = await b.newPage()
await p.goto(at)
await p.type('#n', 'Milk')
await p.click('button')
console.log('Puppeteer:', await b.version(), await p.$eval('#list', x => x.innerText), await p.evaluate(() => navigator.platform + ' ' + navigator.userAgent))
await b.close()
const f = await firefox.launch({ executablePath, channel: 'moz-firefox' })
const q = await f.newPage()
await q.goto(at)
await q.getByLabel('New').fill('Tea and more')
await q.getByLabel('New').press('ControlOrMeta+a')
await q.keyboard.type('Tea')
await q.getByRole('button', { name: 'Add' }).click()
console.log('Playwright:', await q.locator('#list').innerText())
await q.screenshot({ path: 'out/playwright.png' })
await f.close()
SUITE
timeout 60 node suite.mjs 2>&1 | tee out/suites.txt
sleep 1
processes
