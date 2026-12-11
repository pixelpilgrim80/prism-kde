#!/usr/bin/env python3
"""Refresh R7 package after final documentation; rerun its required checks."""
import json
from build_r7 import OUT,EVIDENCE,package,verify_package,sha

if __name__=='__main__':
    pkg,wallpaper=package()
    verify_package(pkg,wallpaper)
    result=json.loads((EVIDENCE/'battery-result.json').read_text())
    result.update(package_sha256=sha(pkg),final_documentation_included=True)
    (EVIDENCE/'battery-result.json').write_text(json.dumps(result,indent=2)+'\n')
    print('PASS final controller package and documentation verified')
