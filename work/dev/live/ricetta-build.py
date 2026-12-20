# SPDX-License-Identifier: GPL-3.0-or-later
import hashlib
from pathlib import Path
import sys

sys.path.insert(0, str(Path(__file__).resolve().parent / "runtime"))
from catalogo import encode, recipe

build, output = map(Path, sys.argv[1:])
policy = recipe("", build, "static")
del policy["source_sha256"]
generation = "static-" + hashlib.sha256(encode(policy)).hexdigest()
policy["generation"] = generation
(output / "ricetta.json").write_bytes(encode(policy))
(output / "generation").write_text(generation + "\n")
