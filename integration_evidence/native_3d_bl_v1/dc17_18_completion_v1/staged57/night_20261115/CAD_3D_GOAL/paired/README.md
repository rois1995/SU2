# Chiusura della superficie e confronto del ciclo con la rilettura

## Controllo delle sorgenti del 30 dicembre, 08:45 CET

Base 917884d1bd, prove registrate fino a 1f67c89eca. M6 690043 non supera la qualità, CRM-HL 690061 manca anche il tempo del secondo evento. Il secondo trasferimento di 690085 usa più tetraedri e uno stato ripristinato dal disco, con un lettore e una diversa esecuzione della fase CAD. Le quattro [pubblicazioni](../publication) devono ancora superare il controllo indipendente su connettività, orientazione e contatti. L'obiettivo successivo richiede i due eventi continui e il secondo isolato nella stessa versione. Confrontare i risultati fisici e l'intera storia dell'estrusione usando [questi strumenti](../twin/README.md).

1. [690081](../rims/README.md) individua un errore di costruzione. Una proiezione distante sulla faccia principale induce altre bisezioni obbligate di una traccia già rappresentata entro tolleranza. Verificati StateSurfaceGeometry, SheetFoot, SampleBound, CADSamples, CADWallDistance, le chiamate nelle cavità e la costruzione dei supporti. Su fallimento della stima principale usare i bordi trimmati adiacenti già ammissibili per la proiezione sulla stessa entità. Il test nuovo usa la corda del problema e la stessa carta con proprietario diverso come controllo negativo. Una stima per il controllo della distanza non fornisce né un vincolo di proiezione né una nuova normale. Controllare nel ciclo anche le suddivisioni evitate e la risoluzione dei 27 supporti. Nessun cambiamento a tolleranze, mobilità o ADAP_ANGLE.
2. [690083](../nearest/README.md), [690085](../resume/README.md) e [690092](../anchors/README.md) circoscrivono il costo determinante delle richieste CAD. Letti la costruzione per celle della griglia, il ciclo di ricerca, la distanza al triangolo, le due chiamate con suggerimento di faccia, il ripiego su ValueOfUV e il controllo continuo. Gli indici dell'albero per ciascuna cella conservano il primo triangolo in ordine di ingresso per i pareggi, compresi quelli fra celle. Usare il riquadro di faccia solo dove si richiede appartenenza al dominio trimmato. Riutilizzare solo coordinate UV finite con identici faccia e punto, nel modello interessato. Se il diametro fra due angoli supera quello della sfera, conservare il debito di prova della cella parametrica. Si richiede sempre il certificato continuo completo. Il controllo con soluzione vincolata al rettangolo 690080 ha alterato le distanze e resta escluso.
3. [Previsione della prima fila](../footprint/README.md) e [base ortonormale](../gram/README.md). Verificati RunLocalBL, il caricamento del secondo campo, entrambe le chiamate pre-BL a RunLocalCore, RunPass, RepairCADWall, CADWallDisk, CADCavityFill, PrepareSurfaceCollapse, il commit delle cavità, il controllo dei contatti fra proprietari e i test CADPatch3D. Nelle prove private l'operatore agisce sulla base salvata. Nel solver può intervenire alla fine dell'ultima passata ordinaria di chiusura, prima di LocateCADDefects. Nel percorso distribuito la prima passata usa Adapt. Solo Close con geometria CAD e parete BL attiva può cambiare. Il supporto originario deve avere un proprietario valido e le curve restano vincolate. Il nuovo costo opera nella fase di miglioramento, con passo normale di riferimento unitario. Richiedere anche i conteggi misurati sui tetraedri dopo la crescita e su H8. Un guadagno previsto non giustifica da solo la scelta. La base di 689969 contiene già cambiamenti privati rispetto a 690043. Il confronto integrato dovrà usare l'IGES originale.
4. [Firme](selection.sha256) del modello, della [variante sulle giunzioni](trim.py) e del test. [Patch di parete](../orthogonal/trial.patch) con controllo di provenienza separato. Per le prove di esecuzione usare gli oggetti del solver di goal_build5 e il suo toolchain. Controllare i gruppi esistenti, i quattro test selezionati su modello misto, le scelte geometriche e le misure di BL a parità di legge. I nuovi osservatori e il caricatore sono privati e non devono modificare la sequenza del ciclo. Nessuna nuova opzione nel solver e nessun intervento sul 2D.

