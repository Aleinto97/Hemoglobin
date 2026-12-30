sh labdoor/change.sh 1 3; git diff --stat | tail -5; time blood test engine/js engine/jit --timeout 90 2>&1 | tee lab-out/test.txt | tail -200
