export BLOOD_TEST_TIMEOUT_MS=120000; time timeout 5000 blood test engine/page 2>&1 | tee lab-out/test3.txt | tail -90
