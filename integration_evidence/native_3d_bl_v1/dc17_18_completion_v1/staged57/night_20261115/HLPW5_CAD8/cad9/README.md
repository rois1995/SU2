# CAD 3D · Ricostruzione delle cavità con parete curva

[Autorizzazione](order.md) · [Confronti precedenti](../DECISIONI_3D.md) · [Avanzamento](../../progress.md)

## Obiettivo di questo intervento

HLPW5 TC1 contiene regioni in cui le diagonali di parete vanno sostituite insieme. Sul volume del job 688889 sono state escluse 112 triangolazioni a interfaccia invariata. Le tre regioni delle facce 6 e 7 ammettono una soluzione includendo una o due celle adiacenti. La necessità immediata è scoprire tali sostituzioni senza un elenco di modifiche preparato offline.

Consumo i difetti ancora presenti dopo la riconnessione CAD. Formo componenti per adiacenza su un solo supporto, con contorno semplice, senza attraversare curve protette, interfacce di partizione o spigoli di feature. Provo le triangolazioni del contorno con i vertici esistenti, limitando la ricerca ai triangoli con orientazione CAD e dominio validi e campioni entro la tolleranza del marker. Riconnetto le stelle delle diagonali interne, consentendo solo la prima fascia di vicini di faccia. Una faccia da coprire vincola il lato del quarto vertice di un tetraedro. Uso questo vincolo e i segni esatti per cercare un riempimento deterministico. La ricerca ha un tetto di lavoro locale. Se resta incompleta deve rifiutare senza pubblicare.

Conservo la transazione già usata per lo scambio di diagonale, con controllo dell'interfaccia orientata, validità, rapporto volumetrico, contatto, parametri geometrici e annullamento. Mantengo tutte le coordinate, il contorno, le facce fisiche esterne, i sensori e gli identificativi dei punti. Nessuna decisione in base a nome caso, coordinate predefinite, ID reali o numero di processi. La validazione finale della geometria rimane separata dai controlli sui candidati.

## Controllo sorgenti R4 prima delle modifiche

- `CNativeLocalCore3DPass.cpp` chiama `CADPatchWork` solo nello stadio di superficie, prima della rivalutazione locale. `CNativeLocalCore3DSurface.cpp` seleziona i difetti escludendo anche alcuni vicini corti. Partire dai candidati e recuperare l'intera componente locale, rivalutando sulla connettività corrente.
- `CNativeLocalCore3DCADPatch.inc` recupera prima le stelle a un apice poi prova la diagonale alternativa con un solo vertice interno visibile da tutto il guscio. `NoExistingReconn` può quindi lasciare un riempimento valido da trovare. Nessun cambio a tale percorso se funziona.
- `PatchRepair` in `CNativeLocalCore3DPatch.cpp` già gestisce Copy, Relabel, Interface, StageSurfaceCells, Prepare, ExactlyPositive, FreshCellsTouch, Trial e Install. Riutilizzare la transazione per coordinate immutate. `CNativeCavity3D.cpp` richiede un contorno orientato e una palla topologica. Una somma di volumi non prova la separazione. Mantenere i test geometrici e di contatto, compreso quello distribuito al termine del passaggio.
- Contraddizioni e lettura adottata. Il prototipo offline fissa triangoli e tetraedri e usa una ricerca lineare esterna. Il solver deve produrli senza conoscere il risultato e senza nuove dipendenze. Il limite di 128 vale per la sostituzione. Per la ricerca iniziale uso al massimo 64 celle, come MaximumCavityCells. Le prove storiche a rapporto 0,0001 sono superate dalla soglia pre-BL di 0,004 nelle catture attuali. Il solver legge le opzioni correnti. Il valore 0 è un ID di nodo valido, non un indicatore di assenza.
- Ingresso della verifica mirata. Volumi e STEP originali delle tre regioni, percorsi ordinari e selettivi. Esito richiesto per il recupero delle tre regioni sulla copia completa con un proprietario, senza piani suggeriti al solver. Si richiede la riduzione dei difetti e del massimo dopo il secondo passaggio, conservazione di punti e vincoli, nessuna inversione o perdita di conformità. Controlli negativi per frontiera, feature e rifiuto. Rimangono obbligatorie le verifiche di integrazione e i gate completi dopo questo stadio.

