# PRISM 5 development

Edit only the active component trees here: `classic/`, `material/` (RMCC),
`bridge/`, `wallpaper/`, `controller/` and `auto-follow/`. Git records
the imported release sources and their subsequent integration. The original
patch in `patches/` remains provenance. Normal builds do not apply it.

From the project root, configure once and reuse the same build directory:

```sh
cmake -S work -B work/.build -G Ninja -DCMAKE_BUILD_TYPE=Release
TMPDIR="$PWD/work/.build/scratch" cmake --build work/.build
ctest --test-dir work/.build --output-on-failure
```

CTest builds the private TGZ in `work/.build/package/` and exercises its
installed layout in a temporary directory within the same build tree. To
generate only the archive after building:

```sh
TMPDIR="$PWD/work/.build/scratch" cpack --config work/.build/CPackConfig.cmake -B "$PWD/work/.build/package"
```

The archive is for private development and offline verification. It ships
no service or autostart entry. No packaging step installs software or
applies KDE schemes. Automatic apply remains blocked at the conditional
commit boundary.

Classic and RMCC can be built without KDE by configuring with
`-DPRISM_BUILD_KDE=OFF`. Classic uses `Monet::Engine`; RMCC remains independent.
The full suite also reports the known RC failure
`dynamic_contrast.primitives` on this toolchain. The Classic replay golden
is checked without changes.
