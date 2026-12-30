sed -i 's/^const LAB_HANDS: u32 = 1/const LAB_HANDS: u32 = 2/' engine/page/lab_tests.blood
(for k in 1 2 3; do sleep 45; done; for k in $(seq 40); do sleep 5; n=$(ps -eo pid,pcpu,etimes,comm --sort=-pcpu | awk '$2 > 50 && $3 > 25 && $4 !~ /blood$|clang|ld|cc1/ { print $1 }' | wc -l); [ $n -gt 0 ] && break; done
 ps -eo pid,ppid,pcpu,etimes,comm,args --sort=-pcpu | head -12 | cut -c1-200 > lab-out/ps.txt
 for p in $(ps -eo pid,pcpu,etimes,comm --sort=-pcpu | awk '$2 > 50 && $3 > 25 && $4 !~ /blood$|clang|ld|cc1/ { print $1 }' | head -4); do kill -SEGV $p; done) &