## Prova del riempimento con superficie prescritta

[Traccia e hash](fill.txt) e [controllo](fill_check.cpp). Riprodurre nei percorsi dello studio con `bash check.sh` dalla cartella della prova contenente i due include. L'eseguibile usa il predicato di orientazione e `ConformingDisjoint` di SU2. I due elenchi di tetraedri di riferimento sono saltati integralmente. Solo questa prima prova legge le facce rimosse e quelle nuove. Il controllo ricostruisce le stelle delle diagonali interne, prima con i vicini a due facce in comune, poi se occorre con i vicini a una faccia. Tutte le celle devono essere positive e rispettare 0,004, il contorno deve coincidere con orientazione e ogni coppia deve essere conforme e disgiunta.

| Regione | Celle di partenza con i vicini | Celle in uscita | Celle rimaste identiche | Esito |
|---|---:|---:|---:|---|
| 142130 | 16 | 27 | 0 | superato |
| 210093 | 29 | 48 | 11 | superato al secondo insieme |
| 306766 | 30 | 46 | 7 | superato |

La prima compilazione del controllo mancava dell'include di `MaximumReplacementCells`. Aggiunto `CNativeCavity3D.hpp`. Con tutti i vicini insieme la ricerca esplorativa non trovava il terzo riempimento. Limitare la prima espansione ai vicini con due facce comuni ha ridotto la ricerca, da solo è stato insufficiente. Eliminare ricorsivamente i tetraedri con una faccia interna priva di vicino ha dato i tre risultati indicati a parità di limite. La regione 306766 ha 26 celle nelle stelle e quattro vicini a due facce, rettifica della stima iniziale di 28 e due. Sono controlli di un componente ancora isolato. Restano da verificare la selezione delle facce, l'ammissione completa e i passaggi distribuiti.

## Selezione automatica sulla parete e nel volume

[Script](replay.py), [input e binario](joint1/inputs.sha256), [log completo](joint1/run.log). Un rank su nodevg-a-1, `nice -n 19 timeout -k 10 410 python3 -B replay.py` nella cartella dei quattro sorgenti. Il driver usa SU2 e OCCT, con i vincoli fisici e i parametri della cattura. Non legge né le proposte di modifica né i risultati precedenti. Il confronto a 13 campioni per triangolo è diagnostico. Il profilo della superficie è limitato a una singola faccia regolare per volta.

La ricerca parte dagli spigoli residui della fase multi-apice. Se le facce oltre la tolleranza formano un disco semplice, ricava l'anello orientato e minimizza il massimo scarto campionato per intervalli dell'anello. Per il volume conserva esattamente il guscio esterno alla parte sostituita. Prima della transazione controlla anche tutte le coppie di tetraedri. L'inserimento usa lo stesso percorso di validazione e rollback della riconnessione su una diagonale. Non inserisce né sposta nodi. Sono ammesse solo regioni locali, senza attraversare feature, tracce, cambi di supporto o tagli di partizione. Limiti della ricerca privata di questo operatore: 16 vertici di anello, 48 nel volume, 2 milioni di verifiche dei candidati per riempimento, al massimo PatchAttemptsPerPass tentativi, 64 celle in ingresso e 128 in uscita. L'assenza di una proposta valida lascia la mesh inalterata.

| Regione | Violazioni prima e dopo | Max prima e dopo in pollici | Celle con selezione attiva | Angolo max dopo |
|---|---:|---:|---:|---:|
| 142130 | 10 → 0 | 0,597589 → 0,021044 | 218 → 228 | 1,77° |
| 210093 | 10 → 0 | 0,658731 → 0,023210 | 216 → 229 | 2,77° |
| 306766 | 14 → 0 | 0,549247 → 0,045501 | 351 → 369 | 27,31° |

Il percorso diretto e quello selettivo concordano sulle tre superfici misurate e sul secondo passaggio senza modifiche. Sulla 306766 il primo esegue tre operazioni e termina con 371 celle, il secondo ne esegue una e termina con 369. Ogni controllo include la positività, `Mesh::Check`, le facce fisse e gli spigoli protetti. Nessun angolo oltre 90° rimasto nei tre ritagli. La libreria MPI segnala un dispositivo OpenFabrics non inizializzato sul nodo della prova a un rank. Contatto fra rank, verifica globale di Hausdorff, BL e flusso restano da valutare su questa versione.

