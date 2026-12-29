# M6 con METRIC, quota prescritta e quota locale

[Prova privata 689547](goal_heights1/cad3d_heights.o689547), su sei rank. [Ingressi](goal_heights1/inputs.sha256), [binari](goal_heights1/program.sha256), [contabilità](goal_heights1/account.log) e [verifica delle impronte](goal_heights1/failure.sha256). Ciascun solver è arrivato all'arresto richiesto dopo H9 con codice 1. Lo script ha restituito 1 durante la verifica offline del primo caso. Si conservano i quattro stati. Restano da verificare la ricostruzione indipendente delle quote e l'identità storica. Nessuno dei quattro arresti vale come accettazione del solver.

Il primo evento ricarica la stessa base v2 di 689410 con angolo 0°, crescita 1,2 e spessore richiesto 0,01 m. Si carica dopo la preparazione CAD, quindi si osserva l'indipendenza dell'estrusione e della transizione dalla provenienza di h₀. Questo controllo non misura ancora l'indipendenza dei passaggi che hanno preparato la parete. La [copia compilata](build_heights.py) ripete l'ingresso con altezza di 1 µm, poi con tutti i campioni impostati alla stessa quota subito prima della costruzione del campo effettivo, poi con i valori originali dal solver. L'ultima esecuzione riparte dai file del primo evento di 689364 mediante il driver di 689375. Sono verificati in ingresso tutti i 381.068 punti, coordinate e campi, senza iterazione aggiuntiva.

| Caso | Vertici | File nominali medie | File medie previste con h₀ locale¹ | File reali medie | Punti BL inclusa parete | Arresti per validità | H9 superate |
|---|---:|---:|---:|---:|---:|---:|---:|
| [Fissa](goal_heights1/fixed/stages.log) | 8.181 | 40,525 | 40,525 | 40,107 | 336.297 | 1.974 | 16.128 |
| [Campioni equivalenti](goal_heights1/equivalent/stages.log) | 8.181 | 40,525 | 40,525 | 40,107 | 336.297 | 1.974 | 16.128 |
| [Campo, evento 1](goal_heights1/field/stages.log) | 8.181 | 40,525 | 34,581 | 33,936 | 285.809 | 2.442 | 16.128 |
| [Campo, evento 2 da disco](goal_heights1/second/stages.log) | 9.937 | 40,715 | 29,091 | 28,382 | 291.968 | 3.332 | 19.639 |

¹ Media aritmetica sui vertici delle previsioni con campo locale, dopo l'adattamento della base. Il limite di altitudine non cambia la previsione su nessuno dei 18.118 vertici dei due campi variabili. Si distinguono i passi tagliati all'ultimo incremento e le colonne che si fermano per non invertire il volume. Nel primo evento variabile resta un minimo di spessore realizzato del 6,96% rispetto a quello locale. Al secondo è il 5,92%. H9 misura solo l'altezza sul primo tetraedro per faccia.

Con la stessa altezza effettiva coincidono byte per byte after_h9.bin, crescita e connettività di parete. Anche i dati delle colonne coincidono escludendo la disponibilità diagnostica dell'altitudine. Il campo variabile fra 1,54 e 9,58 µm produce 50.488 incrementi in meno rispetto alla quota fissa. I rapporti H9 stampati sono fra 0,914634 e 1,079982 sul primo evento variabile.

Sul secondo evento, **prima** dell'adattamento della base, BL15C_C2 confronta due stime sullo stesso tensore tangenziale graduato con α = 0,27944. La media pesata per area passa da 41,5963 a 27,9196 file e la complessità di strato stimata da 423.777 a 301.321. La differenza di 122.456 unità supera il 24% della complessità nominale totale. A parità di metrica, sommando 76.438,1 per la parte esterna del modello si ottiene circa 377.759 contro 500.215. La correzione della previsione è motivata. Ricalibrare α può anche aumentare i costi della risoluzione tangenziale. L'ordine di grandezza di 500.000 è una complessità, senza requisito di raggiungere esattamente quel numero di nodi.

