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

### Motivo del rifiuto alla tip

Lettura più precisa del registro di 689570 del 29 dicembre. NoFill riassume l'intera transazione. Prima di **ognuno** dei tre NoFill della corda 25525–1629246 compaiono i rifiuti 16 nelle regioni da quattro e otto celle. È Geometry nella tabella PatchRefusal. Il riempimento esiste, ma entrambe le triangolazioni della parte fluida falliscono su OnEntityFace dopo aver superato preparazione, positività e contatto.

[Verifica dalle due basi e dalla geometria persistente](bindings.py) con la cartella contenente prebl1, goal_coordinate3 e goal_budget1 come argomento. [Risultati](goal_bridge1/bindings.log). Leggere la normale differenziale della superficie cubica nei punti originali, perché ContainsEntityFace usa OrientedFace per i vincoli di versione 7. Le due facce nuove darebbero entrambi i segni positivi usando le normali piane originali (prodotti 0,30673 e 0,98797). L'unica faccetta dello stesso foglio incidente sul vertice 8240 è la 67181. Sul triangolo precedente il prodotto con la sua normale cubica vale +0,030951. Dopo il cambio di diagonale uno dei due prodotti vale −0,085466. I vertici 8240 e 25525 conservano i vincoli originali, mentre 1629246 e 319098 appartengono alle superfici CAD 28 e 32. Questo spiega il blocco geometrico. Preservare il vincolo al vertice originale, ricostruire la parete nel suo intorno prima di cercare ulteriori riempimenti. Il lettore in doppia precisione localizza la causa e non sostituisce le verifiche di orientazione a intervalli. R3, nel primo generatore temporaneo un a capo era sfuggito come testo. Corretto prima di eseguire il calcolo.

## Tagli coordinati prima del primo raffinamento

[Calcolo sulla base iniziale](strip.py) a partire da input.bin e initial.native_ref del 689469 con i [punti del 689525](goal_trace1/results.sha256). Riprodurre con PYTHONPATH impostato su HLPW5_CAD8 e come argomento la cartella contenente prebl1 e goal_trace1. [Elenco e segni](goal_trace1/strip.log). R3, la prima lettura presumeva che i due triangoli restituissero lo stesso piede sullo STEP entro 1e-8 in. Su 43–116 lo scarto è 5,396e-8 in. Il lettore ora conserva le due valutazioni e per l'esperimento usa la più vicina, a parità di distanza la prima per numero di supporto e triangolo. Nessun cambiamento alle tolleranze. In 296 coppie i piedi differiscono. Lo scarto massimo fra le coordinate è 2,20715e-6 in, circa 0,056 µm, su 352–456. La differenza fra i due valori di distanza è inferiore a 1e-14 in su questa corda.

Il test propone il punto a metà corda proiettato sullo STEP quando il peggior campione è in quel punto, il piede è di faccia e si superano 16 volte la tolleranza. I 728 campioni danno 430 lati distinti, tutti interni a un marker, su 735 triangoli e 1.006 tetraedri della mesh iniziale. Si tagliano tutte le celle di ciascuna stella, comprese quelle già suddivise. I due ordinamenti globali, per spostamento crescente e decrescente, danno entrambi **2.137 figli positivi su 2.137** col segno razionale sulle coordinate registrate. Nessuno dei 1.595 triangoli figli fallisce il criterio della normale piana. Il confronto con le 72 proposte non positive dopo il raffinamento riguarda popolazioni diverse. I tagli grossolani sulla base iniziale meritano priorità rispetto a ulteriori interventi sul volume già raffinato.

In entrambi gli ordini resta una faccia con limite di orientamento cubico, 8862, faccetta originale 67181 sul supporto 32. Nel taglio isolato di 8241–25525 il minimo del coseno è −0,484665. Per 8240–25525 è −0,383309. Anche il migliore dei due ordini con entrambi i punti dà −0,383309 contro +0,813396 con la normale piana. Sull'altro lato della traccia il minimo con entrambi i punti è +0,448632. La limitazione di orientazione della rappresentazione ausiliaria è già presente all'ingresso. La sola anticipazione dei tagli non può risolverla. Controllare l'orientamento della superficie cubica costruita all'importazione rispetto alle direzioni dello STEP, rispettando la condivisione dei controlli, il Jacobiano positivo e la protezione delle feature. La prova non include contatto, tracciamento dei bordi, mobilità, esecuzione distribuita o accettazione della mesh.