## Verifiche di ammissione e rifiuto

[Driver Catch2](unit.py), [esito iniziale](test2/run.log), [esito finale](test3/run.log), [hash](test3/unit.sha256). Compilazione a un processo in una nuova cartella sorella di `joint1` con `python3 -B unit.py`. Riutilizzato l'oggetto della patch del replay. La prima ricerca nella banca dati di compilazione trovava due target con lo stesso sorgente principale, selezionato esplicitamente `UnitTests/test_driver.p/`.

Sul cilindro chiuso senza apice interno una diagonale rimossa dalla parete può ancora appartenere a un tetraedro dietro la parete. Due delle 98 asserzioni iniziali confondevano questi due insiemi di spigoli. Sostituito il controllo con l'uguaglianza dell'insieme esatto dei triangoli fisici orientati della parete. Le facce posteriori restano identiche. Il test copre anche il taglio della stella, i vincoli sulla diagonale vecchia e nuova, il rollback geometrico, il caso già conforme e il foro nel dominio. Superate 105 asserzioni su 105 e le 740 asserzioni dei 13 casi CAD precedenti. Il solver è rimasto fermo a `824314e503` per tutta la verifica.

## Prove su due processi

I confronti usano uno stesso taglio sui baricentri dei tetraedri e lo stesso oggetto di produzione di `joint1`. I job 689223, 689226, 689228 e 689233 sono terminati con codice 0. I numeri geometrici sono quelli dopo due passaggi. `VerifyPassContact` è eseguito dopo ogni passaggio distribuito. Il taglio MPI è ricostruito deterministicamente perché il file v1 non memorizza i rank.

- [689223, tre regioni](pair1/mpi.sha256). [142130](pair1/vol6p.log), [210093](pair1/face6west_vol6p.log), [306766](pair1/vol7.log). Tagliare la stella conserva 10, 10 e 14 violazioni. Le due chiamate esistenti a FocusBorders riuniscono rispettivamente 218, 216 e 351 celle sul rank 0, spostandone 71, 119 e 43. Tutte le deviazioni campionate rientrano nella soglia. Con le sole stelle dei vertici degli spigoli guida e dei loro opposti rimangono dieci difetti in 210093.
- [689226, superficie del confronto precedente](wide1/large.log). 2.692 celle, 228 triangoli, 32 difetti, massimo 1,189795 in. Con la frontiera immobile restano 24 difetti. Con FocusBorders migrano 1.676 celle e restano 13 difetti, massimo 0,549247 in. Lo spigolo 261510–1552598 sopravvive.
- [689228, controllo dei vincoli della prova](wide2/cad9_wider.o689228). Il ritaglio di 2.692 celle limitava la superficie a cinque etichette originali, congelando artificialmente cinque delle dodici diagonali di 306766. Mantengo l'esito originale. Una seconda prova considera tutti i triangoli sulla stessa faccia STEP 7, con le tracce reali protette, senza il filtro sugli apici applicato dallo script. Restano 31 difetti con [un proprietario](wide2/single.log), 35 con [due e FocusBorders](wide2/pair.log), in entrambi i casi massimo 0,549247 in. Il volume non contiene 80 celle del ritaglio completo precedente.
- [689233, unione degli stessi due insiemi di celle](union1/inputs.sha256). L'intersezione coincide per ID, connettività e facce fisiche. Risultano 2.772 celle e 481 triangoli, 57 oltre soglia. Dopo due passaggi con [un proprietario](union1/single.log) restano 20 difetti, massimo 0,318235 in. Con [due rank](union1/pair.log) restano 45 a taglio invariato e 35 con FocusBorders, massimo 0,549247 in con 1.731 celle migrate. La sola disponibilità delle stelle degli spigoli guida lascia 38 violazioni anche includendo gli opposti. La prova su un proprietario e quella su due hanno connettività diversa già dopo il primo passaggio.

## Assegnazione delle stelle interessate ai rank

