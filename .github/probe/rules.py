import re, subprocess, sys
s = open("seatbelt.blood").read()
rules = re.search(r'const RULES: str = "(.*)"', s).group(1).replace(chr(92) + chr(34), chr(34))
calls = [int(x) for x in re.search(r"const CALLS.*?\[u32; \d+\] = \[(.*?)\]", s, re.S).group(1).replace(",", " ").split()]
rest = " ".join(str(n) for n in range(1, 558) if n not in calls)
for name, r in [("ours", rules + "(deny syscall-unix (syscall-number %s))" % rest)]:
    print("==", name, flush=True)
    subprocess.run(["./rules", r])
