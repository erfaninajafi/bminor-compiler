#!/usr/bin/env python3
import json
from pathlib import Path
import subprocess
import tempfile

binary = Path(__file__).resolve().parents[1] / "bin/bminor"
with tempfile.TemporaryDirectory() as tmp:
    source = Path(tmp) / "scope.bminor"
    source.write_text("var x: integer;\nfunction f(p: integer) { var x: integer; { var y: integer; } }\n")
    args = [str(binary), "--highlight=none", "--diagnostics=json", str(source)]
    plain = subprocess.run(args, text=True, capture_output=True)
    assert plain.returncode == 0 and json.loads(plain.stderr) == []
    result = subprocess.run([*args, "--scan-scopes", "--scan-declarations"], text=True, capture_output=True)
    assert result.returncode == 0, result.stderr
    assert "Scope 0 global" in result.stdout
    assert "Scope 1 parent=0" in result.stdout
    assert "Scope 2 parent=1" in result.stdout
    assert "[parameter] p: integer" in result.stdout
    messages = json.loads(result.stderr)
    assert len(messages) == 1 and messages[0]["severity"] == "warning"
    assert "shadows" in messages[0]["message"]
    source.write_text("function f(p: integer) { var p: integer; }\n")
    result = subprocess.run([*args, "--scan-scopes"], text=True, capture_output=True)
    assert result.returncode == 1
    messages = json.loads(result.stderr)
    assert len(messages) == 1 and "duplicate local declaration" in messages[0]["message"]
print("scoped declaration CLI tests: PASS")
