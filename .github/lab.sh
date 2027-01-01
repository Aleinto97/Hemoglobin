mkdir -p lab-out; export BLOOD_TEST_TIMEOUT_MS=60000
for c in 0471a6005 6a50bf970 cd67c8e10 ceffd07d1 05f2e61ca 40593a678; do
  full=$(git ls-remote -q origin 2>/dev/null | head -0; echo $c)
  git fetch -q --depth=60 origin lab/bis1 2>/dev/null
  git checkout -q $c -- engine workspace.blood package.blood || { echo "no $c"; continue; }
  echo "== $c"; for i in 1 2; do blood test "page.nothing comes between the promise of an animation that is over and its event, also when a script saw the end in the middle of a frame" 2>&1 | tail -4; done
done
