# Firma e notarizzazione su macOS

Senza nessuna firma, macOS mostra "... is damaged and can't be opened" per qualunque plug-in scaricato da
internet: non e' un difetto del file, e' il comportamento normale di Gatekeeper per un binario senza nessuna firma.

Il job `build-macos` di CircleCI ora firma **sempre** il VST3/AU, in uno dei due modi:

- **Firma ad-hoc (gratis, automatica, nessun account Apple).** Se non trova i sei segreti sotto, firma comunque il
  file con una firma "locale" senza certificato. Non toglie l'avviso, ma lo rende molto meno allarmante: da
  "is damaged, Move to Trash" (nessun modo di aprirlo) a "Apple could not verify ... are you sure you want to open
  it?" (un clic su **Open**, direttamente dal clic destro, senza Terminale). **Non e' una vera firma Apple e non
  e' notarizzazione**: resta un avviso, solo meno grave.
- **Firma Developer ID + notarizzazione vera (richiede un Apple Developer Program, 99 $/anno).** Se imposti i sei
  segreti sotto, il file viene firmato con un vero certificato Apple e notarizzato: nessun avviso per il cliente.

Finche' non imposti i segreti, resti sulla firma ad-hoc gratuita, che e' gia' un miglioramento rispetto a prima.

## 1. Apple Developer Program
Serve un account su https://developer.apple.com/programs/ (99 $/anno). Puoi iscriverti come privato o come
organizzazione ("Creative Audio Tools"); un'organizzazione richiede un numero D-U-N-S e richiede qualche giorno
in piu'. Per iniziare puoi usare l'account individuale e passare a organizzazione in seguito.

## 2. Certificato "Developer ID Application"
1. Apri **Keychain Access** sul tuo Mac (serve un Mac per questo passaggio, anche solo in prestito).
2. Menu Keychain Access -> Certificate Assistant -> Request a Certificate From a Certificate Authority: salva su
   disco una richiesta (.certSigningRequest).
3. Su https://developer.apple.com/account/resources/certificates -> "+" -> **Developer ID Application** -> carica
   la richiesta -> scarica il certificato generato (.cer) e fai doppio clic per installarlo nel tuo Keychain.
4. In Keychain Access, trova il certificato (categoria "My Certificates"), tasto destro -> **Export**: salvalo come
   file **.p12**, scegliendo una password (la userai sotto come `MACOS_CERTIFICATE_PASSWORD`).
5. Nel terminale: `base64 -i NomeFile.p12 | pbcopy` copia il contenuto codificato negli appunti: sara'
   `MACOS_CERTIFICATE_P12_BASE64`.
6. Il nome esatto dell'identita' di firma (`MACOS_CODESIGN_IDENTITY`) e' quello che vedi in Keychain Access sopra
   il certificato, del tipo `Developer ID Application: Creative Audio Tools (ABCDE12345)` (le ultime lettere/numeri
   tra parentesi sono il tuo Team ID).

## 3. Chiave API per la notarizzazione
1. Su https://appstoreconnect.apple.com/access/integrations/api -> **Keys** -> "+", ruolo **Developer**.
2. Scarica la chiave **una sola volta** (file `AuthKey_XXXXXXXXXX.p8`): se la perdi, devi generarne un'altra.
3. Annota **Key ID** (`MACOS_NOTARY_KEY_ID`) e **Issuer ID** (`MACOS_NOTARY_ISSUER_ID`), entrambi mostrati in quella
   pagina.
4. `base64 -i AuthKey_XXXXXXXXXX.p8 | pbcopy`: e' `MACOS_NOTARY_KEY_P8_BASE64`.

## 4. Imposta i segreti su CircleCI
Sul progetto, in **Project Settings -> Environment Variables**, aggiungi queste sei (mai nel codice, mai in chat):

| Nome | Valore |
|---|---|
| `MACOS_CERTIFICATE_P12_BASE64` | dal passo 2.5 |
| `MACOS_CERTIFICATE_PASSWORD` | la password scelta al passo 2.4 |
| `MACOS_CODESIGN_IDENTITY` | dal passo 2.6 |
| `MACOS_NOTARY_KEY_P8_BASE64` | dal passo 3.4 |
| `MACOS_NOTARY_KEY_ID` | dal passo 3.3 |
| `MACOS_NOTARY_ISSUER_ID` | dal passo 3.3 |

## 5. Verifica
Al prossimo push, nel log di CircleCI cerca lo step **"Sign + notarize macOS binaries"**. Se dice
"skipping signing", un segreto manca o e' scritto in modo diverso dal nome atteso. Se firma e notarizza, il VST3 e
l'AU dentro gli zip di `dist/` apriranno senza avvisi su qualunque Mac, senza bisogno del trucco del tasto destro.

La notarizzazione puo' impiegare qualche minuto: non interrompere la build se sembra ferma su quello step.

## Cosa non e' ancora fatto
- Firma lo stesso anche i build di GitHub Actions: oggi solo CircleCI firma; se distribuisci anche quegli artefatti,
  avranno lo stesso avviso finche' non aggiungiamo gli stessi passaggi li'.
- Un installer .pkg firmato (invece dello zip) e' piu' comodo per i clienti meno esperti, ma non e' ancora fatto.