[Prova diagnostica con MPI](migration1/migrate.log), job 689238, stesso taglio su 2.772 celle. Ogni rank pubblica solo i triangoli attivi oltre soglia. Se due di essi condividono una diagonale modificabile, si riuniscono i vertici della sua stella volumetrica e tutte le celle che li toccano. Il file globale è usato solo per il confronto indipendente. Misure dopo due passaggi, contatto superato su tutte le varianti.

| Destinazione | Celle migrate | Max rispetto alla media | Fuori soglia | Max in pollici |
|---|---:|---:|---:|---:|
| Due passaggi di FocusBorders | 1.731 | 1,541 | 35 | 0,549247 |
| Rank inferiore | 1.251 | 1,195 | 20 | 0,318235 |
| Rank superiore | 68 | 1,757 | 20 | 0,318235 |
| Rank inferiore con un livello aggiuntivo | 1.606 | 1,451 | 20 | 0,318235 |
| Rank superiore con un livello aggiuntivo | 114 | 1,790 | 20 | 0,318235 |

La quantità trasferita da ShiftBorders comprende anche celle rispedite allo stesso processo. Il conteggio delle migrazioni da solo sottostima il costo. Il risultato migliore sullo sbilanciamento e quello sul numero di celle spostate appartengono a due direzioni diverse.

### Controllo sorgenti R4 prima dell'integrazione

La mancanza è la proprietà comune delle stelle complete. Il solo spostamento dei vertici sulle frontiere tramite due chiamate a FocusBorders non include gli apici interni e le celle di raccordo. In `NativeRemeshRun.inc` la seconda fase pre-BL può usare lo stato aggiornato dalla prima. Il caricamento di un checkpoint pre-BL salta entrambe. Il nuovo metodo in `CNativeLocalCore3DShift.cpp` è riservato alla transizione fra le due fasi CAD. Mantenere la migrazione precedente sulle geometrie senza CAD e in assenza di regioni utilizzabili. Nessuna modifica al formato di file e ai parametri del caso.

Si mantiene la direzione Lower per l'equilibrio osservato. Nel confronto a due processi tutti i punti della prova condividono una destinazione artificiale. In produzione, per ciascuna componente di stelle connesse usare il minimo rank effettivamente coinvolto, letto dagli incontri sui punti. Conflitti fra stelle vicine possono lasciare un taglio. Mantengono autorità i controlli di completezza, validità, interfaccia e contatto. Usare scambi limitati di identificativi fra i lavoratori. Tetraedri e sensori si spostano solo con la migrazione ordinaria. Non imporre una raccolta della mesh su un processo.

Verifica richiesta. Riuscire a riprodurre sulle 2.772 celle il massimo e i difetti della prova ad un proprietario, senza prescrivere gli spigoli al nuovo metodo. Confrontare con il vecchio metodo, rilevare sbilanciamento, passaggio su altri tagli, conservazione delle righe, rifiuti e contatto MPI. Controllare i costi della selezione rispetto alla migrazione. Le prove ridotte non certificano la mesh intera.

## Prova dello scambio integrato sui volumi di HLPW5

[Generatore](owner.py) e [lancio MPI](owner.sge). Il piano del taglio resta fissato dalla prova. Il codice in Common vede solo le proprie celle e la geometria. Le prove con e senza contatori usano la stessa partizione e lo stesso limite di 19.073 MiB. Il valore di picco stampato da questa prova riguarda le strutture dello scambio.

| Regione | Fuori soglia all'ingresso | [689242](owner1/owner.log) | [689243](owner2/owner.log) | Massimo finale, in |
|---|---:|---:|---:|---:|
| [142130](owner2/vol6p.log) | 10 | 0 | 0 | 0,021044 |
| [210093](owner2/face6west_vol6p.log) | 10 | 10 | 0 | 0,023210 |
| [306766](owner2/vol7.log) | 14 | 0 | 0 | 0,045501 |
| Volume di 2.772 celle | 57 | 20 | 20 | 0,318235 |

