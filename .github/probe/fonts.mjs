// Which fonts Chrome takes on this system for the generic families, for languages, and for characters that the font of the page lacks. Goes away again.
import puppeteer from 'puppeteer-core'
const b = await puppeteer.launch({ executablePath: 'C:\\Program Files\\Google\\Chrome\\Application\\chrome.exe', headless: true, args: ['--no-first-run'] })
console.log(await b.version())
const p = await b.newPage()
const c = await p.createCDPSession()
await c.send('DOM.enable'); await c.send('CSS.enable')
async function fonts(html) {
  await p.setContent(`<!doctype html><body><span id=x>${html}</span>`)
  const { root } = await c.send('DOM.getDocument'), { nodeId } = await c.send('DOM.querySelector', { nodeId: root.nodeId, selector: '#x' })
  const { fonts } = await c.send('CSS.getPlatformFontsForNode', { nodeId })
  return fonts.map(f => `${f.familyName}${f.postScriptName && f.postScriptName.replace(/[- ]/g, '') !== f.familyName.replace(/ /g, '') ? ` (${f.postScriptName})` : ''}`).join(' + ')
}
const generic = ['serif', 'sans-serif', 'monospace', 'cursive', 'fantasy', 'system-ui', 'ui-sans-serif', 'ui-serif', 'ui-monospace', 'ui-rounded', 'emoji', 'math', 'BlinkMacSystemFont', '-apple-system', 'Helvetica', 'Helvetica Neue', 'Times', 'Courier', 'Arial', 'Segoe UI', 'Menlo', 'Monaco', 'Liberation Sans', 'DejaVu Sans', 'Roboto', 'Noto Sans', 'MS Shell Dlg', 'Geneva', 'Lucida Grande', 'Meiryo', 'MS Mincho', 'Yu Mincho', 'Batang', 'Noto Sans JP', 'Noto Sans CJK JP', 'none of these']
console.log('== families, for Latin text'); for (const f of generic) console.log(`${f}: ${await fonts(`<span style="font-family: ${f.includes(' ') ? `'${f}'` : f}">Hamburg 123</span>`)}`)
console.log('== bold and italic'); for (const f of ['system-ui', 'monospace', 'sans-serif']) for (const w of [300, 350, 500, 600, 700, 800, 900]) console.log(`${f} ${w}: ${await fonts(`<span style="font-family: ${f}; font-weight: ${w}">Hamburg</span>`)}; italic ${await fonts(`<span style="font-family: ${f}; font-weight: ${w}; font-style: italic">Hamburg</span>`)}`)
const samples = { ja: '日本語の文字', ko: '한국어 문자', 'zh-CN': '中文字体', 'zh-TW': '中文字體', 'zh-HK': '中文字體', ar: 'العربية', fa: 'فارسی', ur: 'اردو', he: 'עברית', hi: 'हिन्दी', bn: 'বাংলা', ta: 'தமிழ்', te: 'తెలుగు', kn: 'ಕನ್ನಡ', ml: 'മലയാളം', gu: 'ગુજરાતી', pa: 'ਪੰਜਾਬੀ', or: 'ଓଡ଼ିଆ', si: 'සිංහල', th: 'ไทย', lo: 'ລາວ', km: 'ខ្មែរ', my: 'မြန်မာ', ka: 'ქართული', hy: 'Հայերեն', am: 'አማርኛ', el: 'Ελληνικά', ru: 'Русский', vi: 'Tiếng Việt', bo: 'བོད་', mn: 'ᠮᠣᠩᠭᠣᠯ', chr: 'ᏣᎳᎩ', iu: 'ᐃᓄᒃᑎᑐᑦ', ii: 'ꆈꌠ' }
for (const family of ['', 'sans-serif', 'serif', 'monospace', 'system-ui']) { console.log(`== by language, font-family: ${family || 'none'}`); for (const [lang, text] of Object.entries(samples)) console.log(`${lang}: ${await fonts(`<span lang=${lang} style="${family && `font-family: ${family}`}">${text}</span>`)}; without lang ${await fonts(`<span style="${family && `font-family: ${family}`}">${text}</span>`)}; Latin ${await fonts(`<span lang=${lang} style="${family && `font-family: ${family}`}">abc</span>`)}`) }
console.log('== signs'); for (const s of ['→', '★', '☺', '☺️', '😀', '👍🏽', '🇸🇪', '1️⃣', '✓', '✔', '❤', '❤️', '∑', '∫', '𝐀', '𝒜', '⌘', '⏎', '▲', '●', '■', '♫', '½', '₿', '€', '№', '™', '①', '㎏', '㈱', '〒', '𠮷', '𐎀', '𓀀', '⠿', '🂡', '\u{1FAE8}', '\u{E000}', '⁂', '␣', '⌨', '🖥', '✂', '☎', 'ﬁ', 'ʻ', 'Ǆ', 'ẞ', '꜀', '𝄞']) console.log(`${s} U+${s.codePointAt(0).toString(16)}: ${await fonts(`<span style="font-family: sans-serif">${s}</span>`)}; in system-ui ${await fonts(`<span style="font-family: system-ui">${s}</span>`)}`)
await b.close()
