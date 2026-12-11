#!/bin/bash
# Maudite Machine : installe MM-RYTM et MM-ARP (VST3) sur un Mac en une ligne, sans la fenetre
# "Apple could not verify" (2026-12-06, Mika : "je veux que des gens puisse telecharger le vst.. et avoir un
# installer correcte"). L'installeur officiel (.pkg des releases mm-*-public, workflow Plugin public) est telecharge
# par curl, donc sans quarantaine, puis installe par la commande `installer` de macOS. Rien n'est desactive sur le Mac.
#
#   curl -fsSL https://mauditemachine.com/install/mac.sh | bash            # les deux plugins
#   curl -fsSL https://mauditemachine.com/install/mac.sh | bash -s rytm    # un seul : rytm ou arp
set -euo pipefail

BASE="https://github.com/mauditemachine/MauditeMachine/releases/download"
DIR="/Library/Audio/Plug-Ins/VST3"

say() { printf '\n\033[1;38;5;208m%s\033[0m\n' "$*"; }
die() { printf '\n\033[1;31m%s\033[0m\n' "$*" >&2; exit 1; }

[ "$(uname)" = "Darwin" ] || die "This installer is for macOS. On Windows, use the .exe from mauditemachine.com/download/"

case "${1:-all}" in
  rytm) LIST="rytm" ;;
  arp) LIST="arp" ;;
  all | both | "") LIST="rytm arp" ;;
  *) die "Unknown plugin: $1 (use rytm, arp or nothing for both)" ;;
esac

TMP="$(mktemp -d)"
trap 'rm -rf "$TMP"' EXIT

say "Maudite Machine - free VST3 plugins"
echo "Your Mac password is asked once, to install into $DIR."
echo "(Nothing shows while you type it. That is normal.)"
sudo -v || die "The password was refused. Run the line again."

for id in $LIST; do
  case "$id" in
    rytm) N="MM-RYTM" ;;
    arp) N="MM-ARP" ;;
  esac
  PKG="$TMP/$N-Installer-Mac.pkg"
  say "$N: downloading..."
  curl -fL --progress-bar -o "$PKG" "$BASE/mm-$id-public/$N-Installer-Mac.pkg" \
    || die "$N: download failed. Check your connection and run the line again."
  # Un .pkg est une archive xar : on refuse tout le reste (page d'erreur, fichier coupe)
  [ "$(head -c 4 "$PKG")" = "xar!" ] || die "$N: the file is not an installer. Run the line again."
  say "$N: installing..."
  sudo installer -pkg "$PKG" -target / || die "$N: the installation failed."
  [ -d "$DIR/$N.vst3" ] || die "$N: not found in $DIR after the installation."
  # Une ancienne copie telechargee par le navigateur peut garder la quarantaine : on la retire
  sudo xattr -dr com.apple.quarantine "$DIR/$N.vst3" 2>/dev/null || true
  echo "$N installed: $DIR/$N.vst3"
done

say "Done."
if pgrep -x Live >/dev/null 2>&1; then
  echo "Ableton Live is open: quit it and open it again to see the new plugin."
fi
echo "In your DAW, rescan the plug-ins. Ableton Live: Settings > Plug-Ins, turn on"
echo "\"Use VST3 Plug-in System Folders\", then Option-click Rescan."
echo "You will find it under Plug-Ins > Maudite Machine."
echo "Enjoy. If you want to support the plugins: https://ko-fi.com/mauditemachine"
