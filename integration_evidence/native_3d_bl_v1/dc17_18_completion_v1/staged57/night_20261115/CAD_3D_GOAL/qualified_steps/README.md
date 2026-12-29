# Certificato e crescita sulla base salvata

29 dicembre, a9ceaf90aa. L'assemblaggio riparte dal [lettore di 689929](../trace_layers/build.py) e da 689905, con la sola modifica del [certificatore](../enclosure/local.patch) al codice di produzione. Sono gli stessi 23 percorsi. La firma del file di copertura originale è verificata prima della sostituzione. La riassociazione distribuita del lettore indipendente è quella di 689929 e richiede su ogni processo gli stessi digest e conteggi. Lo studio di 689905 si interrompe intenzionalmente nella sezione preliminare di NativeRemeshRun.inc che usa la superficie aggregata. Il controllo finale del solver usa CollectCADWall dopo l'aggiornamento degli strati e resta obbligatorio.

Il [montaggio](certificate.py) estrae direttamente il blocco di verifica pre-BL da NativeRemeshRun.inc, usa il riferimento della base appena letta e richiede la tabella delle tolleranze. Prima della misura, confronta byte per byte il CSV ricostruito con quello salvato, inclusi ID, posizioni, orientamento, ordine, specifica e tolleranze. Richiede anche gli stessi contatori iniziali dei due versi e della profondità. Richiede poi 27/27 supporti, 865.253 tessere, nessuna violazione, nessun residuo e verdetto positivo dall'API OCCT completa. Altrimenti la crescita non può iniziare. Il test indipendente delle altezze e il confronto con le tre tabelle di 689929 restano attivi. Conservare il numero di righe realizzate, h₀, progressione, arresti, H9, tet interni e metriche, i volumi esterni prima e dopo H8, tempi cumulativi e picchi. Il codice della prova indicizza i tetraedri e rende esplicita la prima fila. Non misura il picco di un ciclo CFD completo. Il bilancio di memoria deve riguardare anche scambio, nuova geometria, sistemi lineari e trasferimento.

Riproduzione su CFDHub in una cartella vuota accanto a goal_traceends2. Copiare gli ingressi elencati in pin.sha256 dal lettore 689929 con i file di questa cartella e candidate.inc di 689932. Verificare le firme prima di step.sge. I sorgenti C++ e i dati ottenuti sono congelati durante il job.

Dopo 689933 si salva anche lo [stato di un rifiuto](rejected.inc) se la crescita non può avanzare. Il salvataggio prima della disattivazione delle colonne comprende indici globali, punti locali, vincoli e normali, celle, soglie, diagonale elastica, spostamenti e stato del fronte. Non interviene nella scelta delle mosse.

## 689938, certificato completo sulla base del solver

[Registro](../goal_qualified1/run.log). Il controllo riapre la base da 2.652.241 tetraedri e lo STEP di 689905 sui sei proprietari. Coincidono le 168.649 righe della parete con le relative tolleranze, gli 84.545 vertici e gli indici. Ognuno dei sei lettori verifica quattro intervalli validi, rifiuta quattro alterazioni, riconosce due incidenze e rifiuta due attribuzioni di carta. Il rapporto delle distanze con la tolleranza va calcolato sul singolo marker.

| Campo | Valore sulla base ripristinata |
|---|---:|
| Massimo puntuale mesh verso STEP, in | 0,0487276554 |
| Massimo campionato STEP verso mesh, in | 0,0482767214 |
| Facce coperte | 27 su 27 |
| Triangoli e celle ancora da dimostrare dopo il primo controllo | 168.134 e 5.551.162 |
| Tessere della dimostrazione continua | 865.253 |
| Eccedenze, entrambi i versi | 0 e 0 |
| Elementi privi di dimostrazione, entrambi i versi | 0 e 0 |
| Eccezioni, proiezioni fallite e profondità esaurite residue | 0, 0 e 0 |

