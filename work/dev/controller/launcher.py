#!/usr/bin/env python3
import sys
from pathlib import Path
sys.path.insert(0,str(Path(__file__).resolve().parents[1]/"lib/monet-kde-theme-controller"))
if '--native-integration' in sys.argv:
    sys.argv.remove('--native-integration')
    from native_delivery import main
else:
    from controller import main
raise SystemExit(main())
