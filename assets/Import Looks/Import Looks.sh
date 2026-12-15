#!/usr/bin/env bash
# Model Swap Framework: Import Looks (Linux and Steam Deck). Runs import_looks.py with OpenRAC's own Python.
here="$(cd "$(dirname "$0")" && pwd)"
cd "$HOME" || exit 1
# OpenRAC's folder: its own Python and its disc readers.
ok() { [ -n "$1" ] && [ -x "$1/python/bin/python3" ] && { [ -f "$1/extractor/level.py" ] || [ -f "$1/editor/level.py" ]; }; }
or=""
# 1. The mod writes the one running the game here at every start.
[ -f "$here/openrac-path.txt" ] && or="$(head -n 1 "$here/openrac-path.txt")"
ok "$or" || or=""
# 2. The launcher's usual places: installed (.deb, .rpm), or an AppImage while it runs.
if [ -z "$or" ]; then
  for d in "/usr/lib/OpenRAC Launcher/openrac" "/usr/lib64/OpenRAC Launcher/openrac" \
           "/opt/OpenRAC Launcher/openrac" /tmp/.mount_*/usr/lib/*/openrac; do
    if ok "$d"; then or="$d"; break; fi
  done
fi
while [ -z "$or" ]; do
  echo "OpenRAC's own folder was not found."
  echo
  echo "The easy way: close this window, start Ratchet and Clank: Going Commando once from the"
  echo "OpenRAC Launcher with Model Swap Framework turned on. The mod writes down where OpenRAC is,"
  echo "and Import Looks opens by itself if you have no looks yet; if it doesn't, run Import Looks"
  echo "again while the launcher is open."
  echo
  echo "Or show it where OpenRAC is now: the folder called \"openrac\" inside the OpenRAC Launcher's"
  echo "own folder, with python and extractor folders in it."
  echo
  read -r -p "Drag the openrac folder onto this window (or type its path), then press Enter: " or || exit 1
  or="${or%\'}"; or="${or#\'}"; or="${or%\"}"; or="${or#\"}"; or="${or#file://}"; or="${or%/}"
  [ -d "$or/openrac" ] && or="$or/openrac"
  if ! ok "$or"; then
    echo
    echo "That isn't OpenRAC's folder: it has no python/bin/python3 and extractor in it. Try again."
    echo
    or=""
  fi
done
printf '%s\n' "$or" > "$here/openrac-path.txt"
"$or/python/bin/python3" -B "$here/import_looks.py" --openrac "$or" "$@" || read -r -p "Press Enter to close."
