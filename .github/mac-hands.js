// The hands of somebody at a Mac, for mac-window.sh: osascript -l JavaScript .github/mac-hands.js STEP...
//   move X Y   click X Y [TIMES]   press X Y [cmd] [shift] [alt] [ctrl]   down X Y   drag X Y   up X Y   right X Y   wheel DX DY
//   key CODE [cmd] [shift] [alt] [ctrl]   hold CODE MS   type TEXT   wait MS
// Places count from the top left of the screen, in points. CODE is the number of a key on Apple's keyboards.
ObjC.import('Cocoa')
const FLAGS = { shift: 1 << 17, ctrl: 1 << 18, alt: 1 << 19, cmd: 1 << 20 }
const [DOWN, UP, RIGHT_DOWN, RIGHT_UP, MOVE, DRAG] = [1, 2, 3, 4, 5, 6]
// The keys of an American keyboard, and which of them need shift for that.
const CODES = { ' ': [49], '.': [47], '<': [43, 1], '>': [47, 1], '(': [25, 1], ')': [29, 1], _: [27, 1] }
;[...'asdfhgzxcv bqweryt'].forEach((c, i) => { if (c !== ' ') CODES[c] = [i] })
Object.assign(CODES, { o: [31], u: [32], i: [34], p: [35], l: [37], j: [38], k: [40], n: [45], m: [46] })
const post = e => { $.CGEventPost(0, e); delay(0.02) }
const flags = names => names.reduce((all, name) => all | FLAGS[name], 0)
const mouse = (kind, x, y, times = 1, names = []) => {
  const e = $.CGEventCreateMouseEvent($(), kind, { x, y }, kind === RIGHT_DOWN || kind === RIGHT_UP ? 1 : 0)
  $.CGEventSetIntegerValueField(e, 1, times)
  $.CGEventSetFlags(e, flags(names))
  post(e)
}
const key = (code, names, text, times = 1) => {
  for (let i = 0; i <= times; i++) {
    const e = $.CGEventCreateKeyboardEvent($(), code, i < times)
    $.CGEventSetFlags(e, flags(names))
    if (i > 0 && i < times) $.CGEventSetIntegerValueField(e, 8, 1), delay(0.06)
    if (text) $.CGEventKeyboardSetUnicodeString(e, text.length, text)
    post(e)
  }
}
function run(words) {
  // Where the mouse is.
  const now = $.NSEvent.mouseLocation
  let x = now.x, y = $.NSScreen.screens.objectAtIndex(0).frame.size.height - now.y
  const number = () => +words.shift()
  const place = () => { x = number(); y = number() }
  const names = () => { const all = []; while (words[0] in FLAGS) all.push(words.shift()); return all }
  while (words.length) {
    const step = words.shift()
    if (step === 'move') place(), mouse(MOVE, x, y)
    else if (step === 'click') {
      place()
      mouse(MOVE, x, y)
      const times = /^\d+$/.test(words[0]) ? number() : 1
      for (let i = 1; i <= times; i++) mouse(DOWN, x, y, i), mouse(UP, x, y, i)
    } else if (step === 'down') place(), mouse(MOVE, x, y), mouse(DOWN, x, y)
    else if (step === 'drag') {
      const [from_x, from_y] = [x, y]
      place()
      for (let i = 1; i <= 20; i++) mouse(DRAG, from_x + (x - from_x) * i / 20, from_y + (y - from_y) * i / 20)
    } else if (step === 'up') place(), mouse(UP, x, y)
    else if (step === 'right') place(), mouse(MOVE, x, y), mouse(RIGHT_DOWN, x, y), mouse(RIGHT_UP, x, y)
    else if (step === 'wheel') { const dx = number(), dy = number(); const e = $.CGEventCreateScrollWheelEvent2($(), 0, 2, dy, dx, 0); $.CGEventSetFlags(e, 0); post(e) }
    else if (step === 'press') { place(); const held = names(); mouse(MOVE, x, y, 1, held); mouse(DOWN, x, y, 1, held); mouse(UP, x, y, 1, held) }
    else if (step === 'key') { const code = number(); key(code, names()) }
    else if (step === 'hold') { const code = number(); key(code, [], undefined, number() / 80) }
    else if (step === 'type') for (const c of words.shift()) key(...CODES[c.toLowerCase()] ? [CODES[c.toLowerCase()][0], c !== c.toLowerCase() || CODES[c.toLowerCase()][1] ? ['shift'] : []] : [0, [], c])
    else if (step === 'wait') delay(number() / 1000)
    else throw new Error(`What is ${step}?`)
  }
}