Lettura adottata. Un tempo inferiore in un riavvio con un'altra estrusione non certifica l'equivalenza del calcolo. L'uguaglianza dei tre piani iniziali in 690092 si ferma prima del moto elastico. La nuova prova richiede anche il confronto delle decisioni per strato, delle mesh, dei riferimenti, del riavvio e delle storie. Mantenere separati esito del solver, conformità dei file e qualità di tutta la mesh. Il limite complessivo del PC resta locale. Per la coppia CRM-HL si richiedono 32 GiB per ciascuno dei sei processi in base al picco aggregato di 176.566 MiB di 690085. Rimangono fermi i 5.400 s per evento.

## Riproduzione delle prove G1

Il gruppo nuovo in GeometryBackend3D_tests sposta i numeri di riga delle prove che lo seguono. La selezione G1 include lo stesso file con firma bd41430d08d5. Lasciare intatto il manifest storico. La [preparazione](pinned.sh) controlla i 111 file della prova con la stessa lista. Mantiene una copia del solo sorgente di test originale, con il percorso delle intestazioni che porta alla candidata e la stessa rimappatura di __FILE__. Il resto dei dati viene letto direttamente dalla candidata. Compilare il test aggiuntivo nel gruppo misto della build e usare il test storico con le librerie ricostruite per G1. Nessuna modifica ai numeri di riferimento.

R3. La prima verifica in locale ha usato una cartella contenente solo i sorgenti del driver privato, senza gli altri 110 file di test. Ripetuta sul checkout con il singolo file di test estratto da 917884d1bd. Verificate le 111 firme e tutte le inclusioni relative del sorgente isolato. Confronto delle esecuzioni da fare su CFDHub.

## Integrazione dopo 22c9752c63

Il job 690099 è terminato con esito positivo sulle quattro pubblicazioni precedenti. Applicate le modifiche già verificate sulle due basi e il collegamento in NativeRemeshRun.inc. Aggiunto un controllo con una stella di raggio 10 e due vertici di un pannello alla stessa altezza, distanti circa 10⁻⁹. Il determinante della matrice di Gram nella base dei due lati si arrotonda a zero mentre il pannello resta orientato. Un lato protetto deve restare intatto senza perdere la stella. La prova del chiamante integrato, le prove di regressione e la qualità complessiva restano aperte.

## Candidata a0d124da37

[Dodici file](../goal_build6/delta.sha256) applicati alla copia congelata di goal_build5. [Ricevuta della compilazione](../goal_build6/compile.log), [collegamento](../goal_build6/build.log), [firme](../goal_build6/runtime.sha256). I due file parent.sha256 e links.sha256 coincidono con quelli della candidata precedente. Il percorso usa lo stesso nodo di compilazione e gli stessi oggetti per CEulerSolver e CSinglezoneDriver.

[690108](../goal_build6/account.log) supera [21 gruppi e 39 processi](../goal_build6/suite.csv). L'unica variazione nelle righe di esito di 690042 riguarda i due gruppi ampliati. Il gruppo misto passa da due casi e 95 asserzioni a quattro e 144. Il gruppo delle cavità passa da 16 casi e 1.051 asserzioni a 17 e 1.151. Le prove a due e quattro processi restano positive. La compilazione di riferimento produce il solver con firma 159005a5f084. La coppia continua e isolata è una prova separata con osservatori di fase e lettore privato inseriti in questa build.

## 690113, M6 IGES dalla mesh originale

[SGE](../goal_iges2/account.log), [configurazione](../goal_iges2/run.cfg), [sorgenti della prova](../goal_iges2/pin.sha256), [ingressi](../goal_iges2/inputs.sha256), [risultati](../goal_iges2/results.sha256), [storia CFD](../goal_iges2/history.csv), [risorse](../goal_iges2/resources.csv), [trasferimento](../goal_iges2/transfer.csv), [lettore fisico](../goal_iges2/check.log) e [bilancio per strato](../goal_iges2/ledger.log). Ripetere con [events.sge](../goal_iges2/events.sge), prima con argomento build sul nodo dei compilatori poi con sei processi su ag1, 12 GiB richiesti per slot. Riprodurre le tabelle di tempi e integrali con [resources.py](../cycles/resources.py) sulla directory dei risultati. Le copie di prebl, columns e triangles stanno anche in checkpoints/goal_iges2 sul disco locale. Lo stesso eseguibile privato 9d6e444c37ba è predisposto per il secondo evento su disco.

