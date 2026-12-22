#!/usr/bin/env python3
"""Check internally consistent measurement files and render a sample histogram."""
import argparse
import csv
import math
from collections import Counter
from pathlib import Path
from html import escape

def require(test, message):
    if not test:
        raise ValueError(message)

def read_summary(path):
    summary = {}
    for line in path.read_text().splitlines():
        if "=" not in line:
            raise ValueError(f"{path}: malformed line")
        key, value = line.split("=", 1)
        require(key not in summary, f"duplicate summary field {key}")
        summary[key] = value
    return summary

def verify(folder):
    summary = read_summary(folder / "chain_summary.txt")
    with (folder / "chain_samples.csv").open(newline="") as stream:
        reader = csv.DictReader(stream)
        require(reader.fieldnames == ["cycle", "latency_ns", "correct"], "unexpected CSV columns")
        samples = [(int(r["cycle"]), int(r["latency_ns"]), int(r["correct"])) for r in reader]
    def number(key):
        value = int(summary[key])
        require(value >= 0, f"negative value: {key}")
        return value
    sent, completed, missed = (number(k) for k in ("sent","completed","timeouts"))
    interrupted = number("interrupted")
    low, high, over, invalid = (number(k) for k in ("min_ns","max_ns","over_200us_count","invalid_results"))
    elapsed = float(summary["elapsed_s"])
    mean = float(summary["mean_ns"])
    step = number("csv_every")
    require(1 <= step <= 1000, "invalid sample step")
    require(1 <= number("payload_size") <= 1400 and 1 <= number("process_iters") <= 32, "invalid computation settings")
    require(1 <= number("timeout_ms") <= 10000 and number("requested_s") > 0, "invalid run settings")
    require(summary["run_status"] in ("finished","threshold_stop","interrupted"), "unknown run status")
    require(interrupted <= 1 and (interrupted == 0 or summary["run_status"] == "interrupted"), "incorrect interrupted count")
    require(sent == completed + missed + interrupted, "cycle counters disagree")
    require(len(samples) == number("sample_count"), "sample count differs")
    require(len(samples) <= completed, "too many samples")
    require(all(1 <= i <= sent and low <= t <= high and ok in (0,1) for i,t,ok in samples), "sample outside valid range")
    require(all(a[0] < b[0] for a,b in zip(samples,samples[1:])), "duplicate or unordered cycles")
    sampled_over = [(i,t) for i,t,_ in samples if t > 200000]
    require(len(sampled_over) <= over and sum(not ok for _,_,ok in samples) <= invalid, "sample counters disagree")
    require(over <= completed and invalid <= completed, "summary counters disagree")
    require(bool(samples) == bool(completed), "missing initial sample")
    require(not over or bool(sampled_over), "missing first threshold exceedance")
    allowed_extra = {samples[0][0]} if samples else set()
    if sampled_over:
        allowed_extra.add(sampled_over[0][0])
    require(all(i % step == 0 or i in allowed_extra for i,_,_ in samples), "unexpected sampling cycle")
    require(math.isfinite(mean) and low <= mean <= high, "mean outside min/max")
    require(completed or low == high == mean == 0, "nonzero latency for zero completed cycles")
    require((over > 0) == (high > 200000), "threshold and max differ")
    require(summary["transport"] in ("raw","udp"), "unknown transport")
    require(math.isfinite(elapsed) and elapsed > 0, "invalid duration")
    if summary["run_status"] == "finished":
        require(elapsed + 0.001 >= number("requested_s"), "run ended too early")
    rate = float(summary["cycles_per_minute"])
    calculated = 60*completed/elapsed
    require(math.isfinite(rate) and abs(calculated-rate) < max(2,calculated*0.001), "rate inconsistent")
    print(f"{folder}: files OK; transport={summary['transport']}; "
          f"samples={len(samples)}; over={over}; "
          f"latency={'PASS' if completed and over == 0 else 'FAIL'}; "
          f"rate={'PASS' if rate >= 100000 else 'FAIL'}; "
          f"correctness={'PASS' if completed and invalid == 0 else 'FAIL'}")
    return summary, samples

def plot(folder, summary, samples):
    # Exactly 200 µs satisfies the inclusive upper bound.
    counts=Counter(10 if t>200000 else min(9,t//20000) for _,t,_ in samples)
    width,height=850,430
    top,left,bottom=70,65,330
    max_count=max(counts.values(),default=1)
    colors=["#2474ac"]*10+["#d05a42"]
    svg=[f'<svg xmlns="http://www.w3.org/2000/svg" width="{width}" height="{height}" viewBox="0 0 {width} {height}">',
         '<rect width="100%" height="100%" fill="white"/>',
         f'<text x="65" y="30" font-size="21" font-family="sans-serif">Sampled chain latency · {escape(summary["transport"])} · {escape(summary["elapsed_s"])} s</text>',
         f'<text x="65" y="51" font-size="13" fill="#555" font-family="sans-serif">{len(samples)} sampled cycles; threshold 200 µs; not all cycles</text>',
         f'<path d="M {left} {top} V {bottom} H 820" stroke="#555" fill="none"/>']
    for i in range(11):
        n=counts[i]; x=left+8+i*68; h=245*n/max_count
        svg.append(f'<rect x="{x}" y="{bottom-h:.2f}" width="48" height="{h:.2f}" fill="{colors[i]}"/>')
        if n: svg.append(f'<text x="{x+24}" y="{max(top,bottom-h-5):.2f}" text-anchor="middle" font-size="12">{n}</text>')
        label=f'{i*20}–{(i+1)*20}' if i<10 else '&gt;200'
        svg.append(f'<text x="{x+24}" y="{bottom+20}" text-anchor="middle" font-size="12">{label}</text>')
    svg.append('<text x="440" y="395" text-anchor="middle" font-size="15">Latency, µs</text></svg>')
    (folder/"timing_hist.svg").write_text("\n".join(svg),encoding="utf-8")

if __name__=="__main__":
    parser=argparse.ArgumentParser()
    parser.add_argument("folder", type=Path, nargs="?")
    parser.add_argument("--plot",action="store_true")
    parser.add_argument("--require-completed",action="store_true",help="fail if run did not finish normally or produced incorrect or zero results")
    args=parser.parse_args()
    folders=[args.folder] if args.folder else sorted(Path(__file__).resolve().parent.parent.glob("results/*/"))
    count=0
    for folder in folders:
        if not (folder/"chain_summary.txt").exists(): continue
        summary,samples=verify(folder)
        if args.plot: plot(folder,summary,samples)
        if args.require_completed:
            require(summary["run_status"] == "finished" and int(summary["completed"]) > 0 and int(summary["invalid_results"]) == 0,
                    "functional run failed")
        count+=1
    if not count: raise SystemExit("No measurement summaries found")
