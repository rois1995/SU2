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

## 689560, nessun progresso con l'inserimento dalla parte fluida

[Esecuzione](skin.sge) su 05de4440db, [patch privata](skin.patch), [firme](goal_skin1/inputs.sha256), [contabilità](goal_skin1/account.log). Il controllo diretto e il confronto con le sole diagonali riusano i due risultati verificati di 689554. Superate 1.013 asserzioni su 14 casi seriali. Le posizioni e i due primi stati coincidono con il controllo diretto. Tutti i CSV, anche quelli finali, coincidono byte per byte con la variante con sole diagonali di 689554. Zero inserimenti. La prova discriminante sulla tip fallisce. In [run.log](goal_skin1/joint-run/run.log) i rifiuti sono 46 per posizione esterna, 19 per cambio di supporto, 9 senza guadagno, 5 in proiezione e uno sul trimming precedente.

Il [confronto per area](goal_skin1/summary.log) somma l'area fisica di ciascun triangolo in violazione moltiplicata per l'eccedenza relativa (errore diviso tolleranza meno uno). Questo indicatore in in² scende da 2.132,41 all'ingresso a 1.907,67 dopo il controllo e a 490,49 con le diagonali, identico dopo il tentativo d'inserimento. Sulla tip l'area oltre soglia passa da 8,085 a 7,624 in² ma rimangono i 18 difetti sopra dieci volte la tolleranza. Il piccolo guadagno di area non rimuove la piega più importante.

Diagnosi unica R5 iniziata alle 01:08 CET del 29 dicembre. Primo scarto in ingresso all'operazione, 1902190–1902208 sul supporto 30 con rapporto locale 109,633666 invece di un massimo pari a 29,084118 fra i campioni globali. L'ultimo dei primi 80 ha rapporto 30,278531. La corda critica della tip non arriva mai alla prova. Solo 8501–42120 e 8501–296384 sono comuni ai primi 80 e ai 515 lati della lista iniziale. Si trovano anche fra i lati dei 353 triangoli tracciati dopo la fase di distanza. Le due facce incidenti sulla corda più grave della tip vedono il testimone dal lato fluido, prodotti misti 0,003137 e 0,274841 in³ nell'orientazione del file. La visibilità dell'intera cavità resta da verificare.

Errore di collegamento nell'esperimento. L'operazione chiedeva la corda attiva rifiutata. SurfaceDistance conserva la chiave dello spigolo rifiutato ma il record di faccia conserva solo la causa. Il codice della prova la estendeva a tutti e tre i lati e usava la distanza al solo supporto ereditato. Un supporto lontano può quindi prevalere anche se un altro supporto trimmato o il bordo fornisce un testimone più vicino. La discrepanza fra le due distanze non dimostra che ognuno dei 78 lati restanti abbia avuto il rifiuto sbagliato.

Unica correzione [active.patch](active.patch). Durante SurfaceDistance si conserva la chiave effettiva associata alla causa, senza leggere la diagnostica. Al momento del tentativo si richiede che il piede sul supporto assegnato non sia smentito da una faccia trimmata o da un bordo più vicino. Questo controllo può solo escludere un tentativo. Non può usare geometria di un altro corpo per spostare il punto. Mai più di 80 tentativi e verifica finale invariata. Se la prova non mostra un vantaggio sulla tip si scarta la parte di inserimento. Nessuna modifica produttiva.

SGE 656 s, di cui 602,79 s per il processo di prova compresa l'associazione CAD. Distanza 66,94 s, riparazione 40,66 s. Picco 4.103.452 KiB. [Liberati 103.917.760 byte](goal_skin1/retired.log) verificando sei programmi riproducibili di 689557, 689559 e 689560.

## 689566, inserimento scartato

Unica ripetizione della proposta 689560 con la correzione di 1b282ff08a. [Test](goal_active1/serial.log), [SGE](goal_active1/account.log), [hash](goal_active1/archive.sha256). Fallito in 51 s prima del replay. CAD-9 riga 992, accettato 1 contro 0 atteso, 5 asserzioni fallite. Nel caso con diagonale interna da preservare la ricostruzione sostituisce le due facce con quattro e passa da 6 a 7 punti, perdendo la corda 3–4. La visibilità del nuovo punto non protegge tutti gli spigoli interni della cavità. Fine della diagnosi R5 alle 01:24 CET. Nessuna modifica produttiva da ritirare. Non riusare l'inserimento, neppure se migliora il campionamento. Resta il confronto 689554 per il riempimento con diagonale. [Ritirati](goal_active1/retired.log) 78.969.640 byte di programmi verificati di 689563, 689564 e 689566.

## 689570, riconnessione su entrambe le stelle

Prova privata 8548e8347a. [Confronto](goal_bridge1/summary.log), [registro](goal_bridge1/joint-run/run.log), [hash](goal_bridge1/archive.sha256), [SGE](goal_bridge1/account.log). Le 14 prove seriali hanno superato 1.013 asserzioni. Le cinque tabelle fino alla fine della distanza coincidono byte per byte con il controllo di 689554. Verificate le uscite precedenti prima di riutilizzarle. Sulle 232 facce inizialmente oltre soglia ancora presenti e su tutte le facce nuove, a parità di costruzione di partenza, il risultato finale è il seguente.

| Metodo | Esaminate | Oltre soglia | Di cui nuove | Fuselage supporto 7 | Tip supporto 32 | Somma di area per eccesso relativo (in²) |
|---|---:|---:|---:|---:|---:|---:|
| Diretto 689554 | 467 | 224 | 0 | 51 | 100 | 1.907,67 |
| Prima stella 689554 | 725 | 185 | 14 | 34 | 94 | 490,49 |
| Entrambe 689570 | 725 | 171 | 14 | 28 | 90 | 450,55 |

Su 725 triangoli, 157 erano già presenti e 568 sono nuovi. La seconda stella consente un beneficio misurabile. Il massimo in avanti resta 0,393083 in. La giunzione supera CheckSeam. Il massimo della fusoliera scende da 21,10 a 7,86 volte la soglia e la diagonale 48–218 viene rimossa. L'area in difetto su quel supporto scende da 293,88 a 159,58 in². Il massimo della tip resta 29,08 volte la soglia e tutti i 18 superamenti di dieci volte rimangono. Sulla corda 25525–1629246 il nuovo riempimento fallisce tre volte con NoFill. Il cambio isolato della diagonale non basta. Verificare la striscia di triangoli, i vincoli effettivi sul bordo e la possibilità di cambiare insieme il fronte e la parte fluida. Nessuna prova del verso inverso, della copertura continua, del BL o dell'esecuzione distribuita in questo confronto. Resta aperto.

SGE 647 s, processo singolo 585,49 s compreso il caricamento dell'autorità. Distanza 61,09 s, riparazione 50,16 s. Picco 4.100.644 KiB. [Ritirati](goal_bridge1/retired.log) 36.554.880 byte di programmi verificati, compreso quello di controllo non eseguito.
