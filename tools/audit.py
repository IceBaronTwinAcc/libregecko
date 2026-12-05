import csv
import sys
from collections import Counter, defaultdict
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path
from subprocess import PIPE, STDOUT, run
from tempfile import TemporaryDirectory


def main(source, staged, abi_files, report, compiler, nm, *flags):
    root = Path(source)
    staged = Path(staged)
    abi_files = abi_files.split(";")
    report = Path(report)
    with (root / "functions.tsv").open(newline="", encoding="utf-8") as manifest:
        rows = list(csv.DictReader(manifest, delimiter="\t"))

    def check(row):
        relative = row["source"]
        if not relative:
            return "no-source", "", ""
        path = root / relative
        if not path.is_file():
            return "missing-file", relative, ""
        adapted = Path(relative).relative_to("src")
        if adapted.as_posix() in abi_files:
            path = staged / adapted
        with TemporaryDirectory(dir=report.parent) as scratch:
            obj = str(Path(scratch) / "function.o")
            proc = run(
                [compiler, *flags, "-std=c++14", "-O2", "-c", str(path), "-o", obj],
                stdout=PIPE, stderr=STDOUT, text=True, encoding="utf-8", errors="replace",
            )
            if proc.returncode:
                return "compile-error", proc.stdout.strip(), ""
            symbols = run([nm, "-gP", obj], check=True, stdout=PIPE, text=True)
            if not any(line.split()[1] in {"T", "W"} for line in symbols.stdout.splitlines()):
                return "no-public-function", "object exports no function body", symbols.stdout
            return "compiled", "", symbols.stdout

    counts = Counter()
    definitions = defaultdict(set)
    references = defaultdict(set)
    with ThreadPoolExecutor(max_workers=4) as pool, report.open(
        "w", newline="", encoding="utf-8"
    ) as output:
        writer = csv.writer(output, delimiter="\t")
        writer.writerow(("address", "symbol", "source", "result", "diagnostic"))
        for row, (result, diagnostic, symbols) in zip(rows, pool.map(check, rows)):
            counts[result] += 1
            writer.writerow(
                (row["address"], row["name"], row["source"], result, diagnostic.replace("\n", "\\n"))
            )
            for entry in symbols.splitlines():
                symbol, kind, *_ = entry.split()
                if kind in {"U", "w", "v"}:
                    references[symbol].add(row["source"])
                elif kind in {"T", "D", "B", "R", "S", "G", "A"}:
                    definitions[symbol].add(row["source"])

    symbol_report = report.with_name("recovered-symbols.tsv")
    with symbol_report.open("w", newline="", encoding="utf-8") as output:
        writer = csv.writer(output, delimiter="\t")
        writer.writerow(("symbol", "result", "sources"))
        for name in sorted(references.keys() - definitions.keys()):
            writer.writerow((name, "no-strong-definition-in-audit", " ".join(sorted(references[name]))))
        for name, sources in sorted(definitions.items()):
            if len(sources) > 1:
                writer.writerow((name, "multiple-strong-definitions", " ".join(sorted(sources))))
    print(", ".join(f"{key}: {value}" for key, value in sorted(counts.items())))
    print(f"Object audit reports: {report}, {symbol_report}; no game was linked")


if __name__ == "__main__":
    main(*sys.argv[1:])
