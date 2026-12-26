#!/usr/bin/env python3
import json
from pathlib import Path
import subprocess
import tempfile

binary = Path(__file__).resolve().parents[1] / "bin/bminor"
with tempfile.TemporaryDirectory() as tmp:
    path = Path(tmp) / "statements.bminor"
    src = "var x: integer = true;\nfunction f() { var a: array[void]; if (x) {} for (;;) {} }\n"
    path.write_text(src)
    args = [str(binary), "--highlight=none", "--diagnostics=json", str(path)]
    result = subprocess.run([*args, "--check-types"], text=True, capture_output=True)
    assert result.returncode == 1
    errors = json.loads(result.stderr)
    assert len(errors) == 3, errors
    assert all(e["phase"] == "semantic" and e["length"] > 0 for e in errors)
    assert "initializer type mismatch" in errors[0]["message"]
    assert src[errors[1]["offset"]:errors[1]["offset"]+errors[1]["length"]] == "void"
    assert "if condition requires boolean" in errors[2]["message"]
    default = subprocess.run(args, text=True, capture_output=True)
    assert default.returncode == 0 and json.loads(default.stderr) == []
    path.write_text("function f() { var n: integer = 1; for (; n < 2; n += 1) {} }\n")
    result = subprocess.run([*args, "--check-types"], text=True, capture_output=True)
    assert result.returncode == 0 and json.loads(result.stderr) == [], result.stderr
print("statement type CLI tests: PASS")