## 689586, ricostruzione delle curve ausiliarie sui dati di ingresso

[Verifica](goal_fit1/fit.log) con [codice](strip.py) e [lanciatore](fit.sge). Il lettore locale era ancora in attesa di un core. Annullata la sola prenotazione prima dell'avvio e verificati gli stessi ingressi su CFDHub. Una quadratica passante per il punto medio proiettato e poi elevata al grado tre conserva gli estremi. Limitare lo scostamento dei due controlli dal segmento a 0,30 volte la lunghezza, come nel costruttore. Solo nell'esperimento vengono scelti esplicitamente i due lati già individuati. Gli stessi controlli sono condivisi al bit sui due lati di ogni bordo. La distanza al piede centrale scende da 0,242614 in a 5,7e-14 e da 0,273862 a 0,093373 in. Il secondo valore supera ancora la tolleranza di 0,01 in. La cubica è una carta ausiliaria. La prova finale deve riguardare parete e STEP.

Il minimo dei 15 coefficienti normalizzati del Jacobiano proiettato cresce da 0,004614 a 0,940680 sulla faccetta 67181 e da 0,019045 a 0,099553 sulla 67898. Sulla 69891 resta 0,499778. Il calcolo dei coefficienti è in doppia precisione, da confermare col test a intervalli di produzione. Entrambi gli ordini proposti mantengono 2.137 figli positivi con calcolo razionale e 1.595 triangoli con orientamento sia rispetto al piano originale che ai vertici della carta. Nessuna modifica persistente dei dati di ingresso, nessuna verifica di contatto o di copertura implicita.

## Tagli pre-BL sulla partizione iniziale, 29 dicembre

[689591](goal_early2/run.log), sei rank, prima del lavoro per lunghezza. [Ingresso di controllo](goal_early2/results.sha256) identico su tutti i 124.780.744 byte a input.bin, incluse assegnazioni di proprietà e metrica. [Prima prova 689590 e correzione di lettura](design.md). La nuova promozione ha modificato i controlli di nove corde, tutte interne al supporto 32 e senza curva comune, toccando dodici cubiche. I corpi coincidono. A 60° di ADAP_ANGLE passano da 3.208 a 3.206 gli spigoli protetti e restano 2.866 i vertici angolosi. Escono 8236–25529, 8237–25528 e 8240–25525, entra 8238–25527. Tutti hanno entrambi i genitori sulla tip e i testimoni di entrambi sulla faccia 32. Cambiano anche le componenti di superficie. Questo confronto iniziale include due cambiamenti, mappa e ordine. Per isolare l'effetto dell'ordine serve la stessa nuova autorità in entrambi i bracci. Conservati initial.native_ref ed early.bin nel [manifesto](goal_early2/results.sha256).

| Prima del livello | Facce di parete | Oltre 1 | Oltre 4 | Oltre 16 | Candidati locali | Tagli | s max |
|---|---:|---:|---:|---:|---:|---:|---:|
| 16 | 77.264 | 17.161 | 5.752 | 1.664 | 1.552 | 1.133 | 4,700 |
| 4 | 79.529 | 18.511 | 6.988 | 1.223 | 6.552 | 5.913 | 3,788 |
| 1, sola misura | 91.346 | 27.872 | 2.572 | 1.639 | 25.589 | 0 | 3,572 |

Il massimo calcolato da CADSamples è 324,986 volte la tolleranza a tutti e tre gli stadi, con 21 proiezioni non finite a ciascuno. I valori finiti usano baricentro e tre punti medi. I conteggi non sono il verdetto del certificatore. In particolare alla tip la stima di un punto medio può superare di 30,417 volte la tolleranza lo spostamento della proiezione effettivamente scelta da SplitSurface. CADSamples usa suggerimenti dei vertici, che sul bordo possono privilegiare il supporto adiacente. La verifica del supporto della faccetta scatta solo quando il primo suggerimento fallisce. In questa prova la scelta della coda ha pertanto incluso molte corde non prioritarie.