R5, prima divergenza in [210093](owner1/face6west_vol6p.log). Il primo collegamento di FocusCADPatches trasferiva la stella delle diagonali. Nella stessa operazione RecoverCADDisk considera anche il tetraedro dall'altro lato di ogni faccia. Delle 216 celle, 213 si erano riunite. Le tre rimaste sul secondo processo, 6042199, 6045619 e 6054139, toccano tutte il punto 343515. Il controllo local() lo richiede interno per prendere i vicini 1618539, 6045659 e 6045679. Le prime due celle sono anche nel [volume di controllo](../aftplans/face6west/vol6p/proposals.dat). Ripetizione unica con il collegamento completo, includendo il vicino di faccia anche quando si trova su un altro processo. 216 celle sul medesimo processo, zero violazioni. Restano identici i quattro tagli.

Nel volume più ampio 1.425 trasferimenti, massimo rispetto alla media 1,320, 2.802 celle all'uscita e 487 triangoli di parete. Un diedro fra normali resta oltre 90°. I quattro stati finali hanno gli stessi indicatori con i contatori spenti. Il contatore sent è disabilitato in questa modalità. La verifica del contatto resta attiva. I ritagli piccoli concentrano tutte le celle su un processo, condizione inadatta a stimare la scalabilità del caso intero.

R3. La [build 689248](prod1/build.log) si è fermata prima della compilazione per assenza di libdl-2.17.so sul nodo di calcolo. L'ambiente di configurazione su nodevg-a-1 contiene il file. Separati compilazione e lancio dei test nello [script](integrate.sge). Rimossi solo binari intermedi già utilizzati e rigenerabili, [14 file](retired1.sha256), 74.807.608 byte.

[Integrazione 689249](prod2/cad9_merge.o689249), su [sorgenti](prod2/pins.sha256) e [binari](prod2/runtime.sha256) verificati. `bash integrate.sge build` su nodevg-a-1 in 57,17 secondi e `qsub integrate.sge` con quattro slot. [14 casi seriali](prod2/serial.log), 845 asserzioni. La nuova prova con [due](prod2/mpi-2.log) e [quattro processi](prod2/mpi-4.log) controlla anche un proprietario diverso da zero, rank vuoti, un rifiuto di memoria, una regione conforme e una feature bloccata. Entrambe le prove esistenti di FocusBorders sono passate in ciascuna configurazione. Il test di split e riaggancio delle curve passa con 101 asserzioni e il controllo MPI con 10 su ciascun processo. [Geometria](prod2/backend.log) superata con 34 casi e 2.512 asserzioni. Nessuna di queste prove esegue un ciclo CFD.

## Contorno di simmetria fra due facce di parete

Controllo R4 prima delle modifiche, base 236e929919. [Prova di topologia](join1/check.log) con [sorgente](curve_probe.cpp) e [libreria](join1/check.sha256) in sola lettura. Le curve fisiche 51 e 52 delimitano la faccia 5. Convergono al vertice 48 con tangenti opposte nella parametrizzazione OCCT e sono comprese nel piano sui 65 campioni per curva. I due lati di parete 10 e 11 condividono la giunzione liscia 76 nel medesimo vertice. Il piano da solo non identifica il contorno.

Lettura adottata. CurveChains lavora su una coppia fissa di facce. Estenderne il risultato a tutte le facce limitrofe permetterebbe di associare tratti estranei. Per questo caso ResolveCADCurveInterval deve prima cercare i due supporti fisici del bordo di riferimento e la loro giunzione univoca. Usare l'indice ref_vertex_associations per gli estremi immutabili, mai quello dei nodi correnti. Un solo intervallo orientato, delimitato dagli estremi originali, deve restare identico dopo split e riavvio. La chiave di questo dominio deve essere distinta dai parametri singoli. Nessuna modifica ai binding scritti su disco.

ProjectCurveSplit e le sue chiamate da Place, Chord e BindNewPoint usano già la proiezione sui singoli segmenti con limiti. AddSeamSegment e VerifySeamSubdivision richiedono lo stesso dominio fra le generazioni. CADFeatureEndpointValid è comune alle tracce, all'orientazione, alla pubblicazione e al riaggancio. Ammettere sull'altra faccia solo un parametro interno al tratto originale, con controllo del piano e della reale curva incidente. Lasciare intatte le altre prove di orientazione, identità, interfaccia e copertura. Verifiche previste su corda reale, intervalli figli, inversione, punti fuori intervallo, riaggancio e controlli preesistenti. Il campionamento diagnostico non dimostra l'Hausdorff continuo.

