#!/usr/bin/env bash
set -euo pipefail
# Run inside an MSYS2 MINGW64 or UCRT64 shell with the matching Qt 6 packages.
: "${MINGW_PREFIX:?Use an MSYS2 MINGW64 or UCRT64 shell}"
project_root=$(cd "$(dirname "$0")/../.." && pwd)
cd "$project_root"
build_dir="build/windows-qt6-${MSYSTEM,,}"
bundle_dir="build/gbcr-qt6-win64"
cmake -S gui -B "$build_dir" -G Ninja -DCMAKE_BUILD_TYPE=Release -DBUILD_TESTING=ON
cmake --build "$build_dir" --parallel 4
ctest --test-dir "$build_dir" --output-on-failure
# Clear only this generated distribution so old Qt/plugin versions cannot linger.
rm -rf "$bundle_dir"
mkdir -p "$bundle_dir"
cp "$build_dir/gbcr.exe" "$bundle_dir/"
windeployqt6 --release --no-translations --no-opengl-sw "$bundle_dir/gbcr.exe"
python gui/tools/deploy_runtime.py "$bundle_dir" --runtime "$MINGW_PREFIX/bin" --system "$(cygpath -u "${SYSTEMROOT:-C:\\Windows}")/System32"
cp gui/img/logo.ico "$bundle_dir/"
python - <<'PY'
from pathlib import Path
from zipfile import ZipFile, ZIP_DEFLATED
root = Path('build/gbcr-qt6-win64')
with ZipFile('build/gbcr-qt6-win64.zip', 'w', ZIP_DEFLATED) as archive:
    for path in sorted(root.rglob('*')):
        if path.is_file():
            archive.write(path, path.relative_to(root.parent))
print('Created build/gbcr-qt6-win64.zip')
PY