[689594](goal_stars1/stars.log) verifica lo stato pubblicato. 226.518 punti e 1.242.695 tetraedri, volume minimo 5,1582124e-5 in³, tensori positivi definiti, valori nodali preesistenti identici, tutti i nuovi punti corrispondenti alle coordinate registrate. Delle 430 corde individuate indipendentemente da 689525 oltre 16 volte il limite, ne scompaiono 403 e poi 3. Sulla fusoliera 383/405, sulla superficie superiore 2/2 e alla tip 21/23. Ventitré restano sul confine dei rank, massimo 52,544 volte la soglia sulla fusoliera. Scarto massimo rispetto al piede di 689525 per quelle tagliate sulla fusoliera 0,00019413 in, circa 4,93 µm, su una tolleranza di 1,27 mm. Alla tip 0,000001351 in. Il taglio 8241–25525 produce il punto indipendente sulla faccia 32. Per 8240–25525 il primo rifiuto è Validity a 16 e poi Walk a 4. Il piede indipendente forma sei figli positivi su sei sia prima sia dopo il taglio contiguo, ma il minimo determinante scende da 0,134736 a 0,00197831. Prepare comprende anche il vincolo sul rapporto euclideo. Non si può attribuire questo rifiuto a un'inversione solo dal contatore. Restano da verificare la conformità completa, gli scambi, il limite euclideo, le condizioni a 1 e le distanze reali nelle due direzioni.

Tempi di 689591 inclusi nei 246,985 s di riproduzione, 272 s SGE con compilazione. Somma dei picchi 9.304.240 KiB. 689594 impiega 11 s SGE. La prova non avvia la CFD o gli strati.

[689595](goal_order1/schedule.log) prova tutte le permutazioni locali delle corde severe di ciascuno dei 1.006 tetraedri e ricostruisce le stelle in ordine di gravità, con il vincolo di Prepare. La cella 952976 presenta rapporto di altezza minima sulla lunghezza massima 0,00216606 in entrambi gli ordini. La soglia è 0,004, ottenuta da 1/(50×5) e dal rapporto prima dell'intervento. Anche il piede di 8242–25524 incontra un minimo di 0,00262100. La sequenza proposta dagli ordini ammissibili arriva a 428 tagli su 430, quanto l'ordine per sola gravità. Anticipare i tagli non può risolvere da solo queste configurazioni. Nessuna autorizzazione a ridurre la soglia.

### R4, ricostruzione delle cavità nei tagli iniziali

29 dicembre, 03:29 CET, 3aac2d5db9. Gli operatori CAD-3C.3 e CAD-9 agiscono separatamente. SplitSurface allarga la stella interna solo davanti a un determinante non positivo, mentre Prepare rifiuta con lo stesso codice anche un tetraedro positivo troppo sottile. Riutilizzare il riempimento di FillCADWall con la pelle prescritta dai quattro figli e il nuovo nodo già collocato da Place. Conservare il limite originario della stella, i vincoli sulla parete, tutte le verifiche di Prepare e ExactlyPositive, i controlli locali e remoti di contatto, OnEntity e la stessa pubblicazione atomica. Il taglio deve mantenere la diagonale rimossa assente. Le giunzioni protette continuano a usare la transazione originale. Provare sui dati di 689591 senza una nuova promozione. Fra 16 e 4 usare il raggruppamento MPI delle cavità esistente. Per la coda preliminare verificare il piede sul supporto della faccetta se il suggerimento del vertice indica un difetto elevato. Nessun uso del valore per modificare l'associazione o per certificare. Abbandonare il nuovo operatore se peggiora la copertura dei difetti gravi, non riapre le stelle locali o fallisce integrità, positività, contatti, risorse o pubblicazione. La verifica del pre-BL completo resta separata.

Ambito della verifica. FillCADWall è usata da RecoverCADDisk e dalla riconnessione su due stelle. Conservare il loro ordine di ricerca, firma esterna e percorso di pubblicazione. Gli altri due chiamanti di SplitSurface restano inalterati con il parametro di contatto opzionale nullo. Solo nella preparazione delle pareti CAD si può usare la riserva di patch già contabilizzata. Nessuna modifica al formato dei dati o agli ingressi del trasferimento.

### HLPW5, 689596 e 689597 sulla base composta

[Codice privato](advance.patch), [integrazione MPI](advance.inc), [ingressi](goal_advance1/inputs.sha256), [programma](goal_advance1/program.sha256), [risultati](goal_advance1/results.sha256), [log](goal_advance1/run.log). La rilettura dell'ingresso di 689469 dà un controllo identico byte per byte. Il file prepared.bin con la nuova autorità di 689591 ha 124.780.288 byte. Il riferimento assegna gli stessi punti fisici, ruoli e corpi. Nessun cambiamento ai limiti di validità o alle curve esplicite. Ricostruzione delle stelle solo dopo un rifiuto di validità e sul medesimo punto proposto. I tagli 8242–25524 e 8240–25525 hanno richiesto 12 e 13 tetraedri rispettivamente per la nuova cavità. La vecchia stella di ognuno ne conteneva 3. La cavità può includere celle vicine.