La correzione è circoscritta a un bordo di riferimento i cui due supporti fisici delimitano una faccia comune. Il vertice condiviso deve essere trivalente. Il terzo spigolo deve unire attraverso una giunzione liscia esattamente le due facce di parete e le tangenti devono proseguire nel verso coerente. L'intervallo usa i parametri estremi del riferimento e il vertice di giunzione. Il binding persistente conserva curva e parametro nativi. La chiave temporanea per confrontare i figli usa l'identificativo immutabile dello spigolo della mesh, traslato oltre gli identificativi delle curve del modello.

R3. Dopo l'estrazione della scatola di prova in MakeSymmetryBox mancavano tre variabili locali nel vecchio test. La [prima compilazione](contour1/build.log) lo ha rilevato. Ripristinate le due differenze e il riferimento alla stessa autorità già costruita per il piano 8. [Compilazione](contour2/build.log) con i [due sorgenti](contour2/pins.sha256) applicati alla precedente integrazione. [37 asserzioni](contour2/contour.log) sul caso CAD9Contour con il [binario](contour2/runtime.sha256), inclusi verso invertito, suddivisione, scrittura, lettura, secondo split, parametro esterno e supporto sbagliato.

[689256](real1/projection.log) carica l'autorità originale completa, 85.104 triangoli. Dei 302 spigoli con vincolo affine ne risolve 261. Tutti e tre gli attraversamenti nuovi, 1441–1442, 1448–1449 e 1473–1474, sono ammessi. Sull'ultimo, dopo tre divisioni, il peggiore dei quattro punti medi dista 0,004375815 in. I 414,76 s su un processo comprendono il caricamento, la ricostruzione e la prova. Il conteggio dei 59 vertici fuori tolleranza sulla parete adattata deve ancora essere ripetuto. Riproduzione con [inspect.sge](inspect.sge) e [inspect.inc](inspect.inc).

## M6 con IGES a spessore finito

[689269](angle1/receipt.txt) su sei processi con [input](angle1/inputs.sha256) identici a [688973](../m6-688973.sha256) salvo il binario. Il solver ha rifiutato il risultato in 170 s di job, conservando il campo CFD. I 16.122 triangoli di parete nel checkpoint differiscono dai 15.833 precedenti. L'esito campionato resta 18 / 208 oltre soglia, massimo diretto 0,485246773 mm e massimo inverso campionato 0,196229564 mm con limite 0,1 mm. Mancano le prove continue per 16.103 triangoli e 867.199 celle CAD. Dei sei rank, il quarto ha ceduto sei celle al primo (indici 4 e 1). Nove rifiuti dell'interfaccia prescritta nel recupero del disco. Il primo obiettivo della riproduzione è separare questa causa da quella delle giunzioni. La prova su un proprietario conserva lo stato fissato di 688973.

[Scansione](pairing1/matching.log) dei 30 bordi IGES con [partners.cpp](partners.cpp), 64 campioni a metà intervallo per bordo, confronto con tutte le altre facce incluse le estremità. Le coppie candidate strette si distinguono fra contorni tangenti e spigoli fisici. Il bordo 29 corrisponde a due segmenti. Questi dati da soli non autorizzano alcuna nuova adiacenza. [Pulizia](retired2.sha256) di 68.109.618 byte nella sola cartella cad9. I tre file CFD iniziali hanno gli stessi hash di 688973. Restano il checkpoint volumetrico, gli input e i log.

[Integrazione 689270](contour2/cad9_merge.o689270) con [lo stesso binario](contour2/runtime.sha256) del test di contorno. Superati i 14 casi con 845 asserzioni di ricostruzione, le prove di migrazione con due e quattro processi, gli split su curva con 101 asserzioni, la prova su due processi con 10 asserzioni per processo e i 34 casi di geometria con 2.512 asserzioni. Questi esiti riguardano il codice coperto dai test. La bocciatura M6 rimane aperta.

## Diagonale di parete già presente nel volume

