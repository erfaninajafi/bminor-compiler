#!/usr/bin/env python3
import json
from pathlib import Path
import subprocess
import tempfile

ROOT = Path(__file__).resolve().parents[1]
BIN = ROOT / "bin/bminor"
with tempfile.TemporaryDirectory() as tmp:
    path = Path(tmp) / "global.bminor"
    def run(source, expected):
        path.write_text(source)
        result = subprocess.run([str(BIN), "--scan-declarations", "--diagnostics=json",
                                 "--highlight=none", "--ast", str(path)],
                                capture_output=True, timeout=10)
        assert result.returncode == expected, (result.stderr, result.stdout)
        return result.stdout.decode(), json.loads(result.stderr)
    out, errors = run("function f(x: integer): integer;\n"
                      "function main(): integer { return f(1); }\n"
                      "function f(y: integer): integer { return y; }", 0)
    assert errors == []
    assert "prototype=true" in out and "Global declarations:" in out
    assert "function(integer): integer" in out and "prototypes=1" in out
    out, errors = run("function f(x: integer): integer;\n"
                      "function f(x: char): integer { return 0; }", 1)
    assert len(errors) == 1 and errors[0]["phase"] == "semantic"
    assert "incompatible declaration" in errors[0]["message"]
print("global declaration CLI tests: PASS")
