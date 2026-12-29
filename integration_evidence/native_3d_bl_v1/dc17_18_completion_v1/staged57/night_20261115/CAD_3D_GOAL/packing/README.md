# Triangolazione della parete con il costo di tutta la pila

R4 del 29 dicembre, 87cb62f03a. In [689969](../resample/README.md) la rimozione di un centro libero riduce le violazioni nelle pile cambiate da 14.843 a 2.787. I controlli della prima riga e del fronte da soli non vedono il picco di 2.115 celle in errore alla riga 25. Su [HLPW5](../recount/README.md) la lunghezza della diagonale di prisma spiega gran parte del difetto sulle due grandi superfici dell'ala. La suddivisione a metà tra due strati non è sostenibile per il solver. Occorre diminuire sia il costo volumetrico sia il numero di violazioni sulla stessa parete.

Letti CADWallDisk, CADCavityFill, i giunti e i vincoli delle tracce, FirstOrder e Advance, Growth, RowField, Constrain, Normals, NodalShape e MetricLength, i lettori della base e la ricostruzione indipendente di check_collar. La vecchia routine events di columns.py ordinava anche tra livelli. Usare l'ordine per livello di Advance, con il primo vincolo H9 e il tempo medio di ciascun passo successivo. Non introdurre una nuova soglia tangenziale. Usare la lunghezza P1 delle diagonali effettivamente richieste, con lo stesso contributo normale e al termine il vincolo di transizione.

Confronto privato sulle superfici dei checkpoint 689969 e 689905. Integrare la curvatura di 689955 sul secondo. Confrontare sulla medesima legge la parete originaria e un riassetto delle diagonali e dei dischi con eliminazione del centro. Vincolare le curve, gli angoli e il contorno, usare poligoni orientati semplici e controllare il distacco tra le triangolazioni sulla suddivisione comune. Confrontare nell'intera pila inversioni, perdita di quota, superamenti di q/J/L e massimi. Precedenza alla validità. Ridurre il numero di colonne dove è possibile conservare i vincoli. Non scalare h₀, non ridurre i passi richiesti e conservare i tensori attribuiti ai siti superstiti. Verificare nuovamente tutti gli strati dopo il ricalcolo dell'ordine e delle normali terminali, l'incidenza delle facce e la capacità necessaria al solver.

La distanza fra due triangolazioni non sostituisce nessuno dei due controlli di distanza dal CAD. Questa è una prova del piano di parete, prima dell'incastro con il volume. Non può essere usata per estrudere una mesh di produzione. Se la riduzione di memoria è insufficiente anche prima dei vincoli volumetrici, separare il problema dello spazio di lavoro di CFD dalla scelta dei siti. Se le modifiche locali generano errori sulle facce vicine, estendere la valutazione alla stella coinvolta prima di adottare il metodo. Nessuna modifica delle tolleranze o delle condizioni di accettazione.

## Memoria disponibile per HLPW5

Verifica R4 su 8a70f7cb69. Il controllo [689938](../goal_qualified1/storage.log) conta 3.432.155 punti e 23.861.824 spigoli distinti, compreso H8. In CGeometry::GetSparsePattern il caso FV di buildCSRPattern include ogni vicino. CSysMatrix::Initialize riserva i blocchi della diagonale, inferiori e superiori e i valori ILU. In CEulerSolver e CTurbSASolver si hanno rispettivamente 5 e 1 incognite. A precisione doppia, con riempimento nullo e senza repliche, per V punti ed E spigoli questo comporta 416 × (V + 2E) byte.

FGMRES_LinSolver in CSysSolve riserva V e Z fino a m+1 anche in caso di convergenza al primo prodotto. CSysVector::Initialize invoca aligned_alloc con inizializzazione a zero anche se il valore è nullo. Con m = 20 la capacità è di 1.680 byte per punto per il flusso e 336 per SA. Il numero di iterazioni effettive determina la parte usata. In 689905 l'unica iterazione CFD sulla griglia iniziale richiede 3 passi lineari di flusso e 2 di turbolenza. Nessuna ipotesi sulle iterazioni necessarie dopo il trasferimento.

CTetrahedron alloca anche quattro indici e quattro vicini a 64 bit. Registrare il valore di sizeof sul compilatore della prova e separare i contributi di geometria, matrici e spazio vettoriale. Sono stime di memoria allocata. Mancano celle fantasma, nodi, gradienti, strutture degli spigoli, dati CAD e metrica, comunicazione, donor e workspace del trasferimento. La misura di accettazione resta la somma dei picchi per processo, inclusa la transizione.

In RunAdaptationLoop la soluzione e la metrica sono complete prima di Remesh. Il percorso stazionario termina in errore se la sostituzione fallisce. Finora i due Jacobiani, le fattorizzazioni e le basi di Krylov del donatore rimangono in memoria fino a ReleaseMesh dopo il trasferimento. Il lettore CDistributedMemoryMeshReaderFVM e la nuova geometria coesistono anche con il contenitore CReaderSlices. Le quantità trasferite non includono il sistema lineare. La possibilità di rilasciare prima tale sistema va valutata separatamente dal volume necessario per avanzare una singola soluzione. Liberare il donatore da solo sarebbe insufficiente già su 689938. Restano invariati schema numerico, precisione, precondizionatore e criteri iterativi.

