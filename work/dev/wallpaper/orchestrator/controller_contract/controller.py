"""Use the receipt reader shipped by Wallpaper's integration package."""
from pathlib import Path
from runpy import run_path

_reader = Path(__file__).resolve().parents[2] / "integration/reused/controller_contract/controller.py"
load_generation = run_path(str(_reader))["load_generation"]
