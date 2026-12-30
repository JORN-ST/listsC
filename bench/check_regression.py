#!/usr/bin/env python3
"""Fail if a benchmark is >3x slower than baseline (generous CI guard)."""
import csv, sys
def load(path):
    out={}
    for row in csv.reader(open(path)):
        if len(row)==3:
            try: out[(row[0],row[1])]=float(row[2])
            except ValueError: pass
    return out
cur, base = load(sys.argv[1]), load(sys.argv[2])
bad=[]
for k,v in base.items():
    if k in cur and v>0 and cur[k] > 3.0*v and cur[k]-v > 5.0:
        bad.append((k,cur[k],v))
for k,c,b in bad: print(f"REGRESSION {k}: {c:.3f} ms vs baseline {b:.3f} ms")
sys.exit(1 if bad else 0)
