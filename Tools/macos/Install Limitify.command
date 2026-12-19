#!/bin/bash
# Limitify by Creative Audio Tools - macOS installer (double-click it).
# First time only: macOS may say the file is from an unidentified developer -> right-click this file > Open > Open.
# It copies the plug-ins into your user Library (no password needed), removes the download quarantine flag
# and signs them locally, so that macOS Gatekeeper lets your DAW load them.
# Questo script copia i plug-in nella tua Libreria utente (senza password), toglie il blocco di quarantena e li firma in locale.

cd "$(dirname "$0")" || exit 1
VST3_DST="$HOME/Library/Audio/Plug-Ins/VST3"
AU_DST="$HOME/Library/Audio/Plug-Ins/Components"
ok=0

install_bundle () {   # $1 = bundle in this folder, $2 = destination folder
    [ -d "$1" ] || return 0
    mkdir -p "$2" || return 1
    rm -rf "$2/$1"
    cp -R "$1" "$2/" || { echo "ERROR: could not copy $1"; return 1; }
    xattr -dr com.apple.quarantine "$2/$1" 2>/dev/null
    xattr -cr "$2/$1" 2>/dev/null
    codesign --force --deep --sign - --timestamp=none "$2/$1" >/dev/null 2>&1 || echo "  (local signing skipped for $1)"
    echo "Installed: $2/$1"
    ok=1
}

echo "Limitify - installing..."
install_bundle "Limitify.vst3" "$VST3_DST"
install_bundle "Limitify.component" "$AU_DST"

if [ "$ok" = "1" ]; then
    killall -9 AudioComponentRegistrar >/dev/null 2>&1   # refreshes the Audio Unit list
    echo
    echo "Done. Restart your DAW and rescan the plug-ins."
    echo "Fatto. Riavvia il DAW e fai la scansione dei plug-in."
else
    echo "Nothing to install: put this file next to 'Limitify.vst3' / 'Limitify.component'."
fi
echo; read -n 1 -s -r -p "Press any key to close / Premi un tasto per chiudere"
