# HLPW5, stella di volume e triangolazione della parete

[Ipotesi, sorgenti e controlli](design.md). [Compilazione privata](build_wall.py), [riproduzione](replay_wall.inc), [lancio](wall.sge) e [differenza rispetto al solver](volume_wall.patch). Il confronto seriale riunisce le partizioni della base del 689469. Confronta il codice esistente e la variante a parità di proprietario. Non misura lo scambio a sei rank.

## Primo rifiuto del 689548

Il [controllo](goal_wall1/direct-run/run.log) riproduce 232 violazioni in avanti, 1,0547635980316565 in di massimo e una giunzione valida su 2.731.218 celle e 214.110 triangoli a parete. Sui 515 spigoli distinti delle facce coinvolte, [Place](goal_wall1/direct-run/placement.csv) accetta 403 proposte e respinge 112 volte la piega della normale di un figlio, inclusi 48–218 sulla fusoliera e 25525–1629246 sulla tip. In CNativeLocalSurfaceGeometry3D.cpp il controllo di orientamento richiede un prodotto scalare sopra 0,05 per ciascun figlio rispetto al genitore. La posizione non basta a definire una superficie ammissibile. La fusoliera supera la prova ipotetica del volume e fallisce questa prova di superficie. La tip le fallisce entrambe. Il sondaggio allo stato finale è distinto dalle sei chiamate multiapice effettive sulla fusoliera durante 689469.

R3. Dopo la prima misura il lettore si arresta per spazio modellato insufficiente, prima del confronto. Avevo assegnato alla proiezione di memoria il limite della somma degli RSS. CNativeRemesher3D e NativeRemeshRun distinguono i due limiti. Il nuovo lettore prende i 196.608 MiB modellati dal medesimo run.cfg e conserva il controllo AdmittedContactPass. Il tetto effettivo è sempre 19.073 MiB, verificato anche con ulimit sul processo singolo. [Primo script](goal_wall1/wall.sge) e [primo lettore](goal_wall1/replay_wall.inc).

R5. Il [test seriale](goal_wall1/serial.log) fallisce la prima volta alla riga 838 di CAD-7D.1 e poi alla riga 853. La [variante iniziale](goal_wall1/volume_wall.patch) consente ai tre tetraedri di diventare quattro lasciando lo spigolo 1–2 interno. In CAD-9 questo è esplicitamente ammesso. In CAD-7D la sostituzione deve eliminare lo spigolo anche dal volume. Diagnosi dalle 23:51 alle 00:03 CET. Unica correzione di collegamento, si passa lo spigolo da escludere al riempimento per l'operazione CAD-7D. La ricerca scarta i candidati che lo contengono. CAD-9 conserva la propria regola. La ripetizione [689551](goal_wall2/submit.log) supera 14 casi e 1.013 asserzioni e avvia il confronto sulle celle salvate. Il solver di produzione resta immutato.

## Operazioni effettive e secondo arresto del lettore

Il [689551](goal_wall2/account.log) conferma il [test seriale](goal_wall2/serial.log) e tutte le coordinate iniziali del controllo. La [lista delle operazioni](goal_wall2/direct-run/operations.csv) registra per entrambi gli spigoli 48–218 e 25525–1629246 il rifiuto 3 in surface_distance e il successivo ingresso fra i candidati alla riconnessione. Lo stesso rifiuto compare in 94 tentativi sugli spigoli tracciati. Non si può più attribuire lo stallo soltanto a un volume invertito o ai confini MPI. Nella [misura dopo SurfaceDistance](goal_wall2/direct-run/run.log) la giunzione è valida, le celle diventano 2.731.318 e la parete arriva a 214.196 triangoli. Restano 228 violazioni in avanti su 228 vecchi testimoni e 125 facce nuove, massimo invariato.