| Caso | Tetraedri di strato | Esterni | Esterni q o J bassi | Esterni L > 1,8 | Unione delle violazioni | Massimo parziale s | Somma picchi MiB |
|---|---:|---:|---:|---:|---:|---:|---:|
| Fissa | 1.941.526 | 532.204 | 9.474 | 170.364 | 170.596 | 52,651 | 5.267,80 |
| Equivalente | 1.941.526 | 532.204 | 9.474 | 170.364 | 170.596 | 50,759 | 5.273,73 |
| Campo E1 | 1.645.164 | 544.387 | 10.057 | 178.281 | 178.486 | 50,735 | 5.039,35 |
| Campo E2 | 1.678.551 | 790.381 | 12.083 | 203.156 | 203.417 | 154,980 | 9.739,81 |

Sono picchi RSS delle sei righe native finali, ricontati sui singoli processi. I wrapper esterni all'aborto MPI conservano rispettivamente 1, 1, 4 e 1 misure su 6. La fase CAD finale, il trasferimento e la prosecuzione CFD non sono stati eseguiti. La qualità esterna fallisce in tutti i casi. La tabella esclude le celle protette che richiedono anche la metrica fisica normale della fila.

## Diagnosi R3 e confronto fra versioni

[Prima lettura](goal_heights1/audit.log). Il primo controllo confrontava direttamente il fronte di H6 con i punti del volume dopo la riassegnazione dei parametri sulla simmetria. Per esempio al vertice 468715 con quota fissa la coordinata y passa da −2,0718797224582525e−13 a −1,0622198492985935e−13 m. NativeRemeshRun ricalcola il punto sugli elementi affini, impone le coordinate aggiornate a ogni incidenza e respinge un'inversione. Il nuovo lettore è stato progettato per verificare connettività, ID e coincidenza esatta fuori dal bordo libero, misurare ogni spostamento del bordo e usare il volume effettivo per H9.

Confronto storico non identico. Rispetto a 689410, con lo stesso ingresso del primo evento, coincidono growth.txt e tutte le sei tabelle di taglia al fronte dopo normalizzazione dei separatori. Il primo esempio di cella lontana dal fronte sul rank 0, ID 984, ha q 0,86393719523831203 nel controllo e 0,86393719523831214 prima di H8 nella nuova misura. Gli scambi H8 passano da 134 a 130. Le violazioni esterne da 178.467 a 178.486. Su disco al secondo evento il numero di vertici di parete passa da 9.943 a 9.937 rispetto a 689375, con 19.639 facce anziché 19.651. Sono binari diversi, con osservatori diversi e aggiornamenti intermedi del solver compresa la misura del trimming. Si conserva il fallimento di identità senza attribuirlo a una singola modifica in assenza di isolamento. Il confronto fisso con campioni equivalenti usa invece lo stesso binario.

## Verifica indipendente delle quattro uscite, 689550

Il [lettore corretto](audit_heights.py) ripercorre i quattro casi senza rilanciare il solver. I [risultati](goal_review1/heights.log) verificano ID, connettività, spostamenti solo sul bordo aperto, volumi effettivi per H9 e somme dei sei picchi. Spostamento massimo 1,410e−12 m su 232 punti al primo evento e 1,364e−12 su 233 al secondo. I controlli delle altezze terminano. L'asserzione finale di identità storica fallisce come sopra. Il secondo ingresso da disco coincide nei sei campi e nelle coordinate dei 381.068 punti posseduti.

Per i due campi variabili la ricostruzione esaustiva usa il campione più vicino, la mediana superiore sul vertice e i suoi vicini, i limiti da 1 a 50 µm, 0,2 volte il minimo spigolo e 0,35 volte l'altitudine minima incidente. Coincidono le altezze anche dopo la gradazione. L'altitudine non cambia la previsione su queste basi.

| Evento | Campioni | Posizioni nuove | Passaggi di gradazione | Valori modificati | Massimo rapporto su spigolo | Massima pendenza | Min e max H9 locale |
|---|---:|---:|---:|---:|---:|---:|---|
| 1 | 19.506 | 2.116 | 6 | 3.126 | 1,14 | 0,005929 | 0,914634–1,079982 |
| 2 | 8.181 | 2.492 | 12 | 5.620 | 1,14 | 0,014919 | 0,914634–1,080000 |

## Qualità sui volumi salvati