| Fattore | Richieste locali | Tagli | Parete dopo il lavoro | Verifiche di contatto | Celle migrate | Massimo s |
|---|---:|---:|---:|---:|---:|---:|
| 16 | 711 | 641 | 78.546 | 4.566.171 | 53.299 | 10,187 |
| 4 | 5.400 | 5.204 | 88.946 | 5.168.068 | 0 | 16,150 |

Il numero di richieste include quelle rifiutate sui bordi dei processi. A fattore 4 il rank 0 esegue 5.094 tagli. Il controllo finale sulle celle distribuite passa a entrambi i livelli. I sei processi pubblicano la superficie e raggiungono EARLY_STOP in 615,615 s con somma dei picchi 9.607,88 MiB. Questo tempo comprende la ricostruzione dell'associazione con tutto lo STEP su ogni processo. Il totale SGE di 669 s include la compilazione. Il costo dei due passaggi è incluso nel tempo di riproduzione. Nessuna CFD.

R3. Lo [script di controllo originale](goal_advance1/stars.log) di a68937e241 richiedeva ancora la stella 8240–25525 dopo il taglio. La prima lettura del file pubblicato si è arrestata su len(r) uguale a zero. Uscita SGE 1 dopo l'uscita 0 del programma. [689597](goal_audit1/stars.log) verifica lo stesso risultato riutilizzando gli hash e richiede il taglio registrato e l'assenza dell'intero spigolo sia in superficie sia nel volume se la stella è scomparsa. Nessuna seconda esecuzione del programma.

Le 1.239.700 celle hanno volume minimo 5,15821e-5 in³. I vertici sono 225.317. Dei 430 spigoli gravi del controllo STEP, 405 sono stati eliminati a fattore 16, 23 a fattore 4. Nessuno rimane sulla fusoliera o sull'estradosso. Sulla tip resta il rifiuto Entity per 8239–25527 (17,945 volte la tolleranza) e Validity per 8247–42450 (17,224 volte). Entrambi erano accettati nel secondo giro di 689591, che usava i suggerimenti di proiezione anche tra supporti e non applicava tutti i controlli di contatto. Il progresso da 406 a 428 tagli gravi non dimostra l'efficacia al fattore 1 o l'assenza di difetti nuovi.

## 689601, confronto progressivo a 6 processi con le simmetrie del solver

**FALLITO per geometria prima del BL**. [Ingressi](goal_pair2/inputs.sha256), [programma](goal_pair2/program.sha256), [firme delle uscite](goal_pair2/results.sha256), [contabilità](goal_pair2/account.log) e [riepilogo del solver](goal_pair2/receipt.log). Protocollo privato paired.sge di 99280a30b7, riferimento iniziale di 689599 e prepared.bin di 689600. Ricaricamento riuscito, input.bin e initial.native_ref identici. Le modifiche di questa prova rimangono nel programma privato. Nessuna modifica produttiva da ritirare. Il controllo diretto 689606 usa lo stesso eseguibile e lo stesso ingresso.

I due livelli tagliano di nuovo 641 e 5.204 corde. Fra le 430 corde iniziali definite da early_check.py se ne tagliano 405 a fattore 16, altre 23 a fattore 4. 8239–25527 e 8247–42450 danno ancora Entity e Validity ai due livelli, ma entrambi gli spigoli sono assenti sulla parete finale. I 2.706.481 tetraedri e 200.702 triangoli della prima preparazione restano altrettanti dopo la migrazione di 8.586 celle. La verifica del contenuto di ciascuna cella è separata. Dopo il secondo gruppo di passaggi si hanno 2.701.363 tetraedri e 201.396 triangoli su 100.916 vertici. I contatori locali dell'ultimo passaggio indicano 23.210 celle fuori criterio.

