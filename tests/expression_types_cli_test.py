#!/usr/bin/env python3
import json
from pathlib import Path
import subprocess
import tempfile

binary = Path(__file__).resolve().parents[1] / "bin/bminor"
with tempfile.TemporaryDirectory() as tmp:
    path = Path(tmp) / "types.bminor"
    path.write_text("function f(x: integer): integer { return x + 1; }\n")
    args = [str(binary), "--highlight=none", "--diagnostics=json", str(path)]
    result = subprocess.run([*args, "--check-types", "--ast"], text=True, capture_output=True)
    assert result.returncode == 0 and json.loads(result.stderr) == [], result.stderr
    assert any("BinaryExpr" in line and "type=integer" in line for line in result.stdout.splitlines())
    path.write_text("function f() { true + 1; 1 == false; missing + 2; }\n")
    result = subprocess.run([*args, "--check-types", "--ast", "--resolve-names"],
                            text=True, capture_output=True)
    assert result.returncode == 1
    errors = json.loads(result.stderr)
    assert len(errors) == 3, errors
    assert all(e["phase"] == "semantic" for e in errors)
    type_errors = [e for e in errors if "operator" in e["message"]]
    assert len(type_errors) == 2
    assert [path.read_text()[e["offset"]:e["offset"]+e["length"]] for e in type_errors] == ["+", "=="]
    assert "type=<error>" in result.stdout
    plain = subprocess.run(args, text=True, capture_output=True)
    assert plain.returncode == 0 and json.loads(plain.stderr) == []
print("expression type CLI tests: PASS")