## Riproduzione

Preparare in cad9 una cartella nuova per [pack.sge](pack.sge), [work.py](work.py), [plan.inc](plan.inc), [build.py](build.py) e i due elenchi di impronte. Riunire nella stessa cartella atlas.py di constraints, build_h8.py di goal_fresh1, check_collar.py, stars.py e volume.py di goal_push1, coordinate.inc di resample, columns.py e storage.py della cartella superiore. Il lanciatore verifica [i sorgenti](pin.sha256) e [gli ingressi](bases.sha256) compresa la build 689978. Controlla prima un disco piano con centro libero, vincolato e fuori tolleranza. I due casi successivi usano i punti effettivi delle pareti certificate e la legge locale. L'area è espressa in mm² per M6 e in in² per HLPW5.

## 689991, tempo SGE 266 s e uscita 0 della prova privata

La [verifica del disco](../goal_pack1/example/check.log) supera i tre controlli. Risultati [M6](../goal_pack1/m6/check.log) e [HLPW5](../goal_pack1/hlp/check.log) con la normale dell'interfaccia ricalcolata e i tappi H9. Le righe di analisi usano l'intero piano discreto senza arresti da movimento del volume. Per questo la previsione iniziale M6 ha 82 tetraedri in più della costruzione effettiva 689969. Per HLPW5 è già compresa la nuova legge di curvatura. Le eventuali inversioni sono errori del piano analitico libero. Non sono state introdotte in un volume esistente.

| Parete | Triangoli | Passi | Celle di strato | Non positive | Difetti q o J | Difetti L su celle positive | Totale fuori soglia | Prima riga | L massimo |
|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|
| M6 iniziale | 20420 | 351046 | 2083046 | 0 | 9861 | 17122 | 25560 | 702 | 8,233 |
| M6 modificata | 18502 | 317747 | 1883330 | 0 | 5167 | 14028 | 18335 | 428 | 8,287 |
| HLPW5 iniziale | 168649 | 2866522 | 17158854 | 433 | 269333 | 2930043 | 3146871 | 84453 | 23,204 |
| HLPW5 modificata | 146389 | 2480769 | 14843871 | 315 | 115089 | 2340489 | 2407514 | 64386 | 23,581 |

La riga nonpositive di ciascun log somma due letture delle stesse celle, con e senza metrica di interfaccia. Ogni inversione conta una volta nella tabella e compare anche fra i difetti di forma. La verifica indipendente conferma i conteggi di segno del programma C++. Il giudizio finale sulle due proposte è **qualità fallita**, anche sulle colonne M6 tutte positive. Nel piano HLPW5 la prima non positiva ha indice 4974905 prima e 4598541 dopo. Il numero di tappi nella prima fila resta 1 per M6 e scende da 5 a 2 per HLPW5. Ridefinire l'ordine della prima fila dopo avere cambiato le stelle e includere i tappi comporta piccoli scarti rispetto alle stime usate per ordinare le proposte. I vincoli relativi alle nuove adiacenze sono verificati dopo l'operazione.

Questa triangolazione sperimentale fissa prudentemente anche le associazioni iniziali con dimensione diversa da due. In produzione vale StateSurfaceGeometry::Dimension, che comprende MobilityDimension e riconosce le associazioni originali libere di muoversi sulla superficie. I gruppi di pannelli del preventivo derivano dal supporto in final-faces.csv per M6 e dalla specifica BL in prebl.csv per HLPW5. La seconda può comprendere più facce dello STEP. Una proposta richiede ancora l'autorizzazione del supporto effettivo, i controlli di cavità e la certificazione bidirezionale.

### Vincoli di memoria

Il costo del solo grafo alla dimensione della base originale più le colonne cambia secondo la tabella. Sono stime prima di H8. Un tetraedro standard su questa piattaforma richiede almeno 168 byte inclusi oggetto, indici, vicini e puntatore. Il solo volume HLPW5 modificato avrebbe 2.652.241 + 14.843.871 tetraedri prima di altri interventi di superficie o volume.

| Caso | Vertici | Spigoli | Matrici e ILU MiB | Capacità FGMRES flusso MiB | Somma parziale MiB |
|---|---:|---:|---:|---:|---:|
| M6 | 393498 | 2721271 | 2315,32 | 630,45 | 2945,78 |
| M6 modificata | 360199 | 2488256 | 2117,23 | 577,10 | 2694,33 |
| HLPW5 | 3342188 | 23257248 | 19779,57 | 5354,76 | 25134,33 |
| HLPW5 modificata | 2956435 | 20556521 | 17483,62 | 4736,72 | 22220,34 |