[volume.py](volume.py) ritrova i conteggi della metrica nodale e delle lunghezze P1 sulle 215.411 celle esterne prima di H8 di 689410, di cui 114.549 fuori soglia. Su HLPW5 prima del BL di 689469 [falliscono](goal_review1/volume.log) 35.055 su 2.731.218 celle, 27.679 su 643.436 incidenti alla parete e 1.451 su 3.471 incidenti ai vertici dei 243 triangoli implicati. La lunghezza massima è 11,04891 nella cella 16074.

Per discriminare le strategie sul lato protetto, [layer_metric.py](layer_metric.py) usa le 1.645.164 celle di 689410, ricostruisce le colonne e confronta due ipotesi fisiche stabilite dalla parete. In entrambe la metrica composta M conserva la componente tangenziale e riceve il contributo positivo max(0, 1/hₖ² − 1/(nᵀM⁻¹n)) nnᵀ per la quota teorica hₖ = h₀ g^(k−1). La normale è quella di parete o quella prevista a metà fila dalla crescita libera. La quota non viene adattata all'arresto della colonna. Per i baricentri si interpola la metrica dei genitori. È un confronto diagnostico, non una certificazione del target finale.

Con la normale di parete [falliscono](goal_review1/layer.log) 348.851 celle. Con la normale prevista falliscono ancora 147.949 celle, di cui 3.946 su 47.823 nella prima fila ordinaria, 129.341 su 1.567.971 nei prismi completi successivi, 12.953 su 27.126 con vicini arrestati e 1.709 su 2.244 figli delle 561 suddivisioni baricentriche H9. La parete, le diagonali di strato e la transizione esterna richiedono un progetto comune prima di fissare il fronte.

[Pulizia verificata](goal_review1/retired.log). Ritirati i tre binari riproducibili di 689548 e deduplicato il volume equivalente dopo verifica di hash e contenuto. Risparmiati 273.128.200 byte.

## Candidata a66c157d14, perimetro di verifica

[Controllo dei sorgenti e condizioni di prova](design.md). Si raccoglie il campo sui proprietari CFD prima che il gruppo di lavoratori venga ristretto. Si usa la stessa legge locale per la bisezione sulla base salvata e la successiva estrusione sulla nuova parete. C2 continua a calcolare le due stime sullo stesso tensore. Per le prove si conserva [la versione del lettore usata dal 689550](goal_review1/audit_heights.py). Il [lettore riutilizzabile](audit_heights.py) applica le stesse verifiche anche a un singolo evento. Il [confronto della nuova proiezione](review_projection.py) riporta i cambiamenti di mesh rispetto a 689547 e verifica la coerenza di C2, i sei ingressi, la quota imposta, H9 e il certificato.

[Impronte](candidate.sha256) dei quattro sorgenti candidati. La [compilazione](build_projection.py) usa le copie separate sullo stesso albero e gli stessi oggetti di 689547. Il [lancio](projection.sge) prevede le prove sintetiche su uno, due e quattro processi, poi il secondo evento su sei processi con il controllo M6 a 0° fino al certificato. Il caso originale a 10° e la riproducibilità integrata richiedono le prove successive.

## 689557, secondo evento da disco con le quote locali nella previsione

R3. Il primo confronto della lista dei sorgenti si è fermato prima dell'invio perché elencavo l'header per primo. Ordinati i nomi come nel manifesto originale, le quattro impronte hanno coinciso in entrambe le sedi. [Manifesto dei sorgenti](candidate.sha256), [ingressi](goal_hproj1/inputs.sha256), [eseguibili](goal_hproj1/program.sha256), [contabilità](goal_hproj1/account.log), [verifiche](goal_hproj1/checks.sha256). I due casi mirati superano i test a [uno](goal_hproj1/test-1.log), [due](goal_hproj1/test-2.log) e [quattro processi](goal_hproj1/test-4.log), 82 asserzioni alla radice e 78 sugli altri processi. Somme dei picchi 195.512, 403.468 e 768.952 KiB.

