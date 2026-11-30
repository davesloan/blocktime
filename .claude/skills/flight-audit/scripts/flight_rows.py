# BlockTime
# Copyright (C) 2026 Dave Sloan
# SPDX-License-Identifier: GPL-3.0-or-later
#
# The flight-audit skill: every row the airline database stored for the last N flights, read-only, so the audit can
# compare what the log says happened with what settling kept (services, landing, money, checks, the review).
#
#   python -I flight_rows.py [--db PATH] [--last N | --flight ID ...]
#
# Default database: %LOCALAPPDATA%\BlockTime\blocktime.db (opened with mode=ro; nothing is written). --flight takes
# the database's flight_id. Large columns (the stored OFP, review texts) are cut to 200 characters.

import argparse
import os
import pathlib
import sqlite3
import sys

CUT = 200


def show(value):
    text = repr(value) if not isinstance(value, str) else value
    return text if len(text) <= CUT else text[:CUT] + f"… ({len(text)} chars)"


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    default_db = pathlib.Path(os.environ.get("LOCALAPPDATA", "")) / "BlockTime" / "blocktime.db"
    parser.add_argument("--db", type=pathlib.Path, default=default_db)
    parser.add_argument("--last", type=int, default=0)
    parser.add_argument("--flight", type=int, action="append", default=[])
    args = parser.parse_args()

    con = sqlite3.connect(f"file:{args.db.as_posix()}?mode=ro", uri=True)
    con.row_factory = sqlite3.Row
    ids = list(args.flight)
    if args.last or not ids:
        ids += [r[0] for r in con.execute("SELECT flight_id FROM flight ORDER BY flight_id DESC LIMIT ?",
                                          (args.last or 1,))]
    tables = [r[0] for r in con.execute("SELECT name FROM sqlite_master WHERE type = 'table' ORDER BY name")]
    with_flight = [t for t in tables if any(c[1] == "flight_id" for c in con.execute(f"PRAGMA table_info({t})"))]
    print(f"schema user_version {con.execute('PRAGMA user_version').fetchone()[0]}")
    for fid in sorted(ids):
        print(f"\n===== flight {fid}")
        for table in with_flight:
            rows = con.execute(f"SELECT * FROM {table} WHERE flight_id = ?", (fid,)).fetchall()
            if not rows:
                print(f"-- {table}: none")
                continue
            print(f"-- {table}: {len(rows)} row(s)")
            for row in rows:
                print("   " + ", ".join(f"{k}={show(row[k])}" for k in row.keys() if k != "flight_id"))
        # Ledger lines tied to the flight through its money lines, when the schema has that link.
        cols = [c[1] for c in con.execute("PRAGMA table_info(ledger_line)")]
        if "flight_money_line_id" in cols:
            rows = con.execute(
                "SELECT l.* FROM ledger_line l JOIN flight_money_line m USING (flight_money_line_id) "
                "WHERE m.flight_id = ?", (fid,)).fetchall()
            print(f"-- ledger_line (via flight_money_line): {len(rows)} row(s)")
            for row in rows:
                print("   " + ", ".join(f"{k}={show(row[k])}" for k in row.keys()))


if __name__ == "__main__":
    sys.stdout.reconfigure(encoding="utf-8")
    main()
