#!/usr/bin/env python3
"""Prepare lab-instrumented build of Q05-Q06-DEV without modifying source/."""
from pathlib import Path
import shutil
import subprocess
import sys


def replace_span(text, start, end, replacement):
    first = text.index(start)
    last = text.index(end, first)
    return text[:first] + replacement + text[last:]


def main():
    root = Path(__file__).resolve().parent.parent
    source = root / "source"
    dest = root / "lab-src"
    build = root / "build-lab"
    if dest.exists():
        shutil.rmtree(dest)
    (dest / "variant").mkdir(parents=True, exist_ok=True)
    shutil.copy2(source / "CMakeLists.txt", dest / "CMakeLists.txt")
    for item in ("desktop.h", "local_wallpaper_uri.h"):
        shutil.copy2(source / "variant" / item, dest / "variant" / item)

    desktop_txt = (source / "variant/desktop-autorita.cpp").read_text(encoding="utf-8")
    desktop_txt = replace_span(desktop_txt, "void legacyUnits()", "bool existsEntry(",
                               "void legacyUnits() {}\n\n")
    desktop_txt = replace_span(desktop_txt, "bool notifyChanges(", "Values schemeValues(",
                               '''bool notifyChanges(const Values &edits, bool paletteChanged)
{
    qInfo().noquote() << "FIXTURE_NOTIFY" << (paletteChanged ? "palette" : "config")
                      << edits.keys().join(',');
    return true;
}

''')
    needle = "            putCatalog(id, payload(filesTo[id]), filesFrom[id], prepared.value(id));"
    desktop_txt = desktop_txt.replace(
        needle,
        needle + '\n            if (qEnvironmentVariable("Q06_FAULT") == "file") _exit(92);',
        1,
    )
    needle = "        commitConfig(before, replacement, to);"
    desktop_txt = desktop_txt.replace(
        needle,
        needle + '\n        if (qEnvironmentVariable("Q06_FAULT") == "config" && !to.isEmpty()) _exit(93);',
        1,
    )
    (dest / "variant/desktop-autorita.cpp").write_text(desktop_txt, encoding="utf-8")

    live_txt = (source / "variant/prism-monet-live.cpp").read_text(encoding="utf-8")
    live_txt = replace_span(
        live_txt,
        '        require(!qEnvironmentVariableIsEmpty("WAYLAND_DISPLAY")',
        '        const auto settings',
        '        qInfo("FIXTURE ingresso Wayland/D-Bus privato");\n',
    )
    needle = "        LiveController controller(configured, true);"
    live_txt = live_txt.replace(
        needle,
        needle + '''
        QTimer fixture;
        QObject::connect(&fixture, &QTimer::timeout, &controller, [&controller] {
            if (QFileInfo::exists(qEnvironmentVariable("Q05_STOP"))) controller.stop();
            const auto tick = qEnvironmentVariable("Q05_TICK");
            if (QFileInfo::exists(tick) && QFile::remove(tick)) controller.onWallpaperChanged(0);
        });
        fixture.start(30);''',
        1,
    )
    (dest / "variant/prism-monet-live.cpp").write_text(live_txt, encoding="utf-8")

    subprocess.run(
        ["cmake", "-S", str(dest), "-B", str(build), "-G", "Ninja", "-DCMAKE_BUILD_TYPE=Release"],
        check=True,
    )
    subprocess.run(["cmake", "--build", str(build), "--parallel", "2"], check=True)


if __name__ == "__main__":
    main()