Il [certificatore](goal_pair2/stages.log) registra 279 superamenti diretti e 531 inversi, 27 supporti visitati su 27, 201.064 e 5.513.033 regioni senza prova, 6.872.610 esaurimenti di profondità. Il massimo inverso campionato è 0,12068736 in sul supporto 24 vicino al triangolo 12.798 dell'estradosso. Il limite con la deflessione è 1,22435629 in, di cui 1,10366892 in dovuti alla rappresentazione di prova. Il massimo diretto di 0,33578673 in è sul supporto 7. Le due distanze sono fuori tolleranza anche considerando solo campioni.

R5, lettura dei risultati dalle 05:19 alle 05:22 CET. Il primo difetto per indice è sul triangolo 103 con i vertici 42, 4512256, 43. Il punto medio della corda 42–43 cade a 8,53 mm dalla fusoliera rispetto a 1,27 mm prescritti, al piano di simmetria. Lo spigolo di 27,35 in esiste dalla parete iniziale. Il campione al vertice ha errore massimo 1,82e-8 in in questo triangolo. Il taglio a 4 avrebbe una soglia di 0,20 in ma non c'è alcun tentativo su questa coppia nelle sei liste, mentre i tagli 42–181 e 43–181 passano. Le altre regioni critiche comprendono il triangolo 78.487 dell'estradosso con 0,12645122 in e 199.081 alla tip con 0,07417224 in, 7,42 volte la soglia. Nessuno dei 279 triangoli ha un vertice oltre la tolleranza e 276 hanno un punto medio oltre soglia. Il massimo è su un punto medio in 267 casi. Le corde che restano o si formano tra i punti giusti impediscono ancora l'accettazione. La sola precedenza delle corde gravi non risolve il problema. Nessuna inferenza aerodinamica da questi scarti.

R3. L'arresto richiesto del solver restituisce codice 1, complete=0, nessuna sostituzione. L'uscita 1 dello script SGE è dovuta all'ultimo controllo su peak-*.kib. Solo un processo time aveva scritto la sua riga al momento di MPI_Abort. Sulle sei righe del solver risultano 18.862.080.000 byte, esattamente il totale indicato da ciascun processo, sotto i 19.073 MiB. La lettura corretta di paired.sge è stata verificata sui registri esistenti senza ripetere il solver. Il processo 0 contribuisce 5.586.718.720 byte. SGE 4.498 s, massimo native 4.177,503 s compresi 752,533 s di certificazione. La strumentazione della prova mette quasi tutto il tempo in other e non dimostra l'attribuzione richiesta sul solver finale.

## 689606, controllo diretto sullo stesso volume

**FALLITO per geometria prima del BL**. [Ingressi](goal_direct1/inputs.sha256), [programma](goal_direct1/program.sha256), [firme](goal_direct1/results.sha256), [contabilità](goal_direct1/account.log), [registri del solver](goal_direct1/receipt.log). Il controllo diretto del binario privato di 689599 disattiva solo i due passaggi anticipati e la migrazione interposta. Identici binario, oggetti CFD, configurazione, restart, superficie CFD, piano di simmetria, riferimento CAD, sei tabelle di h₀ e input.bin prima del remeshing. Stessi limiti, stop richiesto del solver, codice 1, complete=0, nessuna sostituzione. Questa volta la ricevuta SGE passa, codice 0.

| Misura | Diretto 689606 | Progressivo 689601 |
|---|---:|---:|
| Prima del primo scambio fra i gruppi, s dal punto di misura | 781,383 | 2.060,498 |
| Dopo lo scambio, s dal punto di misura | 792,048 | 2.085,231 |
| Celle spostate fra i gruppi | 8.118 | 8.586 |
| Celle fuori criterio locale alla fine del primo gruppo | 31.909 | 22.430 |
| Celle fuori criterio locale dopo il secondo gruppo | 28.326 | 23.210 |
| Tetraedri pre-BL | 2.732.219 | 2.701.363 |
| Triangoli di parete | 215.136 | 201.396 |
| Vertici di parete | 107.787 | 100.916 |
| Triangoli oltre soglia verso il CAD | 121 | 279 |
| Campioni oltre soglia in senso inverso | 517 | 531 |
| Massimo campionato diretto, in | 0,393083 | 0,335787 |
| Massimo campionato inverso, in | 0,148698 | 0,120687 |
| Massimo inverso con deflessione, in | 0,665434 | 1,224356 |
| Tempo certificazione, s | 763,424 | 752,533 |
| Massimo native, s | 2.058,431 | 4.177,503 |
| Tempo SGE, s | 2.360 | 4.498 |
| Somma dei picchi, MiB | 18.143,96 | 17.988,28 |