Lo [stadio a sei processi](goal_hproj1/second/stages.log) ricarica lo stesso stato M6 a 0° di 689547 con errori di coordinate e campi nulli, 381.068 punti e 16.128 facce iniziali di parete. Raggiunge il certificato e si arresta come richiesto, codice 1 del solver e 0 del job. [Verifica offline](goal_hproj1/review.log). Il parametro della bisezione passa da 0,27944 a 0,37474. Il vincolo di geometria non esaurisce il budget. Sulla medesima metrica finale di questa bisezione, la stima nominale di 537.932 punti negli strati scende a 381.949 con il campo, valore identico a quello usato per scegliere il parametro. La differenza fra 381.949 e i precedenti 301.321 della lettura a posteriori dipende dal cambio della metrica normalizzata.

| Secondo evento | Controllo 689547 | Candidata 689557 |
|---|---:|---:|
| Punti previsti con obiettivo nominale 500.000 | 500.215 | 500.256 |
| Punti della mesh, inclusi i vertici delle suddivisioni interne | 428.450 | 521.323 |
| Punti di strato e punti esterni | 293.116 e 135.334 | 344.915 e 176.408 |
| Punti nella zona di transizione esterna | 103.707 | 130.715 |
| Tetraedri di strato e tetraedri esterni | 1.678.551 e 790.381 | 1.977.043 e 1.040.865 |
| Punti di parete e posizioni nuove rispetto ai campioni | 9.937 e 2.492 | 11.839 e 3.992 |
| Colonne interrotte per validità o collisione | 3.332 e 0 | 4.684 e 1 |
| Facce H9 valide e fallite | 19.639 e 0 | 23.443 e 0 |
| Celle esterne con q, J o lunghezza fuori soglia | 203.417 (25,74%) | 223.337 (21,46%) |

L'ordine di grandezza della previsione migliora, con 4,26% di punti oltre l'obiettivo nominale contro il precedente difetto di 14,31%. Restano 3.017.908 celle effettive sulla nuova mesh. La previsione media sulla parete ricalcolata è 40,77 file a quota fissa e 28,90 a quota locale. La media realizzata è 28,01. Le 11.839 quote, fra 1,5033 e 50 µm, sono ricostruite dai campioni. La gradazione ne modifica 6.320 in 12 passaggi con rapporto massimo 1,14. Il limite di altitudine non interviene in questa prova. Il rapporto H9 sulla quota effettiva va da 0,914634 a 1,079994. Dei 331.658 passi, 5.224 sono limitati e 4.072 colonne terminano prima della parte intera della stima. Il rapporto normale dei passi va da 0,25014 a 1,49512. La progressione completa resta da dimostrare.

Il certificato IGES supera i due versi sulle otto facce e 2.479.362 campioni inversi, massimi campionati 0,0891185 e 0,0814623 mm. Il limite iniziale con deflessione arriva a 0,106908 mm. Il controllo continuo successivo chiude con 237.634 tessere, zero zone non dimostrate, zero esaurimenti ed eccezioni. Il controllo della proiezione è superato. La qualità esterna fallisce in entrambi i run. La prima lunghezza finale registrata nella fascia del rank 0 è 11,09845 sulla cella 8151. Il massimo sale da 19,79 a 24,52. Gli arresti di crescita aumentano. Conservare la candidata per l'integrazione con la transizione. Nessuna accettazione della mesh. Trasferimento, CFD, identità e caso originale a 10° non eseguiti in questo job.

[Righe dei sei processi](goal_hproj1/second/ranks.log), [uscite](goal_hproj1/second/outputs.sha256). La somma dei sei picchi native corrisponde al valore aggregato di 10.306.228.224 byte, 9.828,79 MiB. I file peak prodotti da time rimangono incompleti all'arresto MPI richiesto. Non si deduce da questi ultimi un picco di fine workflow. Copertura dei timer di remeshing almeno 99,889%, fixedstorage 4120 su tutte le 18 righe finali.

## HLPW5, previsione sulle due pareti prima della crescita

29 dicembre, 04:49 CET, befb911301. [Prova](frames.cpp) con [assemblaggio dal solver](frames.py) in [stages.sge](stages.sge). Il confronto è interno all'evento 1. Usa la configurazione originale 4ed6394497818a72, sei processi e 41.594 campioni y+ dei proprietari CFD nello stesso ordine della raccolta del solver, da 0,00079811 a 0,02 in. Confronta le basi pre-BL della costruzione a livelli e diretta. Usa le due parti di NativeRemeshRun.inc e51625145ee4f66f che estraggono la parete, applicano la simmetria e recuperano normali e curvature prima della crescita, saltando solo il salvataggio pre-BL intermedio. Recupera i parametri mobili del checkpoint con ReadBLFreeBase e l'autorità CAD comune ricollegata al modello. La prova usa le funzioni della candidata per le altitudini e per BuildBLWallFrame. Verifica punti e coordinate della parete e confronta gli h₀, le normali, le direzioni, gli spessori e i fattori degli spigoli a quota fissa e con campioni tutti equivalenti. Ripete col campo variabile, controllando estremi e gradazione.