I 385.753 passi eliminati sulla parete HLPW5 non bastano a rendere praticabile il flusso implicito entro 19.073 MiB. Anche eliminando la sola capacità FGMRES rimarrebbero 1.589,38 MiB per tutte le altre strutture, contro almeno 2.803 MiB di soli tetraedri. Nella stima ideale per una parete piana a quota uniforme e triangoli equilateri il lato tangenziale massimo ammesso dalla diagonale vale √(1,8²−1). L'integrale d'area in metrica su faccia media dà circa 60.138 triangoli e 1.017.799 incrementi su HLPW5. Questa è una scala di riferimento. Include ipotesi irrealizzabili sulle pieghe e ignora la risoluzione di curvatura, la variazione della quota e la conformità fra i pannelli.

### Primo peggioramento e vertici che lo causano

[check_span.py](check_span.py) legge dai due archivi firmati di 689991 plan.dat, facets, wall, layers, quality e check.log. Ricostruisce i punti, l'ordine dei passi e la metrica sullo spigolo più lungo di ogni piano, con verifica numerica contro il massimo indipendente. R3, nel [primo tentativo](../goal_pack1/m6/order-failure.log) l'indice della parete era erroneamente ritenuto ordinato per identificatore globale. La lettura corretta controlla unicità e corrispondenza delle terne di vertici tramite una permutazione esplicita. Ha richiesto 0,59 s e 4,36 s su un solo core.

* [M6](../goal_pack1/m6/span.log). Sullo stesso lato 4502–4501 al passo 27 la lunghezza metrica alla parete è 0,891. Sale a 1,212 al fronte spostato, 4,496 con il solo campo di riga e 8,233 con la transizione. Aggiornare le normali dopo lo scambio di diagonali nelle stelle adiacenti porta a 8,287 senza cambiare la faccia 4502–1000001060–4501. Le colonne arrivano alle righe 19, 24 e 27 con h₀ dell'ordine di 8 µm.
* [HLPW5](../goal_pack1/hlp/span.log). Il vertice comune ai due massimi è 279792 sul raccordo, in X 1202,495 in. La colonna termina al passo 6 accanto a una colonna che raggiunge il passo 20. Il massimo sulla faccia originale 5641–279792–7223 passa da 1,128 alla parete a 1,676 sul lato spostato, 5,806 nella riga e 23,204 con il fronte. Dopo il riassetto il caso peggiore cambia lato. Sul lato 279792–270090 il contributo di riga porta a 5,418 e con la transizione a 22,484 con le vecchie normali e 23,581 con quelle ricalcolate.

La ragione per cui il controllo locale consente il peggioramento è che il prezzo della proposta conserva il termine di interfaccia precedente e riguarda le sole facce cambiate. Inoltre il massimo locale combina il difetto di forma e quello di lunghezza. Occorre controllare separatamente tutte le celle delle stelle che cambiano normale. Il problema principale resta la divergenza degli spessori raggiunti, già presente nel piano originale.

## Perché due colonne vicine terminano a livelli diversi

[limit.py](limit.py) legge la cartella di ciascun piano 689991 e il rispettivo span.log. Usa la stessa scelta delle creste di BuildBLWallFrame. L'attesa della prenotazione locale è stata annullata prima dell'esecuzione dopo oltre 77 minuti. Lettura dei medesimi dati firmati con un thread su CFDHub.

- [M6](../goal_pack1/m6/cause.log), 0,48 s. Il minimo di 1,311518 mm al vertice 4502 deriva dal limite per la transizione isotropa di 7,5 volte il lato di 0,174869 mm verso 1000002022. All'altro estremo 4501 la pendenza trasmessa da 1000001060 determina 5,133711 mm. Sono entrambi vertici di cresta convessa.
- [HLPW5](../goal_pack1/hlp/cause.log), 1,97 s. Classificazione coincidente su tutti gli 84.545 siti, 3.109 spigoli netti dei quali 794 concavi. Per 5641 e 270090 agisce la pendenza. A 279792 il solo angolo fluido di 77,125° darebbe 0,039385 in e non spiega il limite osservato. [facing.py](facing.py) riusa closest di gap_regions.py e verifica anche la parete opposta, escluse le stelle incidenti. Il [pannello 76068](../goal_pack1/hlp/facing.log) tra i vertici 41498, 280926, 282816 ha prodotto scalare −0,222684 con la direzione uscente, distanza 0,0774921 in e limite 0,325 volte la distanza, esattamente 0,02518492724077 in. La parete in corrispondenza del raccordo ala–fusoliera è a 1,9683 mm. Il limite è 0,6397 mm. La riduzione a sei passi è una conseguenza della protezione del raccordo, indipendente dalla correzione della giunzione STEP 6–17.

Le due cause fisiche sono diverse. Una riduzione uniforme della richiesta T o la soppressione del controllo di contatto altererebbe il problema.

[Impronte](../goal_pack1/limits.sha256). Per ripetere sul cluster, riunire i due script, check_span.py e gap_regions.py nella medesima cartella. Il primo argomento è il percorso assoluto di goal_pack1/m6 o goal_pack1/hlp, il secondo è il rispettivo span.log. Eseguire facing.py soltanto nel secondo caso.
