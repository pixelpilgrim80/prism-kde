"""Load the one authority implementation from the sibling Controller package."""
from pathlib import Path
import sys

sys.path.insert(0, str(Path(__file__).resolve().parent.parent/'monet-kde-theme-controller'))
from writer_guard import deny_kde_write, export_schemes, revoke
