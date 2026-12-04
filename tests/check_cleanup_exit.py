"""Проверяет код завершения и причину результата на скомпилированном примере."""

import csv
from pathlib import Path
import subprocess
import sys
import tempfile


clang, analyzer, source, level = sys.argv[1:]
expected_code, expected_state = {"O0": (0, "zeroed"), "O3": (2, "secret")}[level]
with tempfile.TemporaryDirectory() as directory:
    ir = Path(directory) / "example.ll"
    report = ir.with_suffix(".csv")
    subprocess.run([clang, "-" + level, "-S", "-emit-llvm", source, "-o", ir], check=True)
    result = subprocess.run([analyzer, ir, "--function", "cleanup_comparison", "--secret-arg", "0",
                             "--check-cleanup", "--cleanup-details", "--csv", report])
    if result.returncode != expected_code:
        sys.exit(f"{level}: expected exit {expected_code}, got {result.returncode}")
    with report.open(newline="", encoding="utf-8") as stream:
        rows = [row for row in csv.DictReader(stream) if row["function"] == "cleanup_comparison"]
    states = [row["description"] for row in rows if row["kind"] == "buffer_cleanup"]
    uncleared = any(row["record_type"] == "finding" and row["kind"] == "uncleared_buffer" for row in rows)
    if states != [expected_state] or uncleared != (level == "O3"):
        sys.exit(f"{level}: unexpected cleanup report: {rows}")
    print(f"{level}: exit {result.returncode}, buffer {expected_state}, uncleared_buffer={uncleared}")
