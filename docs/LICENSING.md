# Licenza - Limitify (prodotto 4)

Il plug-in ha **7 giorni di prova**; a prova finita senza licenza **emette silenzio**. Dal pulsante **LICENSE** (in alto a destra) si incolla:
- la **chiave Payhip** dell'acquisto (verificata online sul server Supabase condiviso `kServerUrl`, in `Source/LicenseServer.h`), oppure
- un **seriale offline firmato** (prefisso `LMFY-`, generato con `Tools/license/keygen.py`).

## Server condiviso (una sola cosa da aggiungere)
Limitify usa **lo stesso progetto Supabase** di Scoring Stage Reverb 2, Mastering Console e Mixing Console. Il plug-in invia solo `product = 4`; il server cerca la product secret key di Payhip nel secret **`PAYHIP_SECRET_4`**:

```
supabase secrets set PAYHIP_SECRET_4=<product secret key Payhip di Limitify>
```
(oppure Supabase -> Edge Functions -> Secrets -> `PAYHIP_SECRET_4`). La secret **non e' mai nel plug-in ne' nel repository**. Senza di essa il server risponde `not_configured` per il prodotto 4.
Mappa: `PAYHIP_SECRET` = Scoring Stage Reverb 2 (1), `PAYHIP_SECRET_2` = Mastering Console (2), `PAYHIP_SECRET_3` = Mixing Console (3), `PAYHIP_SECRET_4` = Limitify (4).
Verifica che la funzione `license` del server accetti `product = 4` (se ha una lista di prodotti ammessi, aggiungi il 4).

## Da fare prima di pubblicare
1. **`Source/LicensePublicKey.h`**: nel pacchetto c'e' una chiave **di sviluppo** (`kIsDevKey = true`), generata apposta per i test. Sostituisci il file con quello della TUA coppia di chiavi (la stessa gia' usata dagli altri plug-in: e' la chiave `ED25519_PRIVATE_KEY` del server), altrimenti i token firmati dal server reale **non verranno accettati**. Il namespace puo' essere `lmf::lic` oppure `ssr::lic`: `License.h` accetta entrambi. Con la chiave di produzione i test sui seriali di esempio vengono saltati automaticamente.
2. **`kBuyUrl`** (`Source/LicenseServer.h`): link Payhip di Limitify; vuoto = niente pulsante "Buy a licence".
3. Non inserire mai nel repository: `private.key`, `ED25519_PRIVATE_KEY`, `PAYHIP_SECRET_*`, il `.p12`.

## Dettagli
- La prova parte al primo avvio e si salva in `Creative Audio Tools/Limitify/state.dat` (dati utente + comuni) con checksum; l'orologio non puo' tornare indietro.
- Il thread audio legge solo un flag atomico (`licensing.allowed()`).
- Seriali offline: `python3 Tools/license/keygen.py issue --key private.key --name "Mario Rossi" --type permanent` (prodotto 4; un seriale di un altro plug-in viene rifiutato).
- Chiavi manuali online: il server usa il prefisso `P<n>` per i prodotti senza prefisso noto; il plug-in accetta qualsiasi chiave online di 6-100 caratteri stampabili.
- `-DLMF_LICENSING=OFF` compila senza licenza (build interne).
