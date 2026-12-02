#!/usr/bin/env bash
# SPDX-License-Identifier: GPL-3.0-or-later
# Run the spsm Windows test executables from the Qt probe staging directory,
# the same way as component-tests.sh. Close unresolved PE imports from
# toolchains/windows/deps/bin (hdf5.dll) the way package.py does.
#
# Do not pass -platform on the command line. native-lowering and fixture-import
# treat argv as optional fixture directories; QT_QPA_PLATFORM=offscreen is enough
# for the widget tests. An isolated Xvfb keeps Wine dialogs off the desktop.
set -euo pipefail
source "$(dirname "$0")/env.sh"
export QT_QPA_PLATFORM=offscreen
unset DISPLAY WAYLAND_DISPLAY XAUTHORITY GNOME_SETUP_DISPLAY
exec 9>"$MP_WIN_WORK/build/windows/build.lock"
flock -n 9 || { echo 'Another Windows build is running.' >&2; exit 1; }
stage="$MP_WIN_WORK/build/windows/qt-smoke"
[[ -f "$stage/platforms/qoffscreen.dll" ]] || {
  echo 'qt-smoke missing; running qt-probe.sh first.' >&2
  bash "$MP_WIN_SCRIPTS/qt-probe.sh"
}
[[ -f "$stage/platforms/qoffscreen.dll" ]] || { echo 'Run qt-probe.sh first.' >&2; exit 1; }
cp "$MP_WIN_WORK/toolchains/windows/redist/"*.dll "$stage/"
targets=(
  bts-spsm-native-lowering-tests
  bts-spsm-fixture-import-tests
  bts-spsm-passthrough-composite-tests
  bts-spsm-bitmap-options-tests
  bts-spsm-application-tests
  bts-spsm-asset-tests
)
xvfb-run -a env MP_WIN_BUILD_HEADLESS=1 cmake --build "$MP_WIN_WORK/build/windows/native" \
  --parallel "$MP_WIN_JOBS" --target "${targets[@]}"
for target in "${targets[@]}"; do
  cp "$MP_WIN_WORK/build/windows/native/bin/$target.exe" "$stage/"
done
pe_json="$MP_WIN_WORK/logs/windows/spsm-dll-closure.json"
search=(
  "$MP_WIN_QT/bin"
  "$MP_WIN_WORK/toolchains/windows/deps/bin"
  "$MP_WIN_WORK/toolchains/windows/redist"
)
close_pe() {
  python3 - "$pe_json" "$stage" "${search[@]}" << 'PY'
import json, shutil, sys
from pathlib import Path
data = json.loads(Path(sys.argv[1]).read_text())
stage = Path(sys.argv[2])
roots = [Path(p) for p in sys.argv[3:]]
names = sorted({entry["import"] for entry in data.get("unresolved") or []})
copied = 0
for name in names:
    dest = stage / name
    if dest.exists():
        raise SystemExit(f"DLL already staged but unresolved: {name}")
    candidates = [
        p for directory in roots for p in directory.glob("*")
        if directory.is_dir() and p.is_file() and p.name.casefold() == name.casefold()
    ]
    if not candidates:
        raise SystemExit(f"Unresolved DLL: {name}; see {sys.argv[1]}")
    shutil.copy2(candidates[0], dest)
    print(f"copied {name} from {candidates[0]}")
    copied += 1
print(f"extra_dlls_copied={copied}")
raise SystemExit(0 if copied else 1)
PY
}
for _ in 1 2 3 4; do
  if python3 "$MP_WIN_SCRIPTS/check-pe.py" "$stage" --output "$pe_json"; then
    break
  fi
  close_pe
else
  python3 "$MP_WIN_SCRIPTS/check-pe.py" "$stage" --output "$pe_json"
fi
for target in "${targets[@]}"; do
  "$MP_WIN_SCRIPTS/wine-headless.sh" "$stage/$target.exe"
  echo "$target: PASS"
done
