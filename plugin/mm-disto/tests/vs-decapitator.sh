#!/usr/bin/env bash
# MM-DISTO contre le Soundtoys Decapitator (2026-12-11, Mika : "recale la disto sur les mesures", le plugin MM-DISTO).
# Sur le Mac, depuis la racine du depot :
#
#   bash plugin/mm-disto/tests/vs-decapitator.sh            la mesure complete des deux (quelques minutes)
#   bash plugin/mm-disto/tests/vs-decapitator.sh --quick    un essai rapide
#
# Les deux plugins installes sont mesures en boite noire, avec les memes signaux (plugin/mm-arp/tests/decap-measure/
# measure.py, pedalboard) : hors ligne, en memoire, AUCUN son ne sort des enceintes. Les circuits compares : A = TAPE,
# E = CONSOLE, N = IRON, T = WARM, P = HOT. Le Decapitator n'est jamais copie : seules les mesures vont dans le depot
# (plugin/mm-disto/tests/decap-results/). A la fin, le script propose de les committer et de les pousser.
set -euo pipefail

HERE="$(cd "$(dirname "$0")" && pwd)"
ROOT="$(cd "$HERE/../../.." && pwd)"
MEASURE="$ROOT/plugin/mm-arp/tests/decap-measure/measure.py"
OUT="$HERE/decap-results"

find_plugin() {
  for p in "$@"; do [ -e "$p" ] && { echo "$p"; return 0; }; done
  return 1
}
DECAP="${DECAP:-$(find_plugin /Library/Audio/Plug-Ins/VST3/Soundtoys/Decapitator.vst3 "$HOME/Library/Audio/Plug-Ins/VST3/Soundtoys/Decapitator.vst3" /Library/Audio/Plug-Ins/VST3/Decapitator.vst3 || true)}"
MMD="${MMDISTO:-$(find_plugin /Library/Audio/Plug-Ins/VST3/MM-DISTO.vst3 "$HOME/Library/Audio/Plug-Ins/VST3/MM-DISTO.vst3" || true)}"
if [ -z "$DECAP" ] || [ ! -e "$DECAP" ]; then
  echo "Decapitator.vst3 introuvable. Donne son chemin : DECAP=/chemin/Decapitator.vst3 bash $0" >&2
  exit 1
fi
if [ -z "$MMD" ] || [ ! -e "$MMD" ]; then
  echo "MM-DISTO.vst3 introuvable. Installe-le (plugin/mm-disto/INSTALL.md) ou donne son chemin : MMDISTO=/chemin/MM-DISTO.vst3 bash $0" >&2
  exit 1
fi
echo "Decapitator : $DECAP"
echo "MM-DISTO    : $MMD"

# Python a part (pedalboard, numpy) dans ~/.cache : rien d'installe ailleurs
VENV="$HOME/.cache/mm-decap-measure"
if [ ! -x "$VENV/bin/python" ]; then
  echo "Installation de pedalboard et numpy dans $VENV (une seule fois)..."
  python3 -m venv "$VENV"
fi
"$VENV/bin/pip" install -q --upgrade pip pedalboard numpy
PY="$VENV/bin/python"

mkdir -p "$OUT"
echo "1/4 Les parametres des deux plugins..."
"$PY" "$MEASURE" --plugin "$DECAP" --profile decapitator --list > "$OUT/decapitator-params.json"
"$PY" "$MEASURE" --plugin "$MMD" --profile mm-disto --list > "$OUT/mm-disto-params.json"
echo "2/4 La mesure du Decapitator..."
"$PY" "$MEASURE" --plugin "$DECAP" --profile decapitator "$@" --out "$OUT/decapitator.json"
echo "3/4 La mesure de MM-DISTO..."
"$PY" "$MEASURE" --plugin "$MMD" --profile mm-disto "$@" --out "$OUT/mm-disto.json"
echo "4/4 La comparaison..."
"$PY" "$MEASURE" --compare "$OUT/decapitator.json" "$OUT/mm-disto.json" | tee "$OUT/compare.txt"

# L'envoi : la derniere fois, les mesures ne sont pas arrivees dans le depot ; le script le fait et le verifie
echo
BRANCH="$(git -C "$ROOT" branch --show-current)"
echo "Les mesures sont dans $OUT"
read -r -p "Les committer et les pousser sur la branche $BRANCH ? [o/N] " ok
if [ "${ok:-n}" = "o" ] || [ "${ok:-n}" = "O" ]; then
  git -C "$ROOT" add "$OUT"
  git -C "$ROOT" commit -m "mesures MM-DISTO contre le Decapitator" || true
  git -C "$ROOT" push -u origin "$BRANCH"
  git -C "$ROOT" fetch -q origin "$BRANCH"
  if git -C "$ROOT" ls-tree -r --name-only "origin/$BRANCH" -- "plugin/mm-disto/tests/decap-results/compare.txt" | grep -q compare.txt; then
    echo "OK : les mesures sont sur GitHub (branche $BRANCH). Dis a Claude : c'est pousse, branche $BRANCH."
  else
    echo "ATTENTION : les mesures ne sont pas sur GitHub. Copie a Claude ce qui s'est affiche au-dessus." >&2
  fi
else
  echo "Rien d'envoye. Pour le faire plus tard :"
  echo "  git add plugin/mm-disto/tests/decap-results && git commit -m 'mesures MM-DISTO contre le Decapitator' && git push"
fi
