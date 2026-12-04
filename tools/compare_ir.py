"""Сравнивает результаты анализа одной функции при трёх уровнях оптимизации."""

import argparse
from collections import Counter, defaultdict
import csv
from pathlib import Path
import re
import subprocess


LEVELS = ("O0", "O2", "O3")


def compile_ir(clang, source, level, ir):
    subprocess.run([clang, "-" + level, "-gline-tables-only", "-fno-discard-value-names",
                    "-S", "-emit-llvm", source, "-o", ir], check=True)


def analyze(analyzer, ir, report, function, argument, *, cleanup_exit=None):
    command = [analyzer, ir, "--function", function, "--secret-arg", str(argument),
               "--cleanup-details", "--csv", report]
    if cleanup_exit is not None:
        command.append("--check-cleanup")
    result = subprocess.run(command)
    expected_exit = 0 if cleanup_exit is None else cleanup_exit
    if result.returncode != expected_exit:
        raise RuntimeError(f"{ir} ({function}): expected exit {expected_exit}, got {result.returncode}")
    with report.open(newline="", encoding="utf-8") as stream:
        return list(csv.DictReader(stream))


def compare(reports):
    findings = defaultdict(Counter)
    buffers = defaultdict(dict)
    for level, records in reports.items():
        for row in records:
            location = (row["function"], row["source_file"], row["source_line"])
            if row["record_type"] == "finding":
                findings[(*location, row["kind"])][level] += 1
            elif row["kind"] == "buffer_cleanup":
                # Clang сохраняет имена локальных переменных при -fno-discard-value-names.
                match = re.match(r'\s*%([-\w.$]+) = alloca ', row["instruction"])
                name = match[1] if match and not match[1].isdigit() else "?"
                states = buffers[(*location, name)]
                states[level] = ("ambiguous" if name == "?" or level in states
                                 else row["description"])

    for (fn, file, line, kind), counts in sorted(findings.items()):
        values = [counts[level] for level in LEVELS]
        changes = [f"{level}: {count - values[0]:+d}" for level, count in zip(LEVELS[1:], values[1:])
                   if count != values[0]]
        yield [fn, file, line, kind, *values, ", ".join(changes)]
    for (fn, file, line, name), states in sorted(buffers.items()):
        values = [states.get(level, "not_observed") for level in LEVELS]
        changes = []
        for level, value in zip(LEVELS[1:], values[1:]):
            if values[0] in ("zeroed", "public_overwrite") and value == "secret":
                changes.append(f"{level}: possible cleanup regression")
        yield [fn, file, line, "buffer " + name, *values, ", ".join(changes)]


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("source", type=Path)
    parser.add_argument("--function", required=True)
    parser.add_argument("--secret-arg", required=True, type=int)
    parser.add_argument("--clang", default="clang")
    parser.add_argument("--analyzer", required=True)
    parser.add_argument("--output", type=Path, required=True)
    args = parser.parse_args()
    version = subprocess.check_output([args.clang, "--version"], text=True)
    # Отдельный каталог исключает смешение отчётов разных запусков.
    args.output.mkdir(parents=True, exist_ok=False)
    (args.output / "run.txt").write_text(
        f"{version}\nsource={args.source.resolve()}\nfunction={args.function}\nsecret_arg={args.secret_arg}\n",
        encoding="utf-8")
    reports = {}
    for level in LEVELS:
        ir = args.output / f"{level}.ll"
        compile_ir(args.clang, args.source, level, ir)
        reports[level] = analyze(args.analyzer, ir, ir.with_suffix(".csv"), args.function, args.secret_arg)
    with (args.output / "summary.csv").open("w", newline="", encoding="utf-8") as stream:
        writer = csv.writer(stream)
        writer.writerow(["function", "file", "line", "check", *LEVELS, "change_from_O0"])
        writer.writerows(compare(reports))


if __name__ == "__main__":
    main()
