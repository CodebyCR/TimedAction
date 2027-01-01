#!/usr/bin/env python3
"""Builds the DocC documentation: the articles in TimedAction.docc and the API from the comments in the headers.

It needs macOS with Xcode, which contains both tools: Clang extracts the API, DocC creates the website.

    python3 docs/build_documentation.py build/documentation
"""

import json
import os
import subprocess
import sys
import tempfile
from pathlib import Path
from urllib.parse import unquote, urlparse

ROOT = Path(__file__).resolve().parent.parent
CATALOG = ROOT / "docs" / "TimedAction.docc"
REPOSITORY = "https://github.com/CodebyCR/TimedAction"
NAMESPACE = "TimedAction"
WRONG_LANGUAGE = '{name:"Objective-C",key:{api:"occ"'


def extract_api(target: Path) -> dict:
    sdk = subprocess.check_output(["xcrun", "--show-sdk-path"], text=True).strip()
    headers = sorted(str(header.relative_to(ROOT)) for header in (ROOT / "TimedActionLib").rglob("*.hpp"))
    subprocess.run(["xcrun", "clang++", "-extract-api", "-x", "c++-header", "-std=c++23", "-isysroot", sdk, f"-I{ROOT}",
                    *headers, f"--product-name={NAMESPACE}", "-o", str(target)], cwd=ROOT, check=True)
    return json.loads(target.read_text())


def is_documented(symbol: dict) -> bool:
    is_deprecated = any(entry.get("isUnconditionallyDeprecated") for entry in symbol.get("availability", []))
    return symbol["accessLevel"] == "public" and not is_deprecated and symbol["pathComponents"] != [NAMESPACE]


def tidy(graph: dict) -> dict:
    """Keeps only the public API, and removes the namespace: it has the same name as the whole library."""
    symbols = [symbol for symbol in graph["symbols"] if is_documented(symbol)]
    for symbol in symbols:
        if symbol["pathComponents"][0] == NAMESPACE:
            del symbol["pathComponents"][0]
        # Clang writes the path as it was included, like 'Scheduler/../Cron/Cron.hpp'
        if "location" in symbol:
            path = os.path.normpath(unquote(urlparse(symbol["location"]["uri"]).path))
            symbol["location"]["uri"] = Path(path).as_uri()

    identifiers = {symbol["identifier"]["precise"] for symbol in symbols}
    graph["symbols"] = symbols
    graph["relationships"] = [relationship for relationship in graph["relationships"]
                              if relationship["source"] in identifiers and relationship["target"] in identifiers]
    return graph


def build(output: Path) -> int:
    output.parent.mkdir(parents=True, exist_ok=True)
    with tempfile.TemporaryDirectory() as folder:
        graph_file = Path(folder) / "symbols" / f"{NAMESPACE}.symbols.json"
        graph_file.parent.mkdir()
        graph_file.write_text(json.dumps(tidy(extract_api(Path(folder) / "api.json"))))

        diagnostics_file = Path(folder) / "diagnostics.json"
        result = subprocess.run(["xcrun", "docc", "convert", str(CATALOG), "--additional-symbol-graph-dir", str(graph_file.parent),
                        "--fallback-display-name", NAMESPACE, "--fallback-bundle-identifier", "com.github.CodebyCR.TimedAction",
                        "--hosting-base-path", NAMESPACE, "--checkout-path", str(ROOT), "--source-service", "github",
                        "--source-service-base-url", f"{REPOSITORY}/blob/main",
                        "--diagnostics-file", str(diagnostics_file), "--output-path", str(output)],
                       cwd=ROOT, stdout=subprocess.PIPE, stderr=subprocess.STDOUT, text=True)
        if result.returncode != 0:
            sys.exit(result.stdout)
        diagnostics = json.loads(diagnostics_file.read_text())["diagnostics"]

    # DocC knows only Swift and Objective-C, so it shows the wrong name of the language
    names = [(script, script.read_text()) for script in (output / "js").glob("*.js")]
    names = [(script, text) for script, text in names if WRONG_LANGUAGE in text]
    if not names:
        sys.exit(f"The name of the language wasn't found in the scripts of DocC: {WRONG_LANGUAGE}")
    for script, text in names:
        script.write_text(text.replace(WRONG_LANGUAGE, WRONG_LANGUAGE.replace("Objective-C", "C++")))

    # DocC has no start page of its own
    (output / "index.html").write_text('<!DOCTYPE html><meta charset="utf-8"><title>Timed Action</title>'
                                       f'<meta http-equiv="refresh" content="0; url=documentation/{NAMESPACE.lower()}/">\n')

    # Comments in the headers may leave out parameters, but a broken link in an article is an error
    problems = [entry for entry in diagnostics if CATALOG.name in (entry.get("source") or "")]
    for entry in problems:
        line = entry.get("range", {}).get("start", {}).get("line", 0)
        print(f"{unquote(entry['source'])}:{line}: {entry['summary']}", file=sys.stderr)
    return 1 if problems else 0


if __name__ == "__main__":
    if len(sys.argv) != 2:
        sys.exit(__doc__)
    sys.exit(build(Path(sys.argv[1]).resolve()))
