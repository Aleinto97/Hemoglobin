export BLOOD_TEST_TIMEOUT_MS=200000; blood test engine/page/consent_tests.blood 2>&1 | tee lab-out/test.txt | tail -60
