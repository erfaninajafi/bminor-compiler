#!/usr/bin/env python3
import json
from pathlib import Path
import subprocess
import tempfile

binary = Path(__file__).resolve().parents[1] / "bin/bminor"
with tempfile.TemporaryDirectory() as tmp:
    path = Path(tmp) / "names.bminor"
    path.write_text("function f(p: integer) { var x: integer; x = p; x += p; print(x); }\n")
    args = [str(binary), "--highlight=none", "--diagnostics=json", str(path)]
    result = subprocess.run([*args, "--scan-declarations", "--scan-scopes", "--resolve-names"],
                            text=True, capture_output=True)
    assert result.returncode == 0 and json.loads(result.stderr) == [], result.stderr
    assert "Scope 1 parent=0" in result.stdout and "Resolved references:" in result.stdout
    assert "x id=" in result.stdout and "references=3 used=true" in result.stdout
    assert "write at " in result.stdout and "read-write at " in result.stdout
    path.write_text("function f() { print(x); var x: integer; print(noSuch); }\n")
    result = subprocess.run([*args, "--resolve-names"], text=True, capture_output=True)
    assert result.returncode == 1
    errors = json.loads(result.stderr)
    assert len(errors) == 2, errors
    assert all(e["phase"] == "semantic" and e["severity"] == "error" for e in errors)
    assert "before declaration" in errors[0]["message"] and errors[0]["length"] == 1
    assert "undefined identifier" in errors[1]["message"] and errors[1]["length"] == 6
    default = subprocess.run(args, text=True, capture_output=True)
    assert default.returncode == 0 and json.loads(default.stderr) == []
print("name resolution CLI tests: PASS")
