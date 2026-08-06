#!/usr/bin/env python3
"""Convert gcc's `gcov --json-format` output into a Cobertura XML report.

Neither lcov nor gcovr is installed in the dev image, and both would be new
dependencies. gcc 15 can emit coverage as JSON directly, so this stdlib-only
script closes the gap. It is deliberately small: it computes line coverage for
Aegis's own sources and nothing else.

Prints a `TOTAL coverage: NN.N%` line, which is what the GitLab job's coverage
regex scrapes for the MR badge.
"""

import argparse
import gzip
import json
import os
import subprocess
import sys
import xml.etree.ElementTree as ET


def find_gcno_files(build_dir):
    for dirpath, _dirnames, filenames in os.walk(build_dir):
        for name in filenames:
            if name.endswith(".gcno"):
                yield os.path.join(dirpath, name)


def run_gcov(gcno_path, work_dir):
    """Runs gcov and returns the parsed JSON documents it produced."""
    # --stdout writes gzipped JSON on some gcc builds and plain JSON on others,
    # so handle both rather than guessing.
    result = subprocess.run(
        ["gcov", "--json-format", "--stdout", gcno_path],
        cwd=work_dir,
        capture_output=True,
        check=False,
    )
    raw = result.stdout
    if not raw:
        return []
    try:
        raw = gzip.decompress(raw)
    except (OSError, gzip.BadGzipFile):
        pass
    documents = []
    for chunk in raw.decode("utf-8", errors="replace").splitlines():
        chunk = chunk.strip()
        if not chunk:
            continue
        try:
            documents.append(json.loads(chunk))
        except json.JSONDecodeError:
            continue
    return documents


def collect(build_dir, root):
    """Returns {source_path: {line_number: hit_count}} for Aegis sources."""
    coverage = {}
    wanted = os.path.join(root, "backend")
    for gcno in find_gcno_files(build_dir):
        for document in run_gcov(gcno, build_dir):
            for entry in document.get("files", []):
                source = entry.get("file", "")
                if not os.path.isabs(source):
                    source = os.path.normpath(os.path.join(build_dir, source))
                if not source.startswith(wanted):
                    continue
                if "/third-party/" in source or "/umaa-cpp/" in source:
                    continue
                lines = coverage.setdefault(source, {})
                for line in entry.get("lines", []):
                    number = line.get("line_number")
                    if number is None:
                        continue
                    lines[number] = lines.get(number, 0) + line.get("count", 0)
    return coverage


def write_cobertura(coverage, root, output):
    total = 0
    covered = 0
    node = ET.Element("coverage", {"version": "1.0"})
    packages = ET.SubElement(node, "packages")
    package = ET.SubElement(
        packages, "package", {"name": "aegis", "line-rate": "0"}
    )
    classes = ET.SubElement(package, "classes")

    for source in sorted(coverage):
        lines = coverage[source]
        if not lines:
            continue
        relative = os.path.relpath(source, root)
        klass = ET.SubElement(
            classes,
            "class",
            {"name": relative.replace("/", "."), "filename": relative},
        )
        line_node = ET.SubElement(klass, "lines")
        for number in sorted(lines):
            hits = lines[number]
            total += 1
            if hits > 0:
                covered += 1
            ET.SubElement(
                line_node,
                "line",
                {"number": str(number), "hits": str(hits)},
            )

    rate = (covered / total) if total else 0.0
    node.set("line-rate", f"{rate:.4f}")
    package.set("line-rate", f"{rate:.4f}")

    os.makedirs(os.path.dirname(output) or ".", exist_ok=True)
    ET.ElementTree(node).write(output, encoding="utf-8", xml_declaration=True)
    print(f"TOTAL coverage: {rate * 100:.1f}%")
    return 0


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--build", default="build")
    parser.add_argument("--root", default=".")
    parser.add_argument("--output", default="coverage/cobertura.xml")
    args = parser.parse_args()

    build_dir = os.path.abspath(args.build)
    root = os.path.abspath(args.root)
    coverage = collect(build_dir, root)
    if not coverage:
        print("no coverage data found; was the build configured with "
              "-DAEGIS_COVERAGE=ON?", file=sys.stderr)
        return 1
    return write_cobertura(coverage, root, args.output)


if __name__ == "__main__":
    sys.exit(main())