Controllo R4 su f268f28627. Il [lettore di prova](stage9.py) usa support_build.py, m6_fixture.hpp e m6_support.inc con i sorgenti correnti e mostra il motivo già calcolato da ValidatePrescribedInterface. [689307](m6stage1/selective/result.log) sullo stato fisso di 688973, 214.692 celle, 15.833 triangoli e 12 spigoli prioritari su un proprietario, riproduce 18 / 208 e due rifiuti per connessione faccia a faccia. Delle nove occorrenze distribuite di 689269 sono quindi riproducibili due configurazioni sul volume precedente. La corrispondenza uno a uno non è dimostrata.

La nuova pelle della cavità contiene quattro facce incidenti allo spigolo 68195–69578 oppure 68718–132846. La vecchia ne contiene due. Il [controllo indipendente](../m6plans/expanded/generate.log) chiude quelle stelle con due e una cella aggiuntiva. RecoverCADDisk estrae solo le stelle delle diagonali in ingresso e i primi vicini. La diagonalizzazione avviene troppo tardi per riconoscere una diagonale nuova che esiste già nel volume. CADWallDisk e CommitCADReconnection hanno un solo utilizzatore rilevante in RunCADMultiApexReconnection. La scelta dei rank rimane soggetta alla disponibilità locale di tutte le celle. La prova passa se sulla stella completa si recuperano le due zone, i cappucci e i vincoli restano fissi e un rifiuto lascia intatta la mesh. Nessuna modifica al validatore, ai file o alla configurazione.

Nel [test cilindrico](ring1/disk.log) i tetraedri intorno alla diagonale entrante passano da quattro a tre conservando tutte le facce esterne prescritte. Le due prove di rifiuto proteggono la partizione e il vincolo sulla diagonale. I 14 casi hanno superato 896 asserzioni. Sul [volume di 688973](m6stage1/ring/result.log), 689310 recupera due dischi, senza ricevere alcuna lista di tetraedri, facce da inserire o spigoli da privilegiare. Le query del lettore identificano i testimoni da contare. La costruzione selettiva usa solo le proposte del remesher.

| Misura sullo stesso volume | 689307 | 689310 |
|---|---:|---:|
| Celle | 214.692 | 214.687 |
| Triangoli di parete | 15.833 | 15.833 |
| Spigoli difettosi originali ancora presenti | 12 | 6 |
| Violazioni nei campioni M→S / S→M | 18 / 208 | 10 / 94 |
| Massimo M→S in mm | 0,485247 | 0,276092 |
| Massimo S→M campionato in mm | 0,196230 | 0,171011 |
| Triangoli e celle senza dimostrazione continua | 15.814 / 850.711 | 15.822 / 850.930 |

Il job esegue il caricamento con sei processi e la ricostruzione privata con un solo proprietario. Il ritorno 1 del driver è previsto dal lettore. Non è stato richiesto di accettare o esportare questa mesh. Per ripetere la prova mettere [stage9.py](stage9.py), [support_build.py](../support_build.py), m6_fixture.hpp, m6_support.inc, m6-angle-witness.csv e m6_support.sge nella directory padre di una directory di lavoro nuova. Usare il checkpoint e gli input di [688973](m6stage1/ring/inputs.sha256), compilare con `python3 -B ../stage9.py --m6-stage` e usare `qsub ../m6_support.sge` con il manifesto rigenerato per quel binario. Il controllo completo sul caso distribuito rimane necessario.

## Distanza tra curve libere IGES

Il file dichiara 0,001 mm di risoluzione. La [prima misura](interval1/matching.log) escludeva tutti i bordi polinomiali perché la prova assumeva al massimo il terzo grado. I bordi sono invece di quinto grado. [edge_bound.cpp](edge_bound.cpp) include le derivate seconde agli estremi di ciascuna porzione fra nodi e limita la distanza dalla corda tramite il massimo dei sei controlli di Bernstein della differenza. Per un intervallo accoppiato si sommano i due limiti alla massima distanza degli estremi corrispondenti. La ricerca di un parametro col metodo di Newton determina solo un punto di suddivisione interno. I due figli coprono integralmente entrambi gli intervalli. Le [nove coppie](interval2/matching.log) rientrano nella risoluzione con questa stima in doppia precisione. La misura riguarda le curve nello spazio, non prova una topologia comune né certifica l'intera distanza della parete. Restano da verificare la contiguità delle facce nella mesh di riferimento, i lati e i vincoli. [Pulizia](retired3.sha256) limitata ai binari rigenerabili e ai campi duplicati con hash identici.