Eseguita la configurazione originale a 10° di vincolo geometrico e incidenza 3,06°. Gli ingressi CFD corrispondono al controllo 690043. Le decisioni sul nuovo ventaglio rimuovono due e quattro centri. Job da 1.449 s, uscita CFD 0, uscita SGE 1 per entrambi i [controlli](../goal_iges2/ledger.time) di [qualità](../goal_iges2/check.time). Nessuna cella priva di misura. I due cicli non sono ancora accettabili.

| Misura | Primo | Secondo |
|---|---:|---:|
| Iterazioni CFD dopo la sostituzione, 20 iniziali | 500 | 500 |
| Punti e tetraedri | 337.201 e 1.998.030 | 535.215 e 3.229.944 |
| M→S massimo e S→M campionato, mm | 0,0965485 e 0,0957762 | 0,087861 e 0,0865983 |
| Supporti, tessere certificate in continuo | 8/8 e 33.707 | 8/8 e 33.694 |
| H9, rapporto con la quota locale | 15.504/15.504, 0,914634–1,079987 | 20.773/20.773, 0,914634–1,07996 |
| Colonne, strati min/p10/p50/p90/max | 7.870, 20/29/36/38/39 | 10.506, 14/23/27/36/39 |
| Frazione di spessore min/p10 | 0,614118 / 0,970980 | 0,639151 / 0,969470 |
| Fermate per validità e contatto | 5 e 3 | 3 e 2 |
| Tempo nativo massimo e copertura minima | 136,371 s e 99,84% | 214,192 s e 99,85% |
| Somma dei picchi al ritorno nativo e dopo la sostituzione, MiB | 7.583 e 8.805 | 12.726 e 16.999 |
| Sostituzione, di cui trasferimento | 34,879 s, 29,179 s | 78,972 s, 69,872 s |
| Massimo scarto relativo degli integrali del flusso | 5,276×10⁻¹⁶ | 0 alla precisione stampata |
| ν̃ limitata, scarto relativo residuo | 4.623 e 4,321×10⁻¹⁶ | 6.970 e 1,014×10⁻¹⁰ |

La somma del limite per campionamento e deflessione supera 0,1 mm. Per il verdetto fanno fede le suddivisioni continue, senza insuccessi né pannelli indeterminati. Basi osservate identiche ai due native_bl_base. Alla seconda proiezione 39.444 nodi P1, nessun ripiego. Previsione della complessità alla stessa scala 478.301 contro 331.962 punti BL usando quota costante e locale, rispettivamente. La previsione con 168.485 esterni è 500.447 a fronte di 535.215 punti. I contributi effettivi sono 373.088 e 162.127. La ricombinazione introduce 63.634 punti nella fascia. Questa è una parte dello scarto, insieme al diverso numero effettivo di colonne e strati. I 500.000 punti sono un obiettivo di complessità. I due trasferimenti hanno zero stati inammissibili, densità minime 0,55069 e 0,42767, energia interna per volume minima 114.339 e 86.935. Lo scarto ν̃ dopo i limiti al secondo evento peggiora da 4,481×10⁻¹¹. Il valore finale log RMS della densità è −4,57518. Questi risultati non attestano convergenza aerodinamica.

### R5 e scelta della costruzione

| Dominio | Tetraedri | q | J | Forma | L | Entrambi | Almeno uno |
|---|---:|---:|---:|---:|---:|---:|---:|
| BL 1 | 1.760.313 | 2.112 | 1.949 | 3.023 | 18.537 | 1.401 | 20.159 |
| Esterno 1 | 237.717 | 553 | 477 | 604 | 7.317 | 513 | 7.408 |
| BL 2 | 2.222.196 | 1.582 | 1.461 | 2.423 | 34.594 | 386 | 36.631 |
| Esterno 2 | 1.007.748 | 234 | 187 | 252 | 13.495 | 202 | 13.545 |

