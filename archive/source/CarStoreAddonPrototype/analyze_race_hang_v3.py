"""Summarize the read-only race observer's thread samples."""
from collections import defaultdict
from pathlib import Path
import re

path = Path(__file__).parent / "logs" / "RaceHangObserver-v3.log"
pattern = re.compile(
    r"THREAD sample=(\d+) elapsed=(\d+)s tid=(\d+) cpuMs=(\d+) "
    r"eip=([0-9A-F]+) module=(\S+)"
)
threads = defaultdict(list)
for line in path.read_text(encoding="utf-8", errors="replace").splitlines():
    match = pattern.search(line)
    if not match:
        continue
    sample, elapsed, tid, cpu, eip, module = match.groups()
    threads[int(tid)].append((int(sample), int(elapsed), int(cpu), int(eip, 16), module))

print(f"file={path} threads={len(threads)} samples={max((len(v) for v in threads.values()), default=0)}")
totals = []
for tid, entries in threads.items():
    if len(entries) < 2:
        continue
    delta = entries[-1][2] - entries[0][2]
    totals.append((delta, tid, entries))
for delta, tid, entries in sorted(totals, reverse=True)[:12]:
    modules = defaultdict(int)
    for entry in entries:
        modules[entry[4]] += 1
    print(
        f"tid={tid} samples={len(entries)} cpuDeltaMs={delta} "
        f"first={entries[0][1]}s last={entries[-1][1]}s "
        f"modules={dict(sorted(modules.items(), key=lambda x: -x[1]))} "
        f"lastEIP={entries[-1][3]:08X}"
    )

print("game-module samples:")
for tid, entries in threads.items():
    for sample, elapsed, cpu, eip, module in entries:
        if module.lower() == "speed.exe":
            print(f"tid={tid} sample={sample} elapsed={elapsed}s cpuMs={cpu} EIP={eip:08X}")