[689311](angle2/outcome.log) estende la prova alla costruzione su sei processi. Due dischi recuperati su rank distinti, H9 superato su 16.112 facce con mediana 36 strati. Rifiuto all'audit, 10 / 94 e massimo 0,276092 mm come in 689310. [175 s di job](angle2/receipt.txt).

## Supporto locale fra facce IGES

Controllo R4 su cd9d497349. La lettura avviene in CADModel3D::Load, l'associazione in AssociateReference sia a freddo sia dopo il caricamento. FromPayload ricostruisce manualmente l'indice dell'autorità. Rebind copia l'intero oggetto. La geometria locale legge verso fluido e appartenenza tramite CADState, Entity e Tolerance. CADTriDefect serve anche il percorso mono-faccia e deve conservare il calcolo originale in assenza di supporti aggiuntivi. Il solo utilizzatore delle coppie sarà RecoverCADDisk, con i controlli finali di CommitCADReconnection e del successivo audit intatti. Nessuna modifica alle tabelle di adiacenza B-Rep, alle proiezioni usate per i vertici, ai marker, alle feature, al formato del payload o ai percorsi senza CAD.

Lettura adottata. Due bordi liberi vicini non bastano. Si richiedono corrispondenza univoca di entrambi gli estremi, limite su tutto l'intervallo in unità fisiche, lati opposti sul contorno, coerenza di normali e tangenti e un bordo nella geometria di origine su cui incidono entrambe le facce. L'autorità corrente deve confermare lo stesso corpo, foglio e marker, i versi e la tolleranza. Il controllo finale sulle celle non può venire sostituito dalle proiezioni. Verificare anche la mancata associazione di spigoli fisici e input non supportati, un caso di appartenenza errata, il recupero sul volume del 688973 e la persistenza sui sei processi. Il limite di 0,1 mm e i campioni inversi restano immutati.

[Prima compilazione e prove](sheet1/pairs.log) con [sorgenti](sheet1/pins.sha256) e [binari](sheet1/runtime.sha256). Oltre alla ricostruzione delle cavità, il test su M6 verifica tutti i collegamenti previsti in m e mm e l'invarianza della topologia aperta, 30 bordi fisici e zero seam condivisi nella B-Rep. Il cilindro copre un raccordo ammissibile e due controlli negativi, con collegamento assente e con orientazione invertita. 15 casi, 988 asserzioni. Il primo [lancio del lettore](m6stage2/selective/build.log) si è interrotto per una collisione nel nome Python source. La [correzione](stage_charts.py) separa il percorso del sorgente dal nome del punto di osservazione.

[689313](m6stage3/selective/result.log) sullo stesso volume salvato ha confermato le nove corrispondenze in entrambi i versi. Il controllo esamina i vincoli effettivi dopo il riaggancio delle associazioni. Sei dischi ricostruiti, due cambi ordinari e 14 split successivi, 214.718 tetraedri e 15.861 triangoli di parete. M→S campionata 0 violazioni, massimo 0,09965031 mm. S→M 5 violazioni, massimo 0,10022859 mm. Le regioni senza prova continua sono 15.860 e 860.808. Il massimo inverso coincide con il [controllo negativo indipendente](../m6bounds/control.log) sulla soluzione a sei dischi. La prova in produzione deve ancora mostrare dove resta il massimo. Le [copie dei campi di 689311](retired4.sha256) erano identiche a quelle di 689269, rimossi 48.957.946 byte compreso il binario di test intermedio.
La prova distribuita sullo stesso input di 689269 con le due stelle chiuse [689311](angle2/outcome.log) lascia 10 / 94 violazioni. Con le curve IGES verificate [689315](angle3/outcome.log) rileva 0 / 5 sulla costruzione distribuita in sei processi, rispettivamente 0,0978484 e 0,10022859 mm. H9 passa sulle 16.152 facce con 36 strati mediani. Il massimo inverso è identico al caso con un solo proprietario. Restano 16.151 e 877.019 regioni senza prova. Il codice di uscita 1 della [ricevuta](angle3/receipt.txt) conferma il rifiuto prima del trasferimento. I tre campi di partenza sono identici a quelli archiviati per 689269.