La prima violazione è già nella [prima fila](../goal_iges2/distribution-1.csv), 85 difetti di forma e 73 di lunghezza, 156 distinti. [Evento 2](../goal_iges2/distribution-2.csv), 279 e 302, 552 distinti. Le celle BL fuori specifica scendono rispetto a 690043 da 20.314 a 20.159 e da 37.211 a 36.631. Le terminazioni per validità del secondo evento scendono da 123 a 3, quelle per contatto aumentano da 1 a 2. Il minimo di strati diminuisce da 15 a 14. Non è isolabile il contributo di un singolo operatore al secondo evento dopo il cambiamento della prima soluzione.

Restano 27.567 e 50.176 difetti nell'intero volume. Tra i tetraedri BL con L eccessiva, 17.121 e 23.762 sono oltre lo strato 20. Invece 1.623 dei 2.423 difetti di forma del secondo BL stanno nei primi dieci strati. I [limiti analitici](../limits/README.md) isolano anche i triangoli su cui il solo spostamento dell'apice è insufficiente. La correzione del ventaglio è utile prima del BL ma non risolve la connettività tra colonne. Nessuna modifica delle soglie. Verifica esatta indipendente di orientazione e contatti da ripetere su queste due pubblicazioni. Restano aperte le regressioni sulla stessa candidata.

## Secondo evento M6 da disco, 690123

[Controllo](../goal_iges2/replay/check.log) su sei processi, stesso eseguibile strumentato 9d6e444c37ba del 690113. La prova privata rilegge la prima mesh, le due basi persistenti e il restart CFD, ripristina il target e i campioni locali ordinati del secondo evento, salta il primo ciclo CFD e ricalcola l'adattamento. Sono identici xyz e sei campi su 337.201 punti. Coincidono gli ingressi della costruzione, la base prima dell'estrusione e le 443 osservazioni di crescita per processo. Il conteggio delle differenze di arresto dopo l'unione MPI è zero, limitatamente ai voti registrati. I 15.482 punti di bordo hanno la stessa dimensione e lo stesso legame CAD.

[File pubblicati](../goal_iges2/replay/results.sha256) contro [continuo](../goal_iges2/results.sha256), identici mesh, native_ref, native_bl_base e restart. [Confronto](../goal_iges2/replay/ledger.log) su 500 passi di 18 valori CFD, zero differenze. H9 su 20.773 triangoli, CAD 8/8. [Trasferimento](../goal_iges2/replay/transfer.csv) con variazioni di flusso nulle alla precisione stampata, Nu_Tilde limitato in 6.970 punti, variazione relativa 1,014e−10. Minimi di densità e densità di energia interna 0,42767 e 86.934,54 su 535.215 punti. [Tempi e memoria](../goal_iges2/replay/resources.csv) con massimo nativo 216,315 s, copertura minima 99,85%, sostituzione 80,563 s di cui 70,990 di trasferimento. Somma dei picchi 11.913,81 MiB al ritorno del remesher, 15.998,32 MiB a fine processo.

R5, SGE 1 dopo 901 s con CFD_RC=0. L'unico rifiuto del controllo finale è q/J/L. Si riproducono esattamente i 36.631 difetti BL e i 13.545 esterni, nessuna cella BL senza misura. La prova stabilisce la ripartenza con il medesimo target. Restano aperte qualità e ammissione dell'intero ciclo.

## CRM-HL STEP, confronto a sei processi fra 690061 e 690127

Gli eventi del nuovo ciclo usano la stessa versione a0d124da37 e lo stesso programma strumentato del 690113. La configurazione è quella interna HLPW5 a 6° e Re 5,9 milioni. Estrusione convenzionale con ricombinazione di due file successive. Gli esiti non qualificano il nuovo fronte. L'evento 2 parte dalla soluzione e dalla base del rispettivo primo evento. Cambiano anche la metrica e le altezze locali. Non si può attribuire la differenza di tutti i contatori a una sola modifica.