Il campo storico s2m_max di 0,0981894703 in somma il massimo campionato alla deflessione globale di 0,0499127489 in. Questa maggiorazione grezza non quantifica un distacco locale. La verifica continua usa i limiti per marker sulle superfici trimmate e sul volume di approssimazione di ogni pannello. Resta obbligatoria sul prodotto finale. La chiusura dei 13 pannelli residui del nuovo controllo è distinta dal recupero dei [13 punti di 689651](../junction/README.md), già risolti dalla nuova triangolazione. Nessuna deduzione sui carichi aerodinamici.

### Crescita e transizione, prova privata

Quota prescritta e campioni costanti equivalenti danno piani identici. Crescita con i 41.594 campioni locali, 84.545 colonne e 37 righe massime. Distribuzione delle righe 1, 30, 35, 36 e 37 ai percentili 0, 10, 50, 90 e 100. La frazione di spessore raggiunto ha minimo 0,03628, decimo percentile 0,95882 e mediana 1. Le colonne sono 79.428 concluse per spessore, 5.013 per vincoli di validità e 104 per collisione. H9 passa su 168.649 facce con rapporto misurato da 0,914634146 a 1,079996317. Restano da esaminare le interruzioni locali, inclusi i margini di copertura nelle zone a forte diedro.

| Esterno | Celle | q o J | L | Almeno una |
|---|---:|---:|---:|---:|
| Prima di H8 | 2.652.241 | 82.115 | 653.105 | 659.369 |
| Dopo H8 | 3.257.622 | 357.714 | 233.055 | 446.139 |

Lo [stato delle esecuzioni](../goal_qualified1/stack.txt) rilevato una volta alle 19:10:29 sul nodo assegnato mostra il rank 4 nella ricerca di una mossa. I rank 0 e 5 sono nella riduzione che conta le celle. La sola osservazione dello stack identifica la fase attiva e non stima la ripartizione fra le sue funzioni. I 115.893 movimenti del rank 4 e i 117.375 del rank 5 sono oltre 12 volte i 9.548 del rank 0.

[Stima di memoria](../goal_qualified1/storage.log). Sulla base a sei proprietari il piano di massima estensione del campo locale prevede 19.758,84 MiB per le due matrici e le due ILU. Il grafo prodotto dopo H8 ha 3.432.155 punti e 23.861.824 spigoli con cinque suddivisioni aggiuntive della prima riga. Servirebbero 20.294,97 MiB per le matrici e altri 5.498,91 MiB alla capacità prevista per i vettori FGMRES del flusso. Mancano ancora copie, repliche di bordo, griglia, stato e altro spazio del solver. Questo esclude una prosecuzione diretta sul grafo prodotto con la rappresentazione corrente. Nessuna modifica della configurazione e nessun tentativo di CFD su una mesh inaccettabile.

## Esito e perimetro del checkpoint

[689938](../goal_qualified1/account.log) terminato con uscita 2 dopo 2.849 s. Le firme del [pacchetto CAD](candidate.sha256) corrispondono ai 23 file verificati con 689902 e 689905, salvo il certificatore selettivo verificato in 689936 e 689938. La superficie ricaricata, i piani e le tabelle di origine e dei triangoli coincidono byte per byte con le prove precedenti. Il checkpoint include solo le modifiche produttive al CAD e i relativi test. Restano da verificare la ricompilazione integrata, i controlli condivisi e i due cicli.

R5, crescita privata respinta. [Controllo esterno](../goal_qualified1/compare.log) completato. [Controllo interno](../goal_qualified1/verify.log) su 17.068.353 tetraedri. Il conteggio C++ è 3.131.820, la ricostruzione indipendente dà 3.131.817. Prima divergenza nell'elenco degli scarti al tetraedro 5.560.232, pannello 136.770, strato 1. Conservati input e output firmati per R3. In entrambi i calcoli ci sono già errori dalla prima riga. Nessun trasferimento.
