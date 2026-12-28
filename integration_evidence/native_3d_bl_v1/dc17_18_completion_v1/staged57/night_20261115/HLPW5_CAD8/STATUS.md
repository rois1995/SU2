# Remeshing SU2 con CAD 3D

**28 dicembre 2026 · Fase 1 aperta** · [Obiettivo richiesto](order.md) · [Dossier e riproduzione](README.md) · [Tempi](../../../../../../Handbook/ADAPTATION_TIMINGS.md)

La prova decisiva è un ciclo CFD → adattazione → trasferimento → CFD → seconda adattazione, con geometria verificata nelle due direzioni, celle valide, qualità, altezza degli strati, limiti di risorse e confronto con la ripartenza isolata. La mesh CAD di entrambi gli aerei viene ancora respinta al primo evento. Le verifiche H9 indicano che si riescono a estrudere gli strati nelle prove indicate. L'accettazione geometrica resta separata.

## Cosa è stato eseguito

| Caso e configurazione | Risultato osservato | Punto di arresto |
|---|---|---|
| ONERA M6 NativeMapped, sei rank, [688918](m6-stages.log) e [688949](m6-isolated.log) | Due adattazioni con trasferimento, 39 strati massimi e H9 superato. Riavvio della CFD finale riuscito per una iterazione. | Nel [confronto isolato dell'evento 2](m6-replay.log) le 345.071 posizioni e i sei campi iniziali coincidono. Cambia la distribuzione delle celle sui rank. La mesh finisce con 430.239 punti contro 431.169 e i quattro file differiscono. |
| M6 CAD IGES, [688975](m6-688975.log), ultimo binario di produzione `26f83e688e` | L'errore nel parametro della curva è risolto. Aggiornamento delle associazioni e H9 superati su 12.900 facce. | Con tolleranza 0,1 mm, 1.440 triangoli e 1.696 campioni inversi fuori soglia. Massimo misurato verso il CAD 0,443 mm. |
| M6 CAD IGES, controllo [688973](m6-688973.log) | Importazione nuova, limite angolare disattivato, tolleranza geometrica invariata. | 18 triangoli e 208 campioni inversi fuori soglia. Il massimo sale a 0,485 mm. Questo stato intermedio serve per le prove locali. |
| HLPW5 TC1 con STEP, job ricevuto 688889 | Ripartenza dal volume pre-BL. H9 superato su 394.194 facce, mediana 24 strati, massimo 38. | Job terminato con codice 1. STEP violato con 404 triangoli e 931 campioni inversi. Nessun trasferimento. |
| HLPW5 TC1, [688969](bidir.out) | Nuova misura della stessa superficie con il controllo del dominio attivo e della copertura. | 405 triangoli e 977 campioni inversi fuori soglia. Massimi campionati 1,1898 e 0,5467 in. Rimangono 317.054 triangoli e 5.550.263 celle inverse senza dimostrazione di copertura. |

Per M6 ho scelto l'IGES con bordo d'uscita a spessore finito della [Turbulence Modeling Resource](https://tmbwg.github.io/turbmodels/onerawingnumerics_val.html). Sulla mesh di ingresso [tutti i 19.506 vertici](m6-tmr.log) rispettano 0,1 mm. Lo STEP a spigolo vivo ne lascia 597 fuori soglia. Le campagne hanno configurazioni e versioni diverse. Le cifre nelle righe descrivono ciascuna prova separatamente.

## Prove su copie private

Su M6 il [controllo a stella completa](m6reader/ms1/result.log) trova 12 spigoli associati ai 18 triangoli fuori tolleranza di 688973. Si bloccano 7 posizionamenti, 3 distanze minime e 2 controlli di validità. La selezione ordinaria lascia 18 violazioni, la scansione estesa ne lascia 20. [Due sostituzioni congiunte di superficie e volume](m6plans/expanded/result.log) hanno superato la transazione C++ includendo tre celle che completano l'interfaccia. A parità di superficie totale di 15.833 triangoli, le violazioni misurate scendono da 18 a 10 in avanti e da 208 a 94 in senso inverso. Il massimo di 0,276 mm supera ancora 0,1 mm.

Sulla [porzione di fusoliera HLPW5](aftplans/trial/run.log) entrambe le transazioni proposte sono ammissibili. Il percorso ordinario ottiene lo stesso risultato locale di queste proposte dopo due passaggi. Restano 13 triangoli fuori tolleranza e un massimo di 0,54925 in sullo spigolo 261510–1552598. Il volume completo conferma che in questa regione e in una seconda regione sulla faccia 6 occorre cambiare la cavità oppure l'insieme dei vertici.

## Cosa richiede un intervento sul 3D

1. **Connettività della superficie e del volume.** Sulla stessa porzione di fusoliera in due rank, la migrazione mirata delle stelle porta le violazioni da 23 a 12 con 420 celle spostate. Il confronto con 1.676 spostamenti di FocusBorders ne lascia 13. Una connessione privata alternativa porta il massimo a 0,2565 in, ancora oltre 0,05. [Confronto a parità di ingresso](README.md#ownership-on-the-captured-aft-cavity).
2. **Attraversamento delle giunzioni CAD.** Le prove sulle stelle complete ammettono una triangolazione candidata per 3 delle 6 regioni M6 e per 2 delle 8 regioni HLPW5 più gravi. In una di queste il massimo campionato passa da 1,1898 a 0,0347 in. [Conteggio completo delle scelte](rim-choices.log). Sono prove locali su copie private. In produzione il massimo resta 1,1898 in.
3. **Tre regioni M6** attraversano più supporti IGES. Anche permettendo a ciascun triangolo una faccia diversa, nessuna combinazione dei soli vertici presenti supera i controlli in queste regioni. Sul **WingTip** rimangono senza copertura tre spigoli con traccia vincolata, `(8235,8236)`, `(25525,25526)` e `(25523,25524)`. I primi due hanno soluzioni vicine ma orientamento inaccettabile. Sul terzo nessuna soluzione interna al trim è abbastanza vicina. [Verifica sulle 8 e 27 facce attive](rim-edges.log).
4. **Cavità di volume.** La [verifica indipendente](aftplans/independent/verify.log) usa le coordinate binarie del volume completo. A guscio esterno invariato nessuna delle 80 triangolazioni esaminate sulla faccia 7 e delle 16 sulla faccia 6 si può riempire con i soli vertici presenti. Su entrambe le cavità è impossibile anche collegare tutte le facce a un unico punto nuovo. La prova non riguarda triangolazioni con altri vertici o con un'interfaccia diversa.
5. **Certificato e restart.** Il controllo deve dimostrare la copertura anche tra i campioni. La [prova 688966](auth-after.log) conferma l'identità delle associazioni iniziali dopo la ricarica. Resta da rendere ripetibile la distribuzione dell'evento 2. Il caso sintetico con più piani laterali distinti da rispettare insieme resta aperto.

## Passaggio di consegne

Il punto di decisione R2 è la transazione fra superfici adiacenti e volume. Il limite di 128 celle, il contatto, le tolleranze per marker e la positività restano in vigore. I chiamanti interessati sono `RunCADPatches`, `RunCADMultiApexReconnection`, `PatchRepair`, `FocusBorders`, `StateSurfaceGeometry` e la gestione delle tracce in `BoundaryParameterState`. Per il restart confrontare la ripartizione in `ReadBLFreeBase` con lo stato in memoria. Per la copertura usare i controesempi e le misure di `CertifyHausdorff`. Le scelte aperte sono in [QUESTIONS_FOR_REVIEWER.md](../QUESTIONS_FOR_REVIEWER.md).

Sul motore condiviso G1 ha riprodotto i fallimenti storici, G2, G3 fisico, 481 e G4 sono passati. [GQ](prefix-pair.json), [G3 esatto e saved_current](bl-results.json) falliscono contro il riferimento storico. [G5 689003](g5-off/identity.json) supera entrambi gli eventi fisici e fallisce tutti e sei i confronti binari. Il confronto GQ su CFDHub riproduce la stessa differenza anche con il vecchio binario.

Sul caso STEP misto la lettura della base pre-BL riutilizzava gli ID della mesh estrusa. La [verifica sui file originali](base-after.log) ora ricostruisce tutte le 104 associazioni. Nei nuovi run [689047](channel/payone/cad8_disk.o689047) e [689048](channel/paytwo/cad8_disk.o689048) il riavvio dà gli stessi 1.648 tetraedri e tutte le facce orientate del continuo. [Coincidono anche le associazioni e la mobilità](mixed-facets.log). L'identità dei file resta fallita. In seriale differisce il restart CFD, a due rank cambiano anche 318 ID e 96 riferimenti a triangoli dello stesso piano. [689034](checkcurveio/prefix-review.json) e [689038](checkcurveio/bl-results.json) si riferiscono al binario precedente.

**Sequenza successiva.** Accettare entrambe le campagne 3D, quindi eseguire NACA 0012 transonico analitico e RAE2822 ricostruito dai punti. L'ottimizzazione complessiva viene per ultima. I controlli G4 eseguiti finora proteggono il motore condiviso e non coprono i due casi 2D.