[Conto a colonne di altezza diversa](storage.py). Fino al limite locale previsto si conservano rapporto 1,2, ultimo passo di almeno un quarto del passo di legge e massimo di 48 strati. Ogni passo di una colonna aggiunge un vertice, un lato verticale e un lato nuovo per ciascuno spigolo incidente della parete. Sul singolo triangolo si genera un tetraedro per passo di ciascuno dei suoi vertici. Confrontare i due campi e la capacità prevista a precisione doppia, mantenendo separati i limiti di curvatura, spessore e taglia già applicati da ogni interruzione successiva per collisione o validità. La stima non comprende i tappi H9 e la modifica della regione esterna. La prova non sostituisce la costruzione, la verifica H9 o la misura della memoria del flusso completo.

### 689609, altezza locale e memoria su HLPW5

[Caricamento e piani](goal_audit3/frames.log), [stima su grafo](goal_audit3/storage.log), [hash](goal_audit3/results.sha256). Ripresa R3 riuscita con 405be49fc2 dopo il collegamento al modello originale. Stato SGE 0 in 460 s. I 429,012 s cumulativi comprendono 394,844 s per la prima base con caricamento STEP. Picco dei sei processi 10.689.900 KiB complessivi, prima del calcolo seriale delle dimensioni. Il campo costante a 0,0005 in coincide esattamente con l'altezza prescritta per marker per h₀, direzioni, normali, spessori e fattori di spigolo su tutti i vertici di entrambe le pareti. Il campo locale ha estremi 0,0005 e 0,00394496 in, mediana 0,00119552 con livelli e 0,00120142 senza. Nessuna coppia di vertici adiacenti oltre il rapporto 1,14. Disponibili derivate CAD su 96.931 / 100.916 e 103.799 / 107.787 vertici. Il piano considera i limiti locali di crescita e precede i vincoli del volume, la correzione H9 e la verifica dei contatti.

| Parete e campo | File min / mediana / max | Vertici aggiunti | Tetraedri di strato | Matrici e ILU, MiB | Con capacità FGMRES, MiB |
|---|---:|---:|---:|---:|---:|
| A livelli, fisso | 1 / 41 / 41 | 3.833.883 | 22.972.096 | 25.618,24 | 32.551,34 |
| A livelli, locale | 1 / 35 / 39 | 3.337.545 | 20.003.943 | 22.670,40 | 28.808,28 |
| Diretto, fisso | 1 / 41 / 41 | 4.083.389 | 24.468.926 | 27.143,28 | 34.490,25 |
| Diretto, locale | 1 / 35 / 39 | 3.549.425 | 21.275.300 | 23.971,75 | 30.463,22 |

La quota locale riduce di 496.338 e 533.964 i vertici previsti. Anche così, se si raggiunge la distribuzione pianificata e si conserva il grafo esterno, le sole matrici superano il limite di 19.073 MiB. Il conto a priori mantiene separata la capacità dei vettori di Krylov dal picco di memoria residente da misurare. Conservare la legge, lavorare sulla densità e sulla forma della parete e sul costo della rappresentazione prima di tentare un ciclo completo. Restano da verificare la costruzione effettiva, la ripresa CFD e il secondo evento.

### HLPW5 su 689645 dopo i tagli, in pollici

[Stima di archi e blocchi](goal_directed1/storage.log), [impronte](goal_directed1/forecast.sha256) e [sei nuovi vertici](goal_directed1/added.csv) estratti dal piano per differenza degli ID rispetto alla parete di 689640. La rilettura conserva i piani a quota fissa e campioni costanti equivalenti. Con 41.594 campioni variabili il campo effettivo ha minimo 0,00050162, mediana 0,00119799 e massimo 0,00394496. I limiti locali, la mediana del primo anello e la gradazione possono abbassare il minimo rispetto ai campioni. Nessuna coppia eccede il controllo del rapporto 1,14. Tutti i nuovi punti hanno derivate CAD e quota fra 0,00119415 e 0,00130512. Per 80.222 degli 84.241 vertici si usano le derivate CAD.