R3. Alla prima apertura della transazione di riparazione il modello dello spazio di lavoro di StateSurfaceGeometry respinge gli array del core. Il primo adeguamento del lettore aveva lasciato il tetto RSS nel budget dell'atlante. BeginLocalSurface usa invece lo stesso limite modellato del core e RunLocalCore aggiunge il costo riservato ai contatti prima di chiamare OpenPatchScope. Il [lettore precedente](goal_wall2/replay_wall.inc) è conservato. Il [689554](goal_wall3/submit.log) riprende la parte rimasta incompleta con entrambe le imputazioni e richiede identità esatta fino alla misura dopo SurfaceDistance. Il test seriale è acquisito per hash. Restano il tetto RSS, il limite per evento, il controllo dei contatti e tutti i criteri geometrici.

## 689554, confronto delle cavità a parità di superficie iniziale

[Contabilità](goal_wall3/account.log), [ingressi](goal_wall3/inputs.sha256), [eseguibili](goal_wall3/program.sha256), [verifiche](goal_wall3/checks.sha256), [controllo](goal_wall3/direct-run/run.log) e [riconnessione](goal_wall3/joint-run/run.log). Il 29 dicembre alle 00:45 CET entrambi i programmi sono terminati con codice zero. I cinque file di posizioni, facce e distanze prima e dopo SurfaceDistance sono identici fra i due rami e corrispondono ai confronti precedenti. Il lettore riproduce 232 superamenti iniziali e 228 dopo 43 split. Il test seriale di 689551 riguarda la medesima patch. Le 80 prove di triangolazione del disco non accettano alcun intervento in nessuno dei due rami.

| Misura finale | Controllo | Riempimento a più apici |
|---|---:|---:|
| Riconnessioni a più apici accettate | 75 | 233 |
| Massimo di celle rimosse e inserite in un intervento | 3 e 4 | 18 e 19 |
| Split successivi sulle facce modificate | 0 | 36 |
| Tetraedri e triangoli a parete | 2.731.329 e 214.196 | 2.731.476 e 214.268 |
| Violazioni dopo la riparazione e dopo il riesame | 224 e 224 | 193 e 185 |
| Vecchi testimoni superstiti e nuovi triangoli esaminati | 224 e 243 | 171 e 554 |
| Massimo sulla fusoliera in pollici | 1,054763598 | 0,393083181 |
| Massimo sulla tip in pollici | 0,290841178 | 0,290841178 |
| Triangoli oltre dieci volte la tolleranza su fusoliera e tip | 2 e 18 | 0 e 18 |

Il nuovo massimo della fusoliera è sulla faccia 459–461–293865, circa 9,98 mm e 7,86 volte la tolleranza. Il controllo registra ancora NoExistingReconn sulla corda 48–218, che scompare con la nuova connettività. Sulla tip resta il difetto 25525–1629246 di 7,39 mm, circa 29,08 volte la tolleranza. L'area e la causa sono importanti anche quando il numero scende. Le [facce finali](goal_wall3/joint-run/final-faces.csv) e i [campioni](goal_wall3/joint-run/final-witness.csv) mostrano 14 superamenti nuovi, 3 sul supporto 26, 5 sul 31, 4 sul 32 e 2 sul 14. Quest'ultimo non ne aveva sui testimoni del controllo. La misura in avanti comprende ogni triangolo nuovo, con zero proiezioni mancanti. Il saldo favorevole non risolve la tip e non dimostra né copertura inversa né chiusura del volume. La prova discriminante conserva il meccanismo di riempimento per le diagonali esistenti. Si scarta la parte che tentava l'inserimento tramite Place sul disco di tutti i difetti, mai accettata. Nessuna adozione produttiva.

SGE ha impiegato 1.539 s. Il controllo impiega 728,89 s, inclusi ricostruzione dell'autorità, 59,10 s di distanza e 40,70 s di riparazione. Nella variante i valori sono 740,54, 62,06 e 44,19 s. Picchi singoli di 4.103.400 e 4.100.112 KiB. [Pulizia controllata](goal_wall3/retired.log) di otto programmi di prova, con 127.494.496 byte liberati. Gli ingressi e i checkpoint restano disponibili. Il riepilogo aggiuntivo per area è stato spostato nella prossima prova sul cluster. La prenotazione locale in attesa di un core è stata annullata prima che iniziasse il lettore.
