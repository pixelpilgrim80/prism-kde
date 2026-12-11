"""Lab-only bootstrap for flat legacy modules, allowing each new role to import alone.
This process owns its module namespace; no installed controller is embedded here.
"""
from pathlib import Path
import sys
sys.dont_write_bytecode=True
LEGACY=str(Path(__file__).resolve().parent/'reused')
if LEGACY not in sys.path:sys.path.insert(0,LEGACY)
from storage import identity,atomic_json,digest,Store
