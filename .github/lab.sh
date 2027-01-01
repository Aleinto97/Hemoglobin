mkdir -p lab-out; export BLOOD_TEST_TIMEOUT_MS=60000
cat >> engine/page/lab_tests.blood <<'EOF'

test "zz what comes between" {
    let l = played("<style>@keyframes x { to { opacity: .9 } } .a, .b { animation: x 50ms }</style><div id=box></div>")
    let _ = l.eval("""
        var starts = 0, over = 0, frames = 0, log = []
        const note = x => log.push(x + '@' + (performance.now() % 10000).toFixed(1) + '/' + (document.timeline.currentTime % 10000).toFixed(1))
        const loop = () => { note('L'); if (over < 30 && frames++ < 60) for (let i = 0; i < 400; i++) requestAnimationFrame(i < 399 ? () => getComputedStyle(box).opacity : loop) }
        loop()
        for (let i = 0; i < 30; i++) {
          const e = document.createElement('p')
          e.style.animationDuration = 30 + i * 2.3 + 'ms'
          e.className = 'a'
          box.append(e)
          e.getAnimations()[0].finished.then(() => { note('f' + i); e.classList.remove('a') })
          e.addEventListener('animationstart', () => starts++)
          e.addEventListener('animationcancel', () => note('c' + i))
          e.addEventListener('animationend', () => { note('e' + i); e.classList.add('b'); over++ })
        }
        0
        """)
    l.run(900.0)
    let _ = dbg(l.eval("over + ' ' + starts"))
    let n = l.eval("log.length")
    let _ = dbg(n)
    for k in 0..12u64 { let _ = dbg(l.eval("log.slice(${k * 12}, ${k * 12 + 12}).join(' ')")) }
    assert false
}
EOF
sed -i 's/^            p\.tick_styles()\n            end_moves(mut p)$/X/' engine/web/motion.blood
awk '/^        \.EndMoves => \{$/ { print; print "            let _ = dbg(\"END step ${page.Step.index(p.screen.step)} since ${p.since - p.started} ticked ${p.screen.ticked - p.started} css ${p.css.now} ordered ${p.screen.ordered} news ${p.css.has_news()}\")"; next } { print }' engine/web/motion.blood > /tmp/m.new
cp engine/web/motion.blood /tmp/m.old; cp /tmp/m.new engine/web/motion.blood
blood test "page.zz what comes between" 2>&1 | tee lab-out/a.txt | tail -150
if ! grep -q "over\|executed=1" lab-out/a.txt; then cp /tmp/m.old engine/web/motion.blood; blood test "page.zz what comes between" 2>&1 | tail -150; fi
