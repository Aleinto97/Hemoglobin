export BLOOD_TEST_TIMEOUT_MS=400000; time timeout 1500 blood test engine/js/native_tests.blood -k 'a script that another page' 2>&1 | tee lab-out/test0.txt | tail -60
