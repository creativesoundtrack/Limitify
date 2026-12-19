MIXING CONSOLE by Creative Audio Tools - macOS
=================================================

INSTALL (recommended)
  1. Unzip the download.
  2. Double-click "Install Limitify.command".
     The first time macOS may refuse: right-click the file > Open > Open.
  3. Restart your DAW and rescan plug-ins.

The installer copies the plug-ins to
  ~/Library/Audio/Plug-Ins/VST3/Limitify.vst3
  ~/Library/Audio/Plug-Ins/Components/Limitify.component   (Audio Unit)
and removes the macOS quarantine flag.

MANUAL INSTALL
  Copy the .vst3 to ~/Library/Audio/Plug-Ins/VST3 (or /Library/Audio/Plug-Ins/VST3 for all users),
  the .component to ~/Library/Audio/Plug-Ins/Components, then open Terminal and run:

    xattr -dr com.apple.quarantine ~/Library/Audio/Plug-Ins/VST3/"Limitify.vst3"
    xattr -dr com.apple.quarantine ~/Library/Audio/Plug-Ins/Components/"Limitify.component"

If the DAW still says the plug-in "cannot be opened" or is "damaged": System Settings > Privacy & Security >
scroll down > "Open Anyway" next to Limitify, then rescan.

INSTALLAZIONE (italiano)
  1. Decomprimi lo zip.
  2. Doppio clic su "Install Limitify.command" (la prima volta: tasto destro > Apri > Apri).
  3. Riavvia il DAW e fai la scansione dei plug-in.
  In alternativa copia a mano i file e lancia i comandi xattr scritti sopra.
