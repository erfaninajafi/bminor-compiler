#!/usr/bin/env python3
"""Integration checks with a real JSON parser."""
import json
from pathlib import Path
import subprocess
import tempfile

ROOT = Path(__file__).resolve().parents[1]
BIN = ROOT / "bin/bminor"
def run(path, *args):
    return subprocess.run([str(BIN), "--diagnostics=json", *args, str(path)],
                          cwd=ROOT, capture_output=True, timeout=10)
def read(result, expected):
    assert result.returncode == expected, (result.returncode, result.stderr)
    data = json.loads(result.stderr.decode("utf-8"))
    assert isinstance(data, list)
    for d in data:
        assert {"severity","message","file","line","column","length","offset","valid","phase"} <= d.keys()
        assert d["severity"] in {"error","warning","info"}
        assert d["length"] >= 0
    return data

with tempfile.TemporaryDirectory() as tmp:
    path = Path(tmp) / 'source-"نمونه".bminor'
    path.write_text("function main(): integer { return 0; }\n", encoding="utf-8")
    assert read(run(path, "--highlight=none"), 0) == []
    path.write_bytes(b"function main(): integer { var bad: integer = 12ab; return @; }\n")
    data = read(run(path, "--highlight=none"), 1)
    assert any(d["phase"] == "lexer" and d["length"] == 4 and "12ab" in d["message"] for d in data)
    assert any(d["phase"] == "parser" for d in data)
    assert all(d["file"] == str(path) for d in data)
    for d in data:
        assert 0 <= d["offset"] <= len(path.read_bytes())
        assert d["offset"] + d["length"] <= len(path.read_bytes())
    output = Path(tmp) / "render.html"
    assert read(run(path, "--highlight=html", "--out", str(output)), 1)
    assert output.exists()
    path.write_bytes(b"function main(): integer { return \xff; }")
    assert read(run(path, "--highlight=none"), 1)
    path.write_text("function main(): integer { return 0;", encoding="utf-8")
    data = read(run(path, "--highlight=none"), 1)
    assert any(d["phase"] == "parser" and d["length"] == 0 for d in data)
print("diagnostic JSON CLI tests: PASS")
