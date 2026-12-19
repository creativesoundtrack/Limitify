# Limitify

**Creative Audio Tools** - versione **1.0.1** - VST3 (Windows, macOS, Linux) + AU (macOS), solo stereo.

Limiter true-peak con **preset per gli store digitali e le piattaforme di streaming**: scegli Spotify, Apple Music, Deezer... e Limitify imposta
**Ceiling** (limite true-peak) e **Target** (loudness a cui la piattaforma normalizza). Sul pannello vedi subito dove sta il tuo master rispetto al target.

## Controlli

| Controllo | Cosa fa |
|---|---|
| **Gain** | Guadagno in ingresso al limiter, -12 / +24 dB (e' il "quanto spingere"). |
| **Ceiling** | Limite massimo in uscita, -6 / 0 dBTP (true peak, non solo picco campione). |
| **Release** | Tempo di rilascio 10 ms - 1 s. |
| **Stereo Link** | 100 % = stessa riduzione su L e R (immagine stabile); 0 % = canali indipendenti. |
| **Target** | LUFS a cui punta la piattaforma scelta (-24 / -6 LUFS). Serve solo ai misuratori: non cambia il suono. |
| **AUTO REL** | Rilascio dipendente dal programma: piu' veloce sui picchi brevi, piu' lento con limiting continuo (scala il valore di Release). |
| **TRUE PEAK** | Rilevamento inter-sample (oversampling 8x a 44.1/48/88.2/96 kHz). Spento = solo picchi campione. |

Doppio clic su un knob = valore predefinito.

## Misuratori (sul segnale in uscita, dopo il limiter)
- **IN / GR / OUT**: picco in ingresso (dopo Gain), riduzione di guadagno, picco in uscita; la linea rossa e' il Ceiling.
- **MOMENTARY / SHORT-TERM / INTEGRATED**: loudness ITU-R BS.1770-4 / EBU R128 (finestre 400 ms e 3 s; integrata con gating -70 LUFS assoluto e -10 LU relativo).
- **TRUE PEAK**: massimo (hold) in dBTP; diventa rosso se supera il Ceiling. Clic sulla cella o **RESET** per azzerarlo.
- **VS TARGET**: integrated - Target (verde entro +-0,5 LU, arancio se sei sopra).
- **PLATFORM GAIN**: di quanto la piattaforma alzerebbe/abbasserebbe il tuo master (Target - Integrated).
- **RESET** azzera anche la misura integrata: riavviala a ogni riproduzione del brano intero (o usa la riproduzione offline/bounce in tempo reale).

## Preset
Menu in alto. I preset di piattaforma cambiano **solo Ceiling e Target**; Gain, Release, Link e interruttori restano come li hai impostati.
Appena muovi Ceiling o Target il menu mostra "Custom" (muovere Gain/Release/Link non cambia il nome del preset di piattaforma).

| Gruppo | Preset (Ceiling / Target) |
|---|---|
| Default | Default -1 dBTP / -14 LUFS |
| Streaming | Spotify -1 / -14 · Spotify Loud -2 / -11 · Apple Music -1 / -16 · YouTube / YouTube Music -1 / -14 · Amazon Music -1 / -14 · Deezer -1 / -15 · Tidal -1 / -14 · SoundCloud -1 / -14 |
| Stores & download | Apple Digital Masters -1 / -16 · Bandcamp / Beatport -1 / -9 · Qobuz / Hi-Res download -1 / -14 · CD (Red Book) -0,3 / -9 |
| Broadcast & other | Podcast -1 / -16 · TV / Radio EBU R128 -1 / -23 · TV ATSC A/85 -2 / -24 · Club / DJ -0,5 / -8 |

**Fonte dei valori (verificati a dicembre 2026).** Spotify (Normal -14, Loud -11, raccomandato -1 dBTP, -2 dBTP se piu' forte di -14) e SoundCloud pubblicano i loro numeri. Apple Music, YouTube, Tidal, Amazon Music e Deezer
**non pubblicano** un valore ufficiale: i numeri sono quelli misurati/riportati dal settore. Gli store senza normalizzazione (Bandcamp, Beatport, CD, Club) non hanno un target ufficiale: -9 / -8 LUFS e' una **scelta di riferimento nostra** (master competitivo), non una specifica.
Le piattaforme possono cambiare in qualsiasi momento: Ceiling e Target restano modificabili. Elenco in `Source/PresetData.h`.

**Preset utente**: **SAVE** salva tutti i controlli in un file `.catlmf`, **LOAD** ne apre uno. Cartella proposta e letta dal menu:
- Windows: `%APPDATA%\Creative Audio Tools\Limitify\Presets`
- macOS: `~/Library/Application Support/Creative Audio Tools/Limitify/Presets`
- Linux: `~/.config/Creative Audio Tools/Limitify/Presets`

Formato `.catlmf` (JSON): `{ "format": "catlmf", "version": 1, "plugin": "Limitify", "name": "My Master", "gain": 6, "ceiling": -1, "release": 100, "link": 100, "target": -14, "auto": 1, "truepeak": 1 }`

## Motore
Look-ahead 2 ms + rilevatore true-peak (kernel a +-12 campioni, Kaiser) -> rilascio esponenziale (istantaneo in attacco) -> minimo mobile + media mobile (attacco lineare, senza click) sul segnale ritardato.
Latenza dichiarata all'host: circa 2,25 ms (108 campioni a 48 kHz). Sicurezza finale: clamp del picco campione al Ceiling. Ingressi NaN/inf sono azzerati.
Precisione verificata nei test: true peak in uscita entro +0,1 dB dal Ceiling su rumore limitato in banda (20 kHz) a 44.1 / 48 / 88.2 / 96 / 192 kHz, misurato con un interpolatore 16x indipendente. Segnali a banda piena fino a Nyquist non hanno un picco inter-sample ben definito.

## Licenza e prova gratuita
**7 giorni di prova** dal primo avvio; poi, senza licenza, il plug-in **emette silenzio**. Pulsante **LICENSE** in alto a destra: incolla la **chiave Payhip** (verifica online, **prodotto 4**) oppure un **seriale offline firmato** (`LMFY-...`). Dettagli e passi di configurazione in `docs/LICENSING.md`.

## Build
Requisiti: CMake >= 3.22, compilatore C++17. JUCE 8.0.15 (scaricato da CMake) oppure `-DJUCE_DIR=/percorso/JUCE` oppure `third_party/JUCE`.

    cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
    cmake --build build --target Limitify_VST3
    cmake --build build --target lmf_dsp_tests LimitifyTests && ctest --test-dir build --output-on-failure

Linux: pacchetti dev di ALSA, X11 (Xrandr, Xinerama, Xcursor, Xext, Xcomposite), freetype, fontconfig, GL, libcurl (per la licenza online). I test JUCE sulla GUI richiedono un display (`xvfb-run`).
Output: `build/Limitify_artefacts/Release/VST3/Limitify.vst3`. `-DLMF_LICENSING=OFF` compila senza licenza (build interne). Non compilare mai con `-ffast-math`.
CI: `.circleci/config.yml` (macOS + Windows, firma/notarizzazione opzionali: `docs/MACOS_SIGNING.md`) e `.github/workflows/build.yml`. macOS: `Tools/macos/` contiene l'installer per chi scarica lo zip.

JUCE 8 e' AGPLv3 oppure licenza commerciale JUCE: per distribuire binari closed-source serve la licenza commerciale JUCE.

## Numerazione versioni
Ogni modifica aumenta l'ultimo numero: 1.0.1 -> 1.0.2 -> ... -> 1.0.9 -> 1.1.0. La versione e' solo in `project(Limitify VERSION x.y.z ...)` in `CMakeLists.txt`.

(c) 2026 Creative Audio Tools - https://creativeaudiotools.com
