#!/usr/bin/env python3
"""Prepare exact and lab-instrumented builds of work/dev/live/ in a scratch directory
without modifying tracked source files."""
import os
from pathlib import Path
import shutil
import subprocess
import sys


def replace_span(text, start, end, replacement):
    first = text.index(start)
    last = text.index(end, first)
    return text[:first] + replacement + text[last:]


def resolve_paths():
    live_root = Path(__file__).resolve().parent.parent
    scratch = Path(os.environ.get("PRISM_LIVE_TEST_SCRATCH", str(live_root / ".test-build")))
    return live_root, scratch


def build_exact_and_lab(live_root=None, scratch=None):
    if live_root is None or scratch is None:
        live_root, scratch = resolve_paths()
    src_dir = live_root / "src"
    wallpaper_inc = live_root.parent / "wallpaper/native"
    cmake_tpl = f"""cmake_minimum_required(VERSION 3.28)
project(prism_monet_alpha_test LANGUAGES CXX)
find_package(Qt6 REQUIRED COMPONENTS Core Gui DBus)
find_package(KF6Config REQUIRED)
add_executable(prism-monet-alpha-bin variant/prism-monet-live.cpp variant/desktop-autorita.cpp)
set_target_properties(prism-monet-alpha-bin PROPERTIES AUTOMOC ON)
target_compile_features(prism-monet-alpha-bin PRIVATE cxx_std_20)
target_include_directories(prism-monet-alpha-bin PRIVATE "{wallpaper_inc}")
target_compile_definitions(prism-monet-alpha-bin PRIVATE PRISM_MONET_RELEASE="5.2.4-rc1-q06-test")
target_link_libraries(prism-monet-alpha-bin PRIVATE Qt6::Core Qt6::Gui Qt6::DBus KF6::ConfigCore)
"""
    # 1. Exact build (no seams)
    exact_src = scratch / "exact-src"
    exact_build = scratch / "build-exact"
    (exact_src / "variant").mkdir(parents=True, exist_ok=True)
    (exact_src / "CMakeLists.txt").write_text(cmake_tpl, encoding="utf-8")
    for name in ("desktop.h", "desktop-autorita.cpp", "prism-monet-live.cpp"):
        shutil.copy2(src_dir / name, exact_src / "variant" / name)
    subprocess.run(
        ["cmake", "-S", str(exact_src), "-B", str(exact_build), "-G", "Ninja", "-DCMAKE_BUILD_TYPE=Release"],
        check=True,
    )
    subprocess.run(["cmake", "--build", str(exact_build), "--parallel", "2"], check=True)

    # 2. Lab build (isolated offscreen seams)
    lab_src = scratch / "lab-src"
    lab_build = scratch / "build-lab"
    (lab_src / "variant").mkdir(parents=True, exist_ok=True)
    (lab_src / "CMakeLists.txt").write_text(cmake_tpl, encoding="utf-8")
    shutil.copy2(src_dir / "desktop.h", lab_src / "variant/desktop.h")

    desktop_txt = (src_dir / "desktop-autorita.cpp").read_text(encoding="utf-8")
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
    (lab_src / "variant/desktop-autorita.cpp").write_text(desktop_txt, encoding="utf-8")

    live_txt = (src_dir / "prism-monet-live.cpp").read_text(encoding="utf-8")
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
    (lab_src / "variant/prism-monet-live.cpp").write_text(live_txt, encoding="utf-8")

    subprocess.run(
        ["cmake", "-S", str(lab_src), "-B", str(lab_build), "-G", "Ninja", "-DCMAKE_BUILD_TYPE=Release"],
        check=True,
    )
    subprocess.run(["cmake", "--build", str(lab_build), "--parallel", "2"], check=True)
    return exact_build / "prism-monet-alpha-bin", lab_build / "prism-monet-alpha-bin"


if __name__ == "__main__":
    build_exact_and_lab()
