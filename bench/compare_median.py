#!/usr/bin/env python3
"""Aggregate bench_compare CSV into medians: variant,op,size,median_ms,min,max"""
import csv
import statistics
import sys
from collections import defaultdict

rows = defaultdict(list)
for row in csv.reader(open(sys.argv[1]) if len(sys.argv) > 1 else sys.stdin):
    if len(row) != 5 or int(row[3]) < 0:  # skip warmup rows
        continue
    rows[(row[0], row[1], row[2])].append(float(row[4]))
for (variant, op, size), vals in sorted(rows.items()):
    print(f"{variant},{op},{size},{statistics.median(vals):.3f},"
          f"{min(vals):.3f},{max(vals):.3f},n={len(vals)}")
