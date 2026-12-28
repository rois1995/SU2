# Continuità del secondo adattamento

## Verifica delle sorgenti e criteri prima di intervenire

Il controllo [688951](../m6-replay.log) usa l'esatta metrica calcolata prima del secondo evento, senza un'altra iterazione CFD. A parità di soluzione e di coordinate, il primo processo riceveva 3.507 facce da disco contro 4.204 in memoria. I casi [689047 e 689048](../README.md#isolated-step-control-at-one-rank) riproducono il problema delle identità su un dominio piccolo, con differenze anche in seriale nei dati della soluzione. La proprietà MPI è una causa controllabile della differenza. Restano da verificare la numerazione, il campo proiettato e gli effetti dell'ordine di elaborazione.

- `RunLocalBL` memorizza la mappa locale per cella dopo il pre-BL. Al secondo evento `LoadBLFreeBase` la copia integralmente. A parità di input sullo stesso insieme di processi l'assegnazione deve dunque sopravvivere.
- `CSinglezoneDriver` chiama `WriteCachedBLFreeBase`. In `CNativeLocalBL3D.cpp` la scrittura raduna le celle e le ordina per ID. SU2BLBAS v1 non registra il proprietario. `ReadBLFreeBase` assegna sempre la partizione Morton pesata, prima della proiezione della metrica e dell'adattamento superficiale. Serve anche a caricare i checkpoint diagnostici `SU2_NATIVE_PREBL_LOAD`.
- `BoundaryParameterState::FromPayload` ripristina le coordinate e la mappa CAD del payload. `AttachCADToExistingReference` ricostruisce le coppie di curve. `ProjectMetricOntoBLFreeBase` riceve la soluzione, la partizione della base, la metrica e i dati di parete. Un controllo della sola connettività non dimostra l'identità di questi campi.
- La firma pubblica in `CNativeLocalBL3D.hpp` richiede la possibilità di riavviare con un altro numero di processi. La versione successiva userà il conteggio dei processi nel campo riservato dell'intestazione e un indice per cella negli ultimi quattro byte già riservati. Record di 80 byte e intestazione di 48 byte come prima. Lettura v1 e cambio di numero di rank con la stessa regola Morton di v1. Una base con proprietari non validi deve fallire la verifica. Un file legacy assente mantiene il percorso di estrazione dal volume. I produttori e i lettori di `.native_ref` rimangono separati.
- Verificare il lettore C++ e quello delle prove `stars.py` usato da `supports.py`, `m6_check.py` e `mixed_restart.py`. I test BL-6 useranno la partizione originale come riferimento, incluso ogni ID locale. Controllare anche il caso con conteggio differente, una base v1 e un proprietario invalido. I confronti byte per byte e le verifiche di geometria e qualità restano indipendenti.
## Primo controllo a quattro processi e causa del blocco

Il job 689355 ha superato la prova BL-6 su uno e due rank. Sul quarto processo la prima differenza è `stripped.valid=false` alla riga 1269. È l'ultimo controllo, eseguito sulla mesh del primo evento `working_e1`, dopo il controllo della nuova base e dopo H9 dell'evento 2. Usa la procedura originale per il caso senza file. Il test non tocca la base riletta in questa procedura.

Lettura R4 e diagnosi R5. Il cubo del test ha tre colonne. La formula `(i * world.size) / n` assegna i blocchi di volume a 0, 1 e 2. Il rank 3 parte senza celle. In `StripBLFromVolume` i conteggi di celle rimosse e di celle invertite sono collettivi. Il motivo di errore “removed all cells” viene invece deciso da `staged.empty()` sul singolo processo. Il rank 3 esce mentre gli altri entrano in `Directory::Build`. Il chiamante di produzione in `NativeRemeshRun.inc` fa proiezione collettiva solo in caso di successo e avrebbe la stessa divergenza. L'errore esiste anche sul sorgente precedente, senza il lettore v2. Non riguarda una scelta delle soglie né una variazione del caso di prova.

La correzione di collegamento MPI riguarda il controllo del volume complessivo. Tutti i processi devono rifiutare insieme se il volume è del tutto vuoto o ha una qualsiasi cella invertita. La transazione rimane privata prima della decisione e il controllo distribuito finale della topologia rimane obbligatorio. Un rank che non possiede alcuna cella continua a partecipare. Ripetere una sola volta la prova fallita dopo la correzione.

## Lettura e proprietà delle celle per il secondo evento

[689355](base1/cad9_merge.o689355) ha restituito codice 1 in 223 s. Il comando [a quattro rank](base1/bl-4.log) ha restituito 124. La [modifica in prova](base1/failed.patch) si applica su b83f6c6711. Dopo l'arresto ho collegato la verifica di volume residuo alla riduzione collettiva di `World`.

[689357](base2/cad9_merge.o689357), [sorgenti](base2/pins.sha256) e [binari](base2/runtime.sha256). Ripetizione conclusa in 242 s con codice 0. BL-6 supera 54 asserzioni in [seriale](base2/bl-1.log), 54 e 50 su [due processi](base2/bl-2.log), 54 e tre volte 50 su [quattro processi](base2/bl-4.log). L'ultimo processo parte senza tetraedri. Sono passati anche i casi CAD, trasferimento di proprietà e curve, compresi i [34 casi del backend](base2/backend.log). Il [lettore delle prove](base2/check-v1.log) ha riconosciuto i file v1 di entrambe le adattazioni di 689339 dopo la verifica delle impronte, con 215.411 e 459.164 celle in ordine di ID. L'analisi dei file del secondo adattamento resta distinta da queste prove.

## Confronto STEP a due rank

[689363](mixbase1/cad8_disk.o689363) su 46bdedd6c9, 31 s su CFDHub, processo terminato con codice 1 per la verifica di identità complessiva. In ingresso al secondo evento l'errore dei campi conservativi e del tensore è esattamente nullo. La [prima differenza](mixbase1/compare.log) è di 74 coordinate, tutte da `-0x0.0000000000001p-1022` a zero, 8 in x e 66 in z. La mesh SU2 letta dal processo isolato coincide esattamente con l'applicazione della regola del writer alle coordinate in memoria. Sull'uscita del secondo evento, entrambi i percorsi danno 445 punti, 1.648 celle, 62 facce H9 e massimi di 4 strati. L'identità dei file della mesh, della base e di `.native_ref` è passata da 0/3 in 689048 a 3/3. La soluzione binaria differisce dal byte 936. Su 175 valori diversi di densità lo scarto massimo è 1,55e-15, su 161 di energia è 3,49e-10. Il confronto esatto rimane fallito.

Il difetto di ingresso è precedente alla v2. La modifica 558a090a5603 di BL-5d applica lo stesso azzeramento per Pointwise in `CSU2MeshFileWriter`, nella chiave dei parametri e nella verifica in importazione. `ReaderSlices` consegna al solver i valori precedenti all'azzeramento. `CNativeLocalBL3D::Add` applica la regola alle sole somme, quindi le coordinate conservate e quelle costruite da altri operatori possono ancora differire sul disco. Questo spiega i 74 valori di ingresso. Prima di attribuirgli anche la differenza del trasferimento occorre isolare l'effetto con la sola variante di lettura. Non si può attribuire la differenza di un campo all'errore minuscolo nelle coordinate senza la prova a parità delle altre condizioni.

[689373](xyz1/cad8_disk.o689373) a due processi. La [prova privata](replay_xyz.py) ricarica gli stessi identici file di 689363 dopo verifica degli hash e ripristina le sole 74 coordinate originarie nel proprio input ASCII. Lo stato iniziale da disco risulta esatto. I quattro file dell'evento finale, compresa la soluzione CFD, coincidono byte per byte con quelli della prova continua. Il [confronto delle basi](mixbase1/rounding.log) non trova alcuno di questi scarti nei tetraedri prima dell'estrusione in nessuno dei due eventi. Lo scarto compare in entrambi gli stati dopo l'estrusione. Il caso ordinario rimane aperto fino alla ripetizione senza modifica privata dei dati.

## M6 IGES con proprietà persistenti

[689364](angle6/receipt.txt) in 1.524 s. [Verifica su tutti i file](angle6/checked.log). Sono positivi tutti i 2.189.553 e 2.470.316 tetraedri. Le due superfici soddisfano la prova bidirezionale con 237.639 e 237.634 tessere e tutti i controlli H9. Le fasi native durano 136,953 e 168,233 s con coperture minime di 99,84% e 99,85%. Somma dei picchi osservati 15.373,87 MiB. Le due triplette di mesh, riferimento e soluzione sono [identiche byte per byte](angle6/versus-v1.log) a 689339. Le due basi cambiano solo nei campi già riservati in v1. Il confronto della base storica è separato dall'identità integrale richiesta al riavvio con v2.

R3. La [prima lettura](angle6/check.log) trova 11 delle 12 righe finali di temporizzazione a inizio riga. Al rigo 3093 dello stesso log il riepilogo completo del processo 3 è inserito in `NATIVE3D_DETAIL` dopo `wall_joint_move`. Come in `mixed_restart.py` separo il prefisso esplicito di quel riepilogo, mantenendo i controlli sul numero di record, sui sei diversi rank, sulla copertura e su `fixedstorage=4120`. La verifica successiva usa gli stessi input e output, senza ripetere la simulazione.

## Verifica delle sorgenti per l'identità delle coordinate

La proposta BL-5d esplicita l'azzeramento dei valori inferiori a 1e-300 in modulo per la compatibilità con Pointwise. La mancata applicazione sul refresh costituisce l'unica incoerenza rilevata in questo passaggio. `MappedFacetReference::CurvedBounds` arrotonda verso l'esterno con `nextafter`. `Realize` usa il limite inferiore e `ProjectIntersection` conserva la posizione se è già ammissibile. Quindi un punto esattamente sul piano può essere restituito con la più piccola coordinata negativa. Con `BindNewPoint` il refresh può reintrodurre questi valori anche dopo l'azzeramento durante la crescita degli strati.

La correzione condivide la rappresentazione BL già applicata da `Add` e `StripBLFromVolume` con i punti del bordo prima di costruire `BoundaryParameterState` e di assegnare le posizioni ai tetraedri. Ogni tetraedro modificato deve conservare orientazione strettamente positiva. Un errore entra nella stessa decisione collettiva del refresh, prima dell'accettazione. Restano invariati writer, import, controllo delle entità, associazioni e tolleranze. Eseguire i controlli dell'operatore a uno, due e quattro rank e il caso STEP ordinario a due processi. Per quest'ultimo esigere zero differenze su coordinate, campi, metrica e quattro file del secondo adattamento.

## Secondo evento M6 IGES in un processo nuovo

[689375](angle6/replay/account.log) terminato con esito zero in 873 s. Il [driver della prova](../replay_m6.py) usa gli oggetti release del solver, entra in un nuovo processo con i file del primo evento e ricarica il tensore e Y+ dal VTU per evitare un'iterazione aggiuntiva. Non cambia la proiezione, il remesher, la logica di trasferimento o il ciclo successivo. Il driver è specifico del test. I dati sono [identificati per hash](angle6/replay/inputs.sha256). I 381.068 punti hanno coordinate e sei campi iniziali identici. Y+ massimo pari a 1,55512. Le 20.990 facce di ingresso sono ripartite allo stesso modo, 4017, 3043, 3046, 4700, 2514, 3670. Il [controllo](angle6/replay/check.log) confronta anche le associazioni sui 13.007 vertici di bordo.

| Misura | Memoria 689364 | Disco 689375 |
|---|---:|---:|
| Proiezioni P1 / di riserva | 39.884 / 0 | 39.884 / 0 |
| H8 suddivisioni / collassi | 34.089 / 18.242 | 34.089 / 18.242 |
| H9 facce superate | 19.651 | 19.651 |
| Tessere della prova CAD | 237.634 | 237.634 |
| Volume minimo | 7,5182e-16 | 7,5182e-16 |
| Secondo adattamento in secondi | 168,233 | 195,897 |

Dopo 500 iterazioni sul secondo adattamento i quattro file sono identici senza mascherare alcun byte. Anche il VTU coincide. Restano aperti qualità, progressione, verifica della configurazione ad angolo originario e HLPW5.

La [deduplicazione su CFDHub](dedup9.log) ha sostituito copie identiche per 1.438.184.115 byte con collegamenti relativi **dopo** la verifica diretta e il confronto tra i due eventi. Le impronte di tutti i file di uscita di 689339, 689364 e 689375 sono state controllate di nuovo. Conservati entrambi i formati di base. [Ulteriori 100.010.090 byte](retired9.sha256) di binari riproducibili e uscite del ciclo iniziale sono stati rimossi solo nella cartella di studio.

## Caso STEP senza intervento privato

Lo stesso formato BL-5d viene usato in `CanonicalBLPoint` per crescita, strip e bordo della mesh estrusa. Dopo una modifica, il solver verifica l'orientazione di ogni tetraedro interessato. I 15 casi CAD su `ident1` passano [1.060 asserzioni](ident1/pairs.log). I test di integrazione usano [il driver originale](../mixed_restart.py).

| Job | Processo | Punti e tetraedri E2 | Scarti in ingresso su coordinate / campi / tensore | File E2 identici |
|---|---|---|---|---|
| [689384](mixserial1/cad8_disk.o689384) | 1 | 446 / 1.648 | 0 / 0 / 0 | 4 / 4 |
| [689380](mixident1/cad8_disk.o689380) | 2 | 445 / 1.648 | 0 / 0 / 0 | 4 / 4 |

La mesh, il riferimento CAD, la base senza strati e la soluzione finale sono identici fra memoria e disco **a parità del numero di processi**. Le durate native del secondo evento sono 0,943 e 1,036 s su un processo, 6,308 e 6,350 s su due processi, rispettivamente in memoria e da disco. Questo caso è il controllo del formato di restart e delle entità miste. Il caso HLPW5 resta aperto.

### Risultato distinto della suite di strato limite

[689381](ident1/cad9_merge.o689381). Tutti i 12 casi passano in seriale e a due rank. A quattro rank fallisce solo il caso Mode S di scambio della diagonale, con `163.6114733307 < 148.6114733307` falso alla riga 1392. Il [controllo 689383](swap4ctl/control.log) sul binario precedente riproduce lo stesso errore su tutti e quattro i rank alla riga 1385. Il controllo 689382 si è fermato prima dell'esecuzione per l'assenza del file degli hash. Per 689383 ho verificato le quattro copie archiviate in base2 e l'eseguibile originale.

Diagnosi. Il test richiede che il vertice spostato a i=2 rimanga all'interno di un singolo rank. La formula `(i*size)/6` distingue le colonne 1 e 2 a quattro rank. `MarkBorderSurface` protegge il vertice comune e il test locale non esegue un passaggio di trasferimento della proprietà. Nessuna chiamata alla nuova normalizzazione in questo test. Il caso originario resta fallito con entrambi i binari. I casi BL-6 e arresto con rollback al secondo strato non presentano fallimenti nemmeno a quattro rank.

## ONERA M6 NativeMapped senza IGES

[689390](mapped1/account.log), sei processi con il codice ripristinato dopo 398fe6bb54 e gli [input](mapped1/inputs.sha256) del [caso storico 688918](../m6-inputs.sha256). [Verifica completa del run continuo](mapped1/check.log) su 20, 500 e 500 iterazioni. I due trasferimenti richiedono 46,235 e 75,583 s, con zero stati non ammissibili. H9 superato su 14.329 e 19.531 facce con massimo 39 strati. I volumi minimi sono 4,229e-16 e 1,597e-15. Prima soluzione adattata su 345.071 punti e 1.970.866 celle, seconda su 431.169 punti e 2.479.376 celle. Errore nullo sulle coordinate, densità ed energia interna positive.

[Confronto con 688918](mapped1/vs-688918.log). I sei file di mesh, riferimento e soluzione hanno gli stessi digest. Le due basi senza strati incorporano il numero di rank e la proprietà per cella. [La lettura in memoria](compare_base.py) verifica gli hash attuali, controlla il dominio dei proprietari, ripristina i campi di versione e riporta il padding a zero in una copia. Si ottengono [i due hash precedenti](mapped1/restored.log) sull'intero contenuto. Questa verifica è distinta dalla prova del secondo adattamento isolato.

[689395](mapped1/replay/account.log) ha eseguito il secondo adattamento in un processo MPI nuovo a sei rank. [Il confronto con 689390](mapped1/replay/check.log) trova identici i sei campi e le coordinate sui 345.071 punti in ingresso, le 12.915 associazioni al bordo e le operazioni H8. H9 superato su 19.531 facce con un massimo di 39 strati. Sui 2.479.376 tetraedri il volume minimo è 1,59747e-15. Identici i byte di mesh, riferimento, base senza strati e soluzione dopo 500 iterazioni. Il driver di verifica ripristina anche Y+ dai dati del primo evento. La sola coppia mesh e soluzione non contiene questi dati.
