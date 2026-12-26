// The same work for several browsers, over Puppeteer: how long they take to start, to read one page and to read a whole website, and with how
// much memory. Linux only. For Hemoglobin and Chrome, with the documentation of Python as the website:
//
//     npm install puppeteer-core
//     curl -O https://docs.python.org/3/archives/python-3.15-docs-html.zip && unzip python-3.15-docs-html.zip
//     node pages.mjs python-3.15-docs-html hemo=../hemo chrome=/usr/bin/google-chrome
import { createServer } from 'node:http'
import { readdirSync, readFileSync } from 'node:fs'
import { extname, join, relative } from 'node:path'
import puppeteer from 'puppeteer-core'

const [folder, ...browsers] = process.argv.slice(2)
const TABS = 4, STARTS = 20
const TYPES = { '.html': 'text/html', '.css': 'text/css', '.js': 'text/javascript', '.svg': 'image/svg+xml', '.png': 'image/png' }

const files = new Map(readdirSync(folder, { recursive: true, withFileTypes: true }).filter(f => f.isFile())
    .map(f => join(f.parentPath, f.name)).map(path => ['/' + relative(folder, path), readFileSync(path)]))
const server = createServer((ask, answer) => {
    const path = decodeURI(new URL(ask.url, 'http://localhost').pathname), body = files.get(path)
    answer.writeHead(body ? 200 : 404, { 'Content-Type': TYPES[extname(path)] ?? 'application/octet-stream' }).end(body)
})
await new Promise(done => server.listen(0, '127.0.0.1', done))
const pages = [...files.keys()].filter(path => path.endsWith('.html')).sort().map(path => `http://127.0.0.1:${server.address().port}${path}`)

const start = program => puppeteer.launch(program.includes('hemo') ? { browser: 'firefox', executablePath: program } : { executablePath: program, args: process.getuid() ? [] : ['--no-sandbox'] })

async function read(tab, address) {
    await tab.goto(address)
    return tab.evaluate(() => [document.title, document.links.length, document.body.innerText.length])
}

/** The memory of a process and of all that it started, in MB. What several share counts once. */
function memory(of) {
    const children = new Map
    for (const pid of readdirSync('/proc').filter(name => /^\d+$/.test(name))) {
        try {
            const parent = readFileSync(`/proc/${pid}/stat`, 'utf8').replace(/.*\) . /s, '').split(' ')[0]
            children.set(parent, [...children.get(parent) ?? [], pid])
        } catch {}
    }
    let sum = 0
    for (const pids = [String(of)]; pids.length;) {
        const pid = pids.pop()
        pids.push(...children.get(pid) ?? [])
        try { sum += +readFileSync(`/proc/${pid}/smaps_rollup`, 'utf8').match(/^Pss: +(\d+)/m)[1] } catch {}
    }
    return sum / 1024
}

const rest = ms => new Promise(done => setTimeout(done, ms))
const median = numbers => numbers.sort((a, b) => a - b)[numbers.length >> 1]
const rows = {}
for (const [name, program] of browsers.map(b => b.split('='))) {
    const starts = []
    for (let i = 0; i < STARTS; i++) {
        const from = performance.now()
        const browser = await start(program)
        await read((await browser.pages())[0] ?? await browser.newPage(), pages[0])
        await browser.close()
        starts.push(performance.now() - from)
    }
    const browser = await start(program), left = [...pages], pid = browser.process().pid
    await read(await browser.newPage(), pages[0])
    await rest(2000)
    const alone = memory(pid)
    let most = 0, words = 0, running = true
    const watch = (async () => { while (running) { most = Math.max(most, memory(pid)); await rest(200) } })()
    const from = performance.now()
    await Promise.all(Array.from({ length: TABS }, async () => {
        const tab = await browser.newPage()
        while (left.length) words += (await read(tab, left.shift()))[2]
    }))
    const all = performance.now() - from
    running = false
    await watch
    await browser.close()
    rows[name] = {
        'start, read a page, end (ms)': Math.round(median(starts)),
        [`${pages.length} pages in ${TABS} tabs (s)`]: +(all / 1000).toFixed(1),
        'memory with one page (MB)': Math.round(alone),
        'most memory for all pages (MB)': Math.round(most),
        'characters read': words,
    }
}
console.table(rows)
server.close()