| Grandezza | E1 precedente | E1 attuale | E2 precedente | E2 attuale |
|---|---:|---:|---:|---:|
| Triangoli di parete, tutti verificati da H9 | 168.653 | 166.165 | 255.987 | 250.775 |
| Tetraedri BL finali | 19.542.422 | 19.380.697 | 27.413.267 | 27.026.846 |
| q o J sotto soglia nel BL | 265.556 | 120.013 | 130.602 | 37.079 |
| Forma sotto soglia al primo strato | 8.997 | 2.174 | 8.409 | 795 |
| L oltre 1,8 nel BL | 354.916 | 349.510 | 370.411 | 334.041 |
| Di cui al primo strato | 395 | 358 | 1.624 | 1.178 |
| Unione BL | 565.368 | 417.753 | 460.882 | 346.413 |
| Unione esterna dopo H8 | 123.823 | 118.651 | 93.686 | 73.540 |
| Scarti strict sul volume | 689.191 | 536.404 | 554.568 | 419.953 |
| Preparazione in secondi | 1.763,72 | 1.127,81 | 3.932,71 | 1.426,31 |
| Estrusione in secondi | 124,21 | 112,82 | 303,20 | 207,88 |
| Tempo massimo nativo in secondi | 3.047,87 | 2.201,71 | 5.828,50 | 2.917,22 |

La prima fase pre-BL rimuove 674 centri su 2.210 segnalati, la seconda 191 su 640. H9 copre tutte le facce, con rapporti fra 0,914634 e 1,08 rispetto alle altezze locali. Numero di strati min/p10/p50/p90/max pari a 6/31/35/36/37 e 4/23/31/36/41. I rapporti di profondità minima e al decimo percentile sono 0,03628 e 0,96740 poi 0,10716 e 0,96872. Al primo evento 796 colonne si fermano per validità e 61 per collisione, al secondo 834 e 27. Il decimo percentile non risolve il problema delle terminazioni locali. Rimane necessaria l'analisi dell'area e della causa per marker.

In entrambe le direzioni passano tutte le 27 facce STEP, con zero proiezioni fallite o rimaste da dimostrare. Rispettivamente 13.204.068 e 15.202.907 campioni inversi, 865.247 e 865.563 tessere per la copertura continua. Massimi globali in pollici mesh verso CAD 0,048728 e 0,047262, campioni CAD verso mesh 0,048277 e 0,045582. I massimi globali e la maggiorazione per la deflessione globale non sostituiscono il controllo locale per marker.

I fallimenti strict riguardano 536.404 su 22.241.741 e 419.953 su 30.700.960 celle. Fra gli scarti BL, solo la taglia fallisce in 297.740 e 309.334 celle. Oltre lo strato 20 si contano 295.325 e 241.454 celle troppo lunghe. Il massimo esterno di L è 122,137 e 42,252 nei due eventi. Questi estremi richiedono la verifica degli spigoli distinti, della metrica di raccordo e delle cause di arresto. Uno scarto medio modesto non li giustifica.

R3 del [riepilogo](summary.py). La prima lettura cercava rms[Rho] senza gli spazi di allineamento del CSV. La successiva ipotesi di unicità di tutte le intestazioni è falsa su CRM-HL. Il lettore ora normalizza gli spazi e verifica l'uguaglianza dei valori in ogni colonna ripetuta. Il controllo di finitezza ha trovato un campo Buffet non finito all'iterazione iniziale di CRM-HL. Viene registrato esplicitamente. La normalizzazione in CNSSolver::Buffet_Monitoring divide per il modulo dell'attrito locale e la velocità di riferimento, quindi è indefinita in un punto con sforzo nullo. I punti nulli sono contati nel seguito. Ogni altro campo e ciascun record successivo devono essere finiti. Nessuna modifica al solver o ai controlli del trasferimento.

[Prima e seconda sostituzione](../goal_crm2/resources.csv) su 3.682.487 e 5.059.099 punti, massimi di 192,669 e 860,714 s inclusi 120,954 e 757,918 s per il trasferimento. La somma dei picchi dei sei processi alla restituzione nativa è 51.273,79 e 111.228,57 MiB, di cui il registro delle strutture tiene conto di 21.674,52 e 31.109,99 MiB. Alla fine della sostituzione raggiunge 74.089,78 e 175.229,79 MiB. Le misure sono cumulative. Sottrarre due picchi non isola l'occupazione di una singola fase. Coperture minime dei timer 99,9248 % e 99,8796 %. Il [job](../goal_crm2/account.log) dura 6.855 s, con 170,839 GiB di picco virtuale secondo lo scheduler. Controllo di memoria superato.