R5, dal log e dai dati firmati, 06:01 CET. Il primo superamento ha indice 103, corda 42–43 e distanza 0,33578673248974938 in in entrambi i casi. Nel diretto cambiano il vertice opposto e la triangolazione interna. Il triangolo 175.802, sul supporto 7, ha massimo diretto sulla corda 459–461, 7,86 volte la soglia. Il massimo relativo è alla tip, sul supporto 32. Triangolo 208.101, spigolo 8239–25527, 0,17944931 in, 17,94 volte la soglia. È anche la zona del massimo inverso, vicino all'altra faccia dello stesso spigolo, numero 12.425. Nel diretto sono 115 le facce con un punto medio oltre soglia, zero quelle con un vertice oltre. Le corde anticipate riducono i massimi sulle due zone, ma i superamenti sull'estradosso crescono da 32 a 151 e sull'intradosso da 6 a 44. Il calcolo a livelli nel suo insieme è quindi scartato. Restano di interesse la rimozione tempestiva delle corde effettive e la riconnessione delle cavità. Verificare la selezione delle facce, gli effetti sui due lati della giunzione e le pieghe sulla parete salvata, senza ulteriori variazioni dei moltiplicatori.

[Spazio recuperato su CFDHub](goal_direct1/shared.log). Dopo la verifica di stato terminale, proprietario e SHA256 dei tre job, le copie identiche di file CFD, coefficienti, riferimento immutabile, volume iniziale e campioni puntano ai rispettivi originali, per 647.672.671 byte liberati. Mantenere i riferimenti di prebl1, goal_pair1, goal_pair2 e goal_authority1. La prenotazione locale aggiuntiva per il riepilogo delle fasi è stata annullata prima dell'avvio dello script. La stessa estrazione è inclusa in stages.sge.

### Geometria e volume a parità di ingresso, 689608

[Livelli e pieghe](goal_audit2/error.csv), [lavoro](goal_audit2/report.log), [regioni con progressione](goal_audit2/goal_pair2/regions.csv), [diretto](goal_audit2/goal_direct1/regions.csv). Le aree sommano una sola volta l'intero triangolo con almeno un campione diretto fuori limite. La parte della sua superficie effettivamente fuori limite può essere inferiore. Le regioni separano i due versi, la scala locale, la normale e il diedro. I conteggi per supporto distinguono campioni, esaurimenti del lavoro e zone prive di prova continua. I livelli intermedi usano gli stessi campioni diretti e la tolleranza finale pertinente.

| Stato | Triangoli | Oltre 16 | Oltre 4 | Oltre 1 | Area interessata, in² | Diedri interni al marker oltre 90° |
|---|---:|---:|---:|---:|---:|---:|
| Iniziale | 77.264 | 758 | 4.888 | 16.554 | 1.018.980 | 0 |
| Dopo 16 | 78.546 | 92 | 5.859 | 17.559 | 1.018.589 | 0 |
| Dopo 4 | 88.946 | 8 | 716 | 26.593 | 1.010.354 | 0 |
| Finale con progressione | 201.396 | 0 | 101 | 279 | 1.188,52 | 4 |
| Finale diretto | 215.136 | 2 | 37 | 121 | 320,60 | 6 |

La progressione riduce il massimo diedro interno sulla fusoliera da 146,3° a 103,3° e il massimo campionato sulla tip da 4,56 a 1,88 mm. Si formano però tre pieghe sull'ala invece di una. L'area dei triangoli interessati sul solo estradosso passa da 127,75 a 837,86 in². Il rapporto mediano fra errore e tolleranza sui triangoli interessati passa da 1,99 a 3,68. La massima distanza di 3,21 mm supera 0,508 mm. I bordi d'uscita hanno zero superamenti diretti, nessun diedro interno oltre 90° e massimi angolari sotto 0,004°. I dati giustificano un intervento sui difetti che disturbano la direzione e la continuità del fronte. Non stabiliscono un effetto aerodinamico.

Le due verifiche [con livelli](goal_audit2/goal_pair2/check.log) e [senza](goal_audit2/goal_direct1/check.log) conservano tutto salvo la proprietà di 8.586 e 8.118 celle allo scambio tra gruppi. Volume minimo positivo 3,46463e-8 in³ in entrambe le basi finali. I conteggi di uscita del nucleo riguardano q o J. Il ricalcolo sugli stessi tensori, includendo L, porta questi risultati.

