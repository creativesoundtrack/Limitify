# Changelog

## 1.0.4
- Fix ASSIST: premendo ASSIST e poi play il conteggio parte. Prima molti DAW richiamavano `prepareToPlay` all'avvio del play e l'ascolto veniva disarmato. Ora resta armato (mostra "ARMED - PRESS PLAY") e un nuovo `prepareToPlay` con lo stesso sample rate non azzera la misura.

## 1.0.3
- **ASSIST**: scegli il preset (Target e Ceiling), premi ASSIST, fai suonare TUTTO il brano e premi APPLY (o ferma il trasporto dopo almeno 10 s: applica da solo). Limitify imposta il Gain che porta il loudness integrato del brano limitato al Target senza superare il Ceiling.

## 1.0.2
- Fix build macOS/Windows: License.h accetta LicenseServer.h e LicensePublicKey.h dichiarati nel namespace di un altro plug-in (mc::lic, ssr::lic, lmf::lic).

## 1.0.1
- Prima versione: limiter true-peak look-ahead con Gain, Ceiling, Release, Stereo Link, Target, AUTO REL, TRUE PEAK.
- 16 preset di piattaforma (streaming, store/download, broadcast) che impostano Ceiling e Target; SAVE / LOAD di preset utente `.catlmf`.
- Misuratori: IN / GR / OUT, LUFS momentary, short-term, integrated (BS.1770-4), true peak hold, differenza dal target e "platform gain".
- Grafica, colori, font e logo come Minimal Simple Reverb / Scoring Stage Reverb 2.
- Licenza: prova di 7 giorni, chiave Payhip (prodotto 4, server condiviso) o seriale offline `LMFY-`; senza licenza il plug-in e' muto.