Il [trasferimento](../goal_crm2/transfer.csv) usa 137.963.505 e 484.412.287 coppie sovrapposte. Nessuno stato inammissibile, 46.568 e 38.739 valori SA limitati. Variazioni relative massime degli integrali del flusso 3,963e−16 e 1,982e−16. Per Nu_Tilde 1,490e−15 e 5,589e−16. Un passo per ciascuna mesh, log RMS di densità −0,8693961464 e −1,123896431. Si dimostra il collegamento, senza conclusioni su convergenza o attendibilità dei coefficienti aerodinamici. Il [riepilogo degli otto eventi](current.csv) si rigenera con python3 paired/summary.py . dalla cartella CAD_3D_GOAL dopo aver ripristinato i file originali identificati dai rispettivi receipt.list. Gli spazi vuoti indicano misure assenti nelle prove originarie.

[SU2 restituisce zero](../goal_crm2/cad_pair.o690127), [ledger](../goal_crm2/ledger.log) e [check](../goal_crm2/check.time) restituiscono uno. I due motivi sono indipendenti. Il primo respinge la qualità volumetrica, il secondo incontra il valore iniziale di Buffet prima delle verifiche dei file. Il [controllo delle superfici](friction.py) sui tre VTU con firma di results.sha256 trova [26 punti su 38.764](friction.log) con attrito e y+ nulli, nessuno in simmetria. Confermato il vettore nullo anche sul CSV in doppia precisione, ad esempio al punto 5608. L'indicatore usa un prodotto scalare diviso per la norma di questo vettore e della velocità indisturbata. Nessun punto nullo sugli 83.303 e 125.691 punti successivi. La causa del valore indefinito è distinta dalla valutazione della qualità del BL. I tre VTU devono trovarsi in checkpoints/goal_crm2 per ripetere la misura.

### Verifica della causa del Buffet iniziale

[Controllo](stencil.py) sul file SU2 donatore e sull'uscita a doppia precisione del ciclo zero, con hash e corrispondenza esatta fra indici, coordinate e pareti monitorate. [Risultato](stencil.log) e [firme](stencil.sha256). I 26 nodi con sforzo e y+ nulli sono esattamente tutti quelli privi di un vicino fuori parete. Tutti i 95 tetraedri incidenti hanno i quattro vertici su pareti con velocità imposta nulla. La quota di area attribuendo un terzo di ogni triangolo a ciascun vertice è 61,96 in² circa, ovvero 0,02084% dell'area di riferimento. Il conteggio per marker include nodi condivisi. Con allineamento nullo e λ = 0 la stima del contributo al sensore sarebbe 0,0001042. La quadratura effettiva usa le normali duali. Non dedurre da questa stima la variazione della forza aerodinamica.

R4. In CNSSolver::Buffet_Monitoring il coseno è indeterminato per sforzo nullo o velocità indisturbata nulla. Norm calcola la radice di SquaredNorm. Il denominatore nullo precede l'integrazione, la riduzione e la scrittura in CFlowCompOutput. Il valore di superficie può entrare anche nell'obiettivo BUFFET_SENSOR. Il sensore è valutato dal master in CFVMFlowSolverBase. Conservare il prodotto originale per norme non nulle e l'intera legge logistica. Verificare che un vettore privo di direzione dia proiezione neutra, senza tolleranza arbitraria, compreso il caso λ diverso da zero. Il ciclo successivo deve ancora superare il controllo originale della storia. Il file di 690127 resta respinto.

### Correzione del sensore, verifica circoscritta

La normalizzazione ora tratta un vettore a norma quadratica nulla come allineamento nullo. Senza direzione non viene valutata la radice della norma nulla. Il valore passato alla legge logistica è zero, quindi resta valido anche l'offset configurato. La modifica è comune ai chiamanti di CNSSolver e può interessare l'obiettivo di ottimizzazione BUFFET_SENSOR per dati che in precedenza davano un valore indefinito. Il calcolo dei residui non è cambiato.

Dalla cartella di prova copiare i [tre file](buffet/test.sha256) e la firma in una directory temporanea. Usare [test.sh](buffet/test.sh) con il percorso assoluto del repository come argomento, tramite agent-cpu a un core e priorità 19. Il test estrae dal vecchio sorgente verificato e da quello corrente le stesse istruzioni di velocità, proiezione e sensore e le compila contro il vero GeometryToolbox. [Log](buffet/local.log), [costo](buffet/local.time) e [sorgenti](buffet/source.sha256). Riprodotto il valore indefinito per attrito nullo, poi nove casi senza direzione finiti senza eccezione di divisione o operazione invalida, 15 direzioni con valore identico. Un NaN nello sforzo resta visibile con corrente finita non nulla. Restano da verificare la compilazione integrata e la storia CFD. Il confronto da disco di 690127 richiede il vecchio binario.

