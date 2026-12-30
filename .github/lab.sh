sed -i 's/^const LAB_HANDS: u32 = 1/const LAB_HANDS: u32 = 2/' engine/page/lab_tests.blood; time blood test engine/page --timeout 60 2>&1 | tee lab-out/test.txt | tail -150