| Campo | Righe min / mediana / max | Vertici aggiunti | Tetraedri delle colonne | Matrici con ILU, MiB | Con vettori FGMRES, MiB |
|---|---:|---:|---:|---:|---:|
| Costante | 1 / 41 / 41 | 3.275.413 | 19.605.649 | 22.207,95 | 28.217,02 |
| Locale | 1 / 35 / 37 | 2.853.401 | 17.082.287 | 19.701,46 | 25.034,40 |

Il piano locale toglie 422.012 vertici rispetto a quello costante. Rispetto al diretto 689609 si risparmiano altri 696.024 vertici di strato. Le sole matrici stimate superano ancora il limite del job di 628,46 MiB prima di dati di geometria, comunicazione e altre strutture del solver. La stima presuppone che si raggiunga tutto lo spessore previsto e che il grafo esterno resti quello del pre-BL. Servono ancora l'estrusione, il controllo H9, l'adattamento esterno e la misura del picco del solver.

## R4, rappresentazione dello strato durante la crescita

29 dicembre 11:30 CET, 31af0f9998. Un piano da 17.082.287 tetraedri è incompatibile con la duplicazione della struttura Owned su sei processi e con la memoria del solver stimata sopra. In 689609 la sola ripresa delle basi senza CFD costava già circa 10 GiB di picchi cumulati. Verificati in RunLocalBL l'estrazione con le simmetrie, le derivate CAD, le quote, le soglie, la numerazione, il campo sull'interfaccia, H8 e la ricostruzione delle associazioni. In ExtrudeAndStitchBLMultiLayer il cammino retain_tets=false crea già soltanto i record del proprietario, ma ripete quattro coordinate e quattro tensori per tetraedro e un secondo indice per lo strato. Le sole riletture di staged prima di restituire il risultato riguardano il volume esterno e le facce senza avanzamento. VerifyBLFirstHeights riconosce le facce tramite tre ID della parete originale.

Lettura per la prova privata fino alla crescita sul checkpoint. Tenere nella mappa tutte le celle con associazioni fisiche, con almeno un ID originale o con strato 1. Per i restanti tetraedri protetti conservare la sequenza di emissione per proprietario, un solo record con coordinate e tensore per punto, quattro indici orientati, ID della cella, triangolo padre e strato. Identità e distinzione degli intervalli di ID obbligatorie. Rigettare associazioni o valori incongruenti, senza perdita di precisione. La parte indicizzata non può contenere facce originali. Confrontare prima con 689653 ricostruendo tutti i tetraedri protetti, sensori e titolarità. Rispettare H9 e il limite delle risorse. Non inviare una mappa parziale a H8, al controllo di proprietà, alla pubblicazione o alla CFD. Il salvataggio prima di H8 è privato, conserva entrambe le parti e non dimostra l'ammissibilità finale.

[Memorizzazione per indici](layers/indexed.inc), [lettura e calcolo](layers/main.inc), [generatore](layers/build.py), [verifica indipendente](layers/verify.py) e [lancio M6](layers/layers.sge). Il generatore riusa build_collar.py, collar.inc, build_coordinate.py, coordinate.inc, elastic_motion.inc, columns.inc, measure_growth.inc e build_h8.py dalla prova 689653 e frames.cpp da questa cartella. L'assemblaggio indipendente contro i sorgenti di 751510fc30 dà [questa firma](layers/pin.sha256). Sono 80 byte per punto locale e 32 per tetraedro indicizzato, oltre alle mappe di ricerca durante la crescita, alle celle esplicite e alla capacità inutilizzata dei vettori. Per 689653 confrontare i file di crescita, le colonne, i triangoli, i campioni e il volume esterno byte per byte. Ricostruire a parte l'identità di tutti i campi del volume protetto e dei livelli usando l'ordine effettivo di avanzamento. Il piano a quota costante e quello a ingressi equivalenti devono coincidere in tutti i campi controllati. Esecuzione ancora da verificare.
