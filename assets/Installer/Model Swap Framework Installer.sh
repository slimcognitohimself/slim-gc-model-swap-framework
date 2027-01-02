#!/usr/bin/env bash
# Model Swap Framework Installer (Linux and Steam Deck), by Slim Cognito (MIT): the launcher at the top of the mod's
# folder. Runs the installer (assets/Import Looks/import_looks.py) with OpenRAC's own Python; its pages open in the web
# browser. Arguments go on to the installer (--console, --all, ...).
here="$(cd "$(dirname "$0")" && pwd)"
tool="$here/assets/Import Looks"
cd "$HOME" || exit 1
ok() { [ -n "$1" ] && [ -x "$1/python/bin/python3" ] && { [ -f "$1/extractor/level.py" ] || [ -f "$1/editor/level.py" ]; }; }
say() { # a message where the player sees it: this terminal, else a window
  if [ -t 1 ]; then printf '%s\n\n' "$1"
  elif command -v kdialog >/dev/null; then kdialog --title "Model Swap Framework Installer" --msgbox "$1"
  elif command -v zenity >/dev/null; then zenity --info --title="Model Swap Framework Installer" --text="$1"
  fi
}
or=""
# 1. The mod writes the OpenRAC folder running the game here at every start.
[ -f "$tool/openrac-path.txt" ] && or="$(head -n 1 "$tool/openrac-path.txt" | tr -d '\r')"
ok "$or" || or=""
# 2. The folders above the mod's (OpenRAC's data folder can sit inside its own), then the launcher's usual places.
if [ -z "$or" ]; then
  d="$here"
  for _ in 1 2 3 4 5 6 7 8 9 10; do
    d="$(dirname "$d")"
    for c in "$d" "$d/openrac"; do ok "$c" && { or="$c"; break 2; }; done
  done
fi
if [ -z "$or" ]; then
  for d in "/usr/lib/OpenRAC Launcher/openrac" "/usr/lib64/OpenRAC Launcher/openrac" "/opt/OpenRAC Launcher/openrac" \
           "$HOME/Applications/OpenRAC Launcher/openrac" /tmp/.mount_*/usr/lib/*/openrac; do
    if ok "$d"; then or="$d"; break; fi
  done
fi
# 3. Else asked (a terminal's prompt, or a folder window), and written down for next time.
about="OpenRAC's own folder wasn't found. The easy way: start Going Commando once from the OpenRAC Launcher with Model Swap Framework turned on (the mod writes down where OpenRAC is), then run the installer again. Or show it now: the folder called openrac inside the OpenRAC Launcher's own folder, with python and extractor folders in it."
while [ -z "$or" ]; do
  if [ -t 0 ]; then
    say "$about"
    read -r -p "Drag the openrac folder onto this window (or type its path), then press Enter: " or || exit 1
  elif command -v kdialog >/dev/null; then
    say "$about"; or="$(kdialog --title "The openrac folder" --getexistingdirectory "$HOME")" || exit 1
  elif command -v zenity >/dev/null; then
    say "$about"; or="$(zenity --file-selection --directory --title="The openrac folder")" || exit 1
  else
    exit 1
  fi
  or="${or%\'}"; or="${or#\'}"; or="${or%\"}"; or="${or#\"}"; or="${or#file://}"; or="${or%/}"
  [ -d "$or/openrac" ] && or="$or/openrac"
  ok "$or" || { say "That isn't OpenRAC's folder: it has no python/bin/python3 and extractor in it."; or=""; }
done
printf '%s\n' "$or" > "$tool/openrac-path.txt"
if [ -t 0 ]; then
  "$or/python/bin/python3" -B "$tool/import_looks.py" --openrac "$or" "$@" || read -r -p "Press Enter to close."
else
  exec "$or/python/bin/python3" -B "$tool/import_looks.py" --openrac "$or" "$@"
fi
