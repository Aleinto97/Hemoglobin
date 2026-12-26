// The hands of somebody at a Mac, for mac-window.sh: osascript -l JavaScript .github/mac-hands.js STEP...
//   move X Y   click X Y [TIMES]   down X Y   drag X Y   up X Y   right X Y   wheel DX DY   key CODE [cmd] [shift] [alt] [ctrl]   type TEXT   wait MS
// Places count from the top left of the screen, in points. CODE is the number of a key on Apple's keyboards.
ObjC.import('Cocoa')
const FLAGS = { shift: 1 << 17, ctrl: 1 << 18, alt: 1 << 19, cmd: 1 << 20 }
const [DOWN, UP, RIGHT_DOWN, RIGHT_UP, MOVE, DRAG] = [1, 2, 3, 4, 5, 6]
const post = e => { $.CGEventPost(0, e); delay(0.02) }
const mouse = (kind, x, y, times = 1) => {
  const e = $.CGEventCreateMouseEvent($(), kind, { x, y }, kind === RIGHT_DOWN || kind === RIGHT_UP ? 1 : 0)
  $.CGEventSetIntegerValueField(e, 1, times)
  post(e)
}
const key = (code, names, text) => {
  for (const down of [true, false]) {
    const e = $.CGEventCreateKeyboardEvent($(), code, down)
    $.CGEventSetFlags(e, names.reduce((all, name) => all | FLAGS[name], 0))
    if (text) $.CGEventKeyboardSetUnicodeString(e, text.length, text)
    post(e)
  }
}
function run(words) {
  let x = 0, y = 0
  const number = () => +words.shift()
  const place = () => { x = number(); y = number() }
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
    else if (step === 'wheel') { const dx = number(), dy = number(); post($.CGEventCreateScrollWheelEvent2($(), 0, 2, dy, dx, 0)) }
    else if (step === 'key') { const code = number(), names = []; while (words[0] in FLAGS) names.push(words.shift()); key(code, names) }
    else if (step === 'type') for (const c of words.shift()) key(0, [], c)
    else if (step === 'wait') delay(number() / 1000)
    else throw new Error(`What is ${step}?`)
  }
}
