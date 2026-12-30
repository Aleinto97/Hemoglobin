# Only in a lab: each test of scripts that makes a page gives it a room for machine code. $1: after so many calls a function gets some, $2: after so many rounds.
cp labdoor/lab_door.txt engine/jit/lab_door.blood
sed -i 's/Dep { name: "engine", caps: \[\] }/Dep { name: "engine", caps: [], allow_ffi: true }/' package.blood
sed -i 's/^    caps: \[\]$/    caps: []\n    ffi: Ffi { symbols: ["memfd_create", "ftruncate", "mmap", "mprotect", "close", "__clear_cache", "@indirect"] }/' engine/package.blood
sed -i "s/^const HOT: u16 = .*/const HOT: u16 = $1/; s/^priv const HOT_LOOP: u64 = .*/priv const HOT_LOOP: u64 = $2/" engine/js/interpret.blood
for f in engine/js/*_tests.blood; do
    awk '/^test "/ { in_test = 1 } /^(priv |pub )?fn / { in_test = 0 } { print } in_test && match($0, /^ +let [a-z]+ = page\.Page\.new\(\)$/) { name = $2; lead = $0; sub(/let.*/, "", lead); print lead "provide { std.Unsafe, jit.LabCodes } { jit.open_lab(mut " name ") }" }' "$f" > /tmp/x && cp /tmp/x "$f"
done
grep -c "jit.open_lab" engine/js/*_tests.blood