## Secondo evento CRM-HL da disco, 690177

[Ingresso isolato](../goal_crm2/replay/start.sha256), [risultato continuo](../goal_crm2/results.sha256), [risultato isolato](../goal_crm2/replay/results.sha256), [controllo dei file](../goal_crm2/replay/check.log) e [riconciliazione](../goal_crm2/replay/ledger.log). Binario privato invariato di 690127, SHA256 9d6e444c37ba76617e71865409d15d0eb4bfb52d8274458ef7f077eea2caeb05. Non contiene la modifica a Buffet. Dal primo evento ripristinati 3.682.487 punti XYZ e sei componenti esatti, 86.701 campioni di h₀ e la base senza strati. Anche le firme di input, pre-BL, colonne, triangoli e sei file di altezze dell'evento rigenerato coincidono. In ciascun rank 601 registrazioni della crescita, 679 voti di arresto distinti dopo l'unione e nessuna divergenza.

La base rigenerata ha 607.019 nodi e 3.306.276 celle, 130.503 nodi di bordo e 4.579 tracce. H9 copre 250.775 facce, rapporti da 0,914634 a 1,08. Il certificato continuo passa su 27 facce su 27, 865.563 tasselli, 15.202.907 campioni CAD e zero casi irrisolti nelle due direzioni. Gli estremi mesh verso CAD e CAD campionato verso mesh sono 0,0472618 e 0,0455824 in. La soglia dipende dal marker.

I quattro file SU2, native_ref, native_bl_base e restart sono identici byte per byte a quelli pubblicati al secondo evento di 690127. Il [trasferimento](../goal_crm2/replay/transfer.csv) riproduce le sei variazioni stampate e i 38.739 valori SA limitati. Minimi della densità e dell'energia interna per volume sul restart a 5.059.099 punti pari a 0,00510478 e 1.041,73. Nella singola iterazione successiva coincidono tutti i 25 campi, comprese le colonne ripetute. La verifica riguarda la prosecuzione e la riproducibilità a partire dagli stessi ingressi salvati. Resta aperto il secondo ciclo completo sulla versione finale.

R5. Il [job](../goal_crm2/replay/account.log) esce 1 in 4.710 s, SU2 ritorna 0. Fallisce soltanto la qualità strict con 346.413 celle BL e 73.540 esterne su 30.700.960, cioè gli stessi 419.953 rifiuti dell'evento continuo. Il [resoconto delle risorse](../goal_crm2/replay/resources.csv) distingue tempi annidati e picchi cumulati. R3. Nel log alle righe 3431–3434 il timer di trasferimento del rank 2 e due riepiloghi hanno interrotto la riga del rank 4 dopo total. La prima lettura vedeva due rank. Il lettore ora riunisce i due frammenti di una riga di fase solo in presenza di record timer completi tra total e other. Nessun valore ricostruito e log invariato. Si ricompone una sola riga. I sei CSV precedenti di risorse e trasferimento di 690113, 690123 e 690127 sono invariati al byte.

Dopo 690177, [inventario](../retire/goal_crm2-copies.log) e [consolidamento](../retire/goal_crm2-shared.log) di 20 copie corrispondenti a 6.993.504.720 byte logici. I collegamenti interni allo studio puntano agli originali dell'esecuzione continua. Verificate nuovamente tutte le firme degli ingressi, dei risultati e dei controlli, compreso start.sha256. Conservare gli originali come immutabili.

## Verifica delle mesh dei cicli continui

[690261](../publication/README.md#controllo-indipendente-della-versione-a0d124da37) supera i controlli di segno, incidenza e contatto sulle quattro mesh convenzionali firmate di 690113 e 690127. Il [controllo separato della soluzione STEP](../goal_tets2/state.log) conferma valori finiti e corrispondenza delle coordinate in entrambi i restart. La sola voce non finita in history.csv è Buffet alla riga iniziale. Il verdetto sulla storia resta negativo per questa versione.
