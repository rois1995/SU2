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
