"""Проверки очистки на фиксированном IR и полного прогона Clang."""

import csv
from pathlib import Path
import subprocess
import sys
import tempfile
import unittest

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT / "tools"))
sys.dont_write_bytecode = True
from compare_ir import analyze, compare

ANALYZER, CLANG = sys.argv[1:]
sys.argv[1:] = []

HEADER = """
declare void @llvm.lifetime.end.p0(ptr)
declare void @llvm.memset.p0.i64(ptr, i8, i64, i1 immarg)
define void @sample(i16 %key, i1 %flag) {
entry:
"""
BUFFER = """  %buf = alloca [2 x i8]
  store i16 %key, ptr %buf
"""
ZERO = "  store i16 0, ptr %buf\n"
PUBLIC = "  call void @llvm.memset.p0.i64(ptr %buf, i8 42, i64 2, i1 false)\n"
END = "  call void @llvm.lifetime.end.p0(ptr %buf)\n"


class CompareTest(unittest.TestCase):
    def setUp(self):
        temp = tempfile.TemporaryDirectory()
        self.addCleanup(temp.cleanup)
        self.directory = Path(temp.name)

    def records(self, body):
        ir = self.directory / "fixture.ll"
        ir.write_text(HEADER + body + "  ret void\n}\n")
        return analyze(ANALYZER, ir, ir.with_suffix(".csv"), "sample", 0)

    def test_comparisons(self):
        baseline = self.records(BUFFER + ZERO)
        for body, state, regression in [(BUFFER + ZERO, "zeroed", False),
                                        (BUFFER, "secret", True), ("", "not_observed", False)]:
            with self.subTest(state=state):
                rows = list(compare({"O0": baseline, "O2": self.records(body), "O3": baseline}))
                row = next(row for row in rows if row[3] == "buffer buf")
                self.assertEqual(row[4:7], ["zeroed", state, "zeroed"])
                self.assertEqual("possible cleanup regression" in row[7], regression)

    def test_new_branch(self):
        branch = self.records("""  %condition = icmp eq i16 %key, 0
  br i1 %condition, label %left, label %right
left:
  ret void
right:
""")
        rows = list(compare({"O0": [], "O2": branch, "O3": []}))
        self.assertIn(["sample", "", "0", "secret_branch", 0, 1, 0, "O2: +1"], rows)

    def test_endpoints(self):
        conditional = """  br i1 %flag, label %clear, label %done
clear:
  store i16 42, ptr %buf
  br label %done
done:
"""
        other = "  %other = alloca [2 x i8]\n" + END.replace("%buf", "%other")
        for tail, state, endpoint in [
                (END, "secret", "lifetime.end"), (ZERO + END, "zeroed", None),
                (other, "secret", "ret void"), (PUBLIC, "public_overwrite", None),
                ("  store i8 42, ptr %buf\n", "secret", "ret void"),
                (conditional, "secret", "ret void"),
                (PUBLIC + "  store i16 %key, ptr %buf\n", "secret", "ret void")]:
            with self.subTest(tail=tail):
                rows = self.records(BUFFER + tail)
                self.assertEqual([r["description"] for r in rows if r["kind"] == "buffer_cleanup"], [state])
                findings = [r["instruction"] for r in rows if r["kind"] == "uncleared_buffer"]
                self.assertEqual(len(findings), int(endpoint is not None))
                if endpoint:
                    self.assertIn(endpoint, findings[0])

    @unittest.skipUnless(CLANG and not CLANG.endswith("-NOTFOUND"), "Clang недоступен")
    def test_compiler_run(self):
        output = self.directory / "comparison"
        subprocess.run([sys.executable, ROOT / "tools/compare_ir.py", ROOT / "examples/cleanup_comparison.c",
                        "--function", "cleanup_comparison", "--secret-arg", "0", "--clang", CLANG,
                        "--analyzer", ANALYZER, "--output", output], check=True)
        for level in ("O0", "O2", "O3"):
            self.assertTrue((output / (level + ".ll")).is_file())
            self.assertTrue((output / (level + ".csv")).is_file())
        with (output / "summary.csv").open(newline="") as stream:
            self.assertTrue(any(row["O0"] == "zeroed" for row in csv.DictReader(stream)))


if __name__ == "__main__":
    unittest.main()