| Preparazione | q o J | L | Almeno uno | Incidenti a un vertice di residuo, fallite / totali | q minimo | J minimo | L massimo |
|---|---:|---:|---:|---:|---:|---:|---:|
| [Con livelli](goal_audit2/goal_pair2/volume.log) | 23.210 | 15.994 | 32.970 | 2.234 / 3.534 | 0,000543 | 0,00000785 | 8,019 |
| [Diretta](goal_audit2/goal_direct1/volume.log) | 28.326 | 18.865 | 39.128 | 760 / 1.918 | 0,000796 | 0,00001324 | 11,049 |

[Stelle MPI](goal_audit2/ownership.log). I 67 rifiuti alla frontiera a 16 riguardano 35 spigoli e 52 vertici in 12 componenti. Sulla partizione iniziale si trasferirebbero 329 delle 545 celle incidenti. Il trasferimento dei 53.299 tetraedri misurato in 689601 usa invece tutte le stelle oltre la soglia finale dopo i primi tagli. Il calcolo a priori discrimina il costo delle due selezioni, senza anticipare il conteggio effettivo dopo modifica delle stelle.

[Proiezioni](goal_audit2/links.csv). I 115 e 105 tentativi campionati oltre dieci volte la tolleranza, con spigolo ricostruibile sulla parete finale, hanno tutti un piede entro tolleranza su un altro supporto dello stesso marker. Serve verificare se i supporti appartengano al medesimo foglio prima di trarne una decisione.

R3. 689608 finisce con stato 1. Le proiezioni, il controllo dei passaggi, le regioni e la qualità sono completi. La rilettura della base finale per le colonne si ferma sul primo controllo delle associazioni delle curve. Il programma di prova decodificava il riferimento con CAD differito, senza ripristinare il modello prima di leggere la parete modificata. Il successivo calcolo dei costi si ferma per il file mancante. [Ripresa](frames.sge) degli stessi ingressi con il ricollegamento dello STEP in pollici, simmetria e campo lontano del restart. Le fasi già verificate restano valide.

### Corde ed entità del modello ripristinato, 689609

[Supporti](goal_audit3/charts.csv), [corde originali](goal_audit3/initial-goal_pair2.csv), [finale a livelli](goal_audit3/final-goal_pair2.csv) e [diretto](goal_audit3/final-goal_direct1.csv). Su entrambe le triangolazioni la corda 42–43 ha una traccia di giunzione congelata. La proiezione sul supporto 7 produce 0,335786733 in ma il piede è fuori dal dominio rifilato, quindi Samples restituisce infinito. Chord dà invece 0,335786732 in sulla curva e Place propone (2183,31495245, 0, 330,70077098) in senza rifiuto. Il passaggio anticipato perde la richiesta quando richiede il piede interno sul supporto. Su entrambi i lati resta necessario verificare i figli. Nella stella dopo la preparazione a livelli un figlio del punto testimone ha volume orientato negativo.

[Confronto](goal_audit3/supports.log) su 213 e 89 spigoli incidenti a residui, inclusi quelli di campioni diversi dal punto medio. Place segnala Walk su 168 e 53. Con la geometria iniziale l'arco 459–461 è lavorabile, ma dopo la preparazione diretta si ha Walk. Per lo spigolo della tip 8239–25527 il punto proposto è definito, ma il piede del certificatore inverte due figli nel diretto. Questi sono controlli separati. Walk include anche il controllo delle normali dei figli, quindi il codice da solo non attribuisce il rifiuto al proiettore.

Per 217 delle 220 righe con testimone vicino su supporto diverso c'è una relazione diretta FacesSmoothAdjacent nella topologia STEP e almeno un'entità comune della mesh immutabile. Per 9 di esse il supporto 26 ha due entità. Occorre controllare l'entità della faccetta corrente nel singolo tentativo. I tre casi fra 30 e 24 non hanno adiacenza liscia diretta, anche se il marker coincide. Nessuna delle 220 righe è una coppia di bordi liberi registrata. Non estendere i permessi di sostituzione del supporto.

[Ritiro dei due eseguibili 689608](goal_audit2/retired.log) e [del programma 689609](goal_audit3/retired.log) dopo la verifica delle dipendenze e delle copie. Liberati 28.230.152 byte.
