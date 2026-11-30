# BlockTime
# Copyright (C) 2026 Dave Sloan
# SPDX-License-Identifier: GPL-3.0-or-later
#
# The flight-audit skill's first step: an inventory of one or more flight logs, so every event type gets a row in the
# audit's coverage table and the odd values stand out without reading 4 MB of JSON lines by eye.
#
#   python -I log_inventory.py [--events DIR] [--last N | FILE ...]
#
# Default events dir: %LOCALAPPDATA%\BlockTime\events. Reads only; prints to stdout.
#
# Per file: the span and the biggest gap between lines; then per event type its count, first and last time, and per
# field (nested objects flattened as a.b, lists by length) how many values were empty, null, 0 or false, with the
# distinct values when there are few, or the range for numbers. Fields named state, phase, result or reason also get
# their sequence of values in log order (runs collapsed), grouped by service, icao or role when the line has one.

import argparse
import collections
import json
import os
import pathlib
import sys
from datetime import datetime

SEQUENCE_KEYS = ("state", "phase", "result", "reason")
GROUP_KEYS = ("service", "icao", "role")
FEW = 8          # distinct values printed when there are at most this many
MAX_SEQ = 40     # sequence items printed per group


def parse_ts(text):
    try:
        return datetime.fromisoformat(text.replace("Z", "+00:00"))
    except (AttributeError, ValueError):
        return None


def flatten(obj, prefix="", depth=0, out=None):
    out = {} if out is None else out
    for key, value in obj.items():
        name = f"{prefix}{key}"
        if isinstance(value, dict) and depth < 2:
            flatten(value, name + ".", depth + 1, out)
        elif isinstance(value, list):
            out[name + "[len]"] = len(value)
        else:
            out[name] = value
    return out


class FieldStats:
    def __init__(self):
        self.count = 0
        self.empty = 0      # "" or null
        self.zero = 0       # 0, 0.0 or false
        self.values = collections.Counter()
        self.low = None
        self.high = None

    def add(self, value):
        self.count += 1
        if value is None or value == "":
            self.empty += 1
            return
        if value is False or (isinstance(value, (int, float)) and not isinstance(value, bool) and value == 0):
            self.zero += 1
        if isinstance(value, (int, float)) and not isinstance(value, bool):
            self.low = value if self.low is None else min(self.low, value)
            self.high = value if self.high is None else max(self.high, value)
        if len(self.values) <= FEW * 4:
            self.values[json.dumps(value)[:60]] += 1

    def describe(self):
        parts = [f"n={self.count}"]
        if self.empty:
            parts.append(f"empty/null={self.empty}")
        if self.zero:
            parts.append(f"zero/false={self.zero}")
        if len(self.values) <= FEW:
            parts.append("values " + ", ".join(f"{v}×{c}" for v, c in self.values.most_common()))
        elif self.low is not None:
            parts.append(f"range {self.low} .. {self.high}")
        else:
            parts.append(f"{len(self.values)}+ distinct")
        return "; ".join(parts)


def collapse(seq):
    out = []
    for item in seq:
        if not out or out[-1][0] != item:
            out.append([item, 1])
        else:
            out[-1][1] += 1
    text = [f"{v}" + (f"×{n}" if n > 1 else "") for v, n in out]
    if len(text) > MAX_SEQ:
        text = text[:MAX_SEQ] + [f"… {len(text) - MAX_SEQ} more"]
    return " → ".join(text)


def inventory(path):
    types = collections.OrderedDict()
    fields = collections.defaultdict(lambda: collections.defaultdict(FieldStats))
    sequences = collections.defaultdict(list)
    first = last = None
    gap = (0.0, None, None)
    prev = None
    bad = 0
    lines = 0
    with open(path, encoding="utf-8") as f:
        for raw in f:
            raw = raw.strip()
            if not raw:
                continue
            lines += 1
            try:
                line = json.loads(raw)
            except json.JSONDecodeError:
                bad += 1
                continue
            kind = line.get("type", "?")
            ts = parse_ts(line.get("ts"))
            if ts:
                first = first or ts
                last = ts
                if prev and (ts - prev).total_seconds() > gap[0]:
                    gap = ((ts - prev).total_seconds(), prev, ts)
                prev = ts
            entry = types.setdefault(kind, [0, line.get("ts"), line.get("ts")])
            entry[0] += 1
            entry[2] = line.get("ts")
            data = line.get("data")
            if not isinstance(data, dict):
                continue
            flat = flatten(data)
            for key, value in flat.items():
                fields[kind][key].add(value)
            for key in SEQUENCE_KEYS:
                if key in data and not isinstance(data[key], (dict, list)):
                    group = next((f"{g}={data[g]}" for g in GROUP_KEYS if g in data), "")
                    sequences[(kind, key, group)].append(data[key])

    print(f"=== {path}")
    print(f"lines {lines}, unreadable {bad}, from {first} to {last}")
    if gap[1]:
        print(f"biggest gap between lines: {gap[0]:.0f} s ({gap[1]} → {gap[2]})")
    print()
    for kind, (count, start, end) in types.items():
        print(f"## {kind}: {count} line(s), {start} … {end}")
        for key, stats in sorted(fields[kind].items()):
            print(f"   {key}: {stats.describe()}")
        for (k, key, group), seq in sequences.items():
            if k == kind:
                print(f"   sequence of {key}{' (' + group + ')' if group else ''}: {collapse(seq)}")
        print()


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    default_dir = pathlib.Path(os.environ.get("LOCALAPPDATA", "")) / "BlockTime" / "events"
    parser.add_argument("--events", type=pathlib.Path, default=default_dir)
    parser.add_argument("--last", type=int, default=0, help="the N most recent flight files")
    parser.add_argument("files", nargs="*", type=pathlib.Path)
    args = parser.parse_args()
    files = list(args.files)
    if args.last or not files:
        flights = sorted((args.events / "flights").glob("flight-*.jsonl"))
        files += flights[-(args.last or 1):]
    if not files:
        sys.exit(f"no flight files found under {args.events / 'flights'}")
    for path in files:
        inventory(path)


if __name__ == "__main__":
    sys.stdout.reconfigure(encoding="utf-8")
    main()
