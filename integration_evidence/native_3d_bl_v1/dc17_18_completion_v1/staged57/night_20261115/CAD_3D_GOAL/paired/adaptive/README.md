# Due eventi con fronte adattivo, candidata edd95ec9fd

La capacità da provare è il raccordo completo nel solver con trasferimento, rigenerazione su base senza strato e ripresa del secondo evento. Le prove precedenti su base fredda non sono intercambiabili con la traiettoria del solver. Usare ingresso e configurazione del [ciclo precedente](../../twin/README.md) e confrontare il ciclo con la sua ripresa, eseguita con lo stesso binario. Il vincolo di 5.400 s resta per ciascun evento. Richiesti 6 slot da 48 GiB su CFDHub per includere lo stato CFD e il trasferimento. La somma dei picchi delle sei esecuzioni rimane una misura distinta dalla memoria residente simultanea.

## Strumenti

Sovrapporre in una cartella temporanea questi file alla preparazione del ciclo precedente. Per i file immutati usare quelli indicati in [originals.sha256](originals.sha256) del pacchetto di [M6](../../goal_iges2), con columns.inc e isolate.sh, e le firme e gli script di ripresa di [twin](../../twin/). Controllare le firme e invocare prepare.sh passando il percorso assoluto della cartella del Goal, la cartella di lavoro stessa e i due nomi di destinazione. Avviare events.sge build nella nuova cartella su nodevg-a-1 prima del job. Gli hash delle cinque unità strumentate devono coincidere con [template.log](template.log). events.sge esegue il calcolo e i controlli in sequenza. isolate.sh prepara la directory replay.

Riletti i punti di ingresso del driver, la distinzione fra eventi e le condizioni del restart, RunLocalBL, l'estrusione protetta, la ricombinazione, le fusioni e la riconnessione. Il codice di misura interviene solo sulle copie per la prova. Le nuove funzioni censiscono sulle celle definitive le quantità di 690273. Le celle aggiunte durante la ricombinazione conservano la metrica dello strato di provenienza. Le celle ritirate sono escluse e i ventagli mantenuti hanno una provenienza separata. Registrare la quota dei raggi solo sul piano effettivamente accolto evita di riusare i vecchi ID durante il ritiro. Per ogni livello e proprietario i conteggi finali devono coincidere con la differenza fra iniziali e ritirati più gli inseriti. Su ogni cella del volume esterno verificare la metrica dopo la riconnessione. I log outer-pass precedono il taglio minimo, outer-after lo seguono.

La tabella columns registra la linea principale prima delle fusioni. Per le incidenze della sezione usare front e i record di bordo finali. Le tabelle di copertura includono la superficie afferente, i motivi di arresto e la frazione di spessore. Confrontare anche il piano ottenuto con altezza prescritta e con campioni equivalenti, incluse creste e bordi. Sul campo adattato controllare le quote realmente raggiunte, la prima altezza e la coerenza da disco. Gli istogrammi e le componenti connesse usano gli stessi intervalli di [engineering](../../engineering/README.md). Il controllo strict originario è vincolante per il risultato della verifica. Riportare separatamente il ritorno del solver e i controlli fisici.

R3. La prima verifica in locale del pacchetto era stata invocata con l'insieme di ripresa storico di current_replay. Ha respinto la configurazione da disco perché la firma attesa era 9f46459223bf anziché 21e1b1379c26. Usato l'insieme di twin indicato in precedenza. Le configurazioni continua e isolata di ciascun caso coincidono con le rispettive copie delle prove 690113 e 690127. Verificate 37 firme per caso e le cinque unità generate.

## Controlli riproducibili sullo stesso evento

R3. Nella verifica delle dipendenze prima dell'analisi mancavano physical.py e volume.py. Aggiunte le due copie firmate di 690273 elencate in [dimensional.sha256](dimensional.sha256). Autocontrollo delle misure dimensionali riuscito prima di eseguirle, senza modifiche al codice CFD o agli ingressi del job. prepare.sh ricostruisce le due cartelle con file identici incluse le dipendenze. Il comando iniziale che importava il lettore delle serie CFD dal percorso del Goal risolveva il file storico paired.py. Importare summary dalla cartella paired. Le intestazioni di history.csv hanno anche spazi dopo le virgolette. Ora la lettura li elimina e il confronto identico dei due storici verifica tutte le righe con differenza zero.

Eseguire [capture.sh](capture.sh) sul cluster nella cartella del calcolo concluso, con il numero del job. Verificare receipt.list anche dopo la copia dei file di testo. Eseguire cycles/resources.py sulla cartella per produrre le tabelle di fase e di trasferimento. Per il ciclo continuo usare [analyze.py](analyze.py) con la cartella e il numero del job. Verifica gli istogrammi e le celle per ogni livello a partire dai record delle metriche finali. La colonna matched indica accordo fra conteggi della stessa esecuzione. Nei confronti a freddo include anche le firme del replay. Il calcolo riusa i due riepiloghi originali di paired e di engineering. Con i dati preesistenti si riottengono byte per byte le tabelle current.csv, goal_sections1/severity.csv e goal_fans3/severity.csv.

[history.py](history.py) confronta due cartelle con la medesima configurazione continua e gli stessi indici temporali. Riporta valori finali, differenze massime, media e intervallo dell'ultimo decimo di ogni ciclo. Con un solo passo la finestra vale uno. Le variazioni fra due calcoli includono tutti i cambiamenti di discretizzazione, trasferimento e traiettoria CFD. Le medie non certificano la convergenza aerodinamica.

R3. Le tabelle storiche si riproducevano dopo l'estrazione del calcolo da overview.py, ma la firma di quel file è un ingresso di 690197 e 690263. Ripristinato il file esatto 68490303d5ee e verificati i manifesti originali. Il nuovo confronto riusa la sua funzione combine, passando per ciascun proprietario i due vettori di conteggi. Per lo strato si tratta del bilancio iniziali meno rimossi più inseriti a ogni quota e del conteggio finale indipendente. Per l'esterno confronta il controllo su tutte le celle con la somma del raccordo e del resto del volume. Le 12 uguaglianze per caso sono confermate sulle tre sezioni concluse di 690273. Le tabelle della nuova prova non rappresentano una verifica byte per byte rispetto al replay freddo.

## Conteggi indipendenti

Il conteggio diagnostico `exact_bl_pts` di NativeRemeshRun somma le colonne, i nuovi punti di sezione, le suddivisioni e le fusioni. Nella riga iniziale un tetraedro può richiedere un apice interno per soddisfare H9. CNativeLocalBL3D lo sostituisce con quattro tetraedri e l'apice manca nel conteggio. Usare i vertici distinti delle celle protette di BL15C_C3_REAL e conservare entrambi i numeri. Con copertura completa si può verificare la differenza anche senza ID. Prima della ricombinazione ci sono tre celle per triangolo di parete più tre per apice aggiunto. Per 690113 gli eccessi nella prima riga sono 3 e 18, corrispondenti a 1 e 6 vertici. Per 690127 sono 15 e 6, corrispondenti a 5 e 2 vertici. Nessuna decisione del solver legge questo contatore.

R3. Prima della lettura della prima coppia continua sono stati separati i conteggi per proprietario dalla lista dei due eventi e allineati i percorsi dei manifesti di confronto in counts. I file originali del job e le loro firme sono indipendenti da questi riepiloghi.

## 690286, M6 IGES a 10°

[Il solver](../../goal_iges3/check.log) conclude entrambi gli eventi, con 20 + 500 + 500 iterazioni, ricostruendo l'intero strato sulla base senza BL conservata in memoria. SGE esce con 1 in 1.569 s. Il [bilancio](../../goal_iges3/ledger.log) indica soltanto q/J/L in entrambi gli eventi e il [validatore](../../goal_iges3/check.time) si arresta sul controllo strict dello strato. Le 24 verifiche indipendenti di conteggi per livello e proprietario concordano. Esito del solver distinto dall'accettazione della mesh.

| Misura | 690113 E1 | [690286 E1](../../goal_iges3/quality-1/) | 690113 E2 | [690286 E2](../../goal_iges3/quality-2/) |
|---|---:|---:|---:|---:|
| Punti | 337.201 | 339.795 | 535.215 | 535.627 |
| Tetraedri | 1.998.030 | 2.013.956 | 3.229.944 | 3.234.047 |
| Facce H9, tutte coperte | 15.504 | 15.504 | 20.773 | 20.675 |
| Colonne | 7.870 | 7.870 | 10.506 | 10.457 |
| Forma, intero dominio | 3.627 | 3.048 | 2.675 | 2.761 |
| Strict BL | 20.159 | 18.692 | 36.631 | 37.367 |
| Strict volume esterno incluso raccordo | 7.408 | 3.356 | 13.545 | 5.061 |
| Strict complessivo | 27.567 | 22.048 | 50.176 | 42.428 |
| Massimo tempo nativo in s | 136,37 | 139,66 | 214,19 | 223,08 |

Il primo evento parte dalla medesima geometria del [riferimento continuo](../current.csv). Nel secondo la soluzione e il target sono cambiati. Su entrambe le mesh la prova continua bidirezionale copre tutte le otto facce, senza proiezioni fallite o regioni irrisolte. Gli estremi mesh verso CAD valgono 0,09655 e 0,08786 mm, quelli campionati nel verso opposto 0,09578 e 0,08660 mm. Tutte le facce di parete superano H9. Le previsioni con campo locale valgono in media 34,97 e 28,26 livelli, rispetto a 40,80 e 40,94 nominali e 35,21 e 28,50 effettivi. La legge costante e i campioni equivalenti forniscono gli stessi piani su tutti i siti. Otto e sei colonne terminano prima dello spessore di progetto, su aree di incidenza 3,21 e 2,84 mm². Frazioni minime 0,614 e 0,637. Nessuna sotto metà profondità. La prova H9 riguarda la prima altezza.

Il [fronte](../../goal_iges3/fronts.csv) aggiunge 595 e 208 vertici finali. Le nuove posizioni su tutti i livelli sono 2.533 e 808. Nessuna fusione. Il controllo dei punti conferma rispettivamente uno e cinque apici interni. Dopo H8 la riconnessione su 1.510 e 2.750 cavità riduce i rifiuti esterni da 7.355 a 3.356 e da 13.133 a 5.061. Nel secondo evento aumentano i rifiuti interni al BL anche con il miglioramento complessivo.

### Severità

[Distribuzioni strict complete](../../goal_iges3/severity.csv) con q, J e L, intervalli e regioni per zona. I valori globali deduplicano le interfacce. In ciascuna fascia le celle sono raggruppate per il lato massimo e gli spigoli per la massima incidenza metrica. La colonna transfer è la fascia esterna incidente al fronte.

| L | Celle E1 | Spigoli E1 | Celle E2 | Spigoli E2 |
|---|---:|---:|---:|---:|
| 1,8–1,9 | 4.437 | 1.673 | 15.154 | 5.341 |
| 1,9–2 | 2.837 | 1.100 | 8.022 | 2.902 |
| 2–2,5 | 5.742 | 2.732 | 11.310 | 4.423 |
| 2,5–4 | 6.060 | 3.052 | 5.362 | 2.715 |
| > 4 | 1.124 | 455 | 499 | 190 |

I 9.012 e 15.571 spigoli distinti lunghi formano 926 e 2.808 componenti per vertice. I rifiuti strict formano 1.100 e 2.924 regioni per faccia. Le più estese contengono 14.044 e 17.948 celle, lungo il bordo di uscita. Delle 16.946 e 35.355 celle BL lunghe, 15.527 e 24.088 si trovano oltre il livello 20. La deroga sperimentale sulle sole diagonali isolate fino a 1,9 recupererebbe [61](../../goal_iges3/quality-1/analysis.log) e [150](../../goal_iges3/quality-2/analysis.log) celle. Restano 21.987 e 42.278 rifiuti. Nessuna deroga adottata.

Sotto il 25% di almeno una soglia di forma si trovano 274 e 106 celle. Entro il 5% sotto le soglie, 335 e 406. In E2 la [cella 4831198](../../goal_iges3/quality-2/witness.csv) ha q 0,00826 e J 0,000456 con L 1,782 già ammissibile. Al livello 20 presso la simmetria, le tre colonne del pannello 6506 terminano a 19, 20 e 20 livelli. L'altezza minima del tetraedro è 0,774 µm, soltanto 0,215% dell'incremento normale minimo sulla riga. È una quasi complanarità locale che richiede intervento sulla terminazione. In E1 i minimi globali q 0,00520 e J 0,000274 appartengono invece al volume esterno.

### CFD

Le [due proiezioni](../../goal_iges3/transfer.csv) producono zero stati inammissibili. Variazioni relative massime del flusso 5,276e−16 e 8,385e−23. La limitazione di 4.623 e 6.834 valori di Nu_Tilde modifica l'integrale di 4,321e−16 e 5,488e−11. Le coordinate dei restart coincidono con la mesh. Densità minima 0,5513 e 0,4041, energia interna per volume minima 114.391 e 84.496. Le [storie](../../goal_iges3/history-delta.csv) hanno lo stesso ingresso e gli stessi indici temporali. Nel secondo evento il logaritmo RMS finale di densità passa da −4,5752 a −4,4385. Sulle ultime 50 iterazioni la media di CL passa da 0,19141 a 0,20055 e quella di CD da 0,01755 a 0,01624. Le escursioni di CL sono 0,00126 e 0,00559. Il confronto indica sensibilità della soluzione e richiede cautela. Non dimostra convergenza né consente di attribuire le differenze a una singola regione.

## Provenienza di 690290

Prima dell'invio HLPW5, il confronto fra i due eseguibili strumentati ha rilevato [113 byte diversi](../../goal_crm3/test-load.log) a partire dal byte 20.430.377. I percorsi temporanei scritti nelle tre stringhe di NativeRemeshRun.inc, CNativeRemesher3D.cpp e CSinglezoneDriver.cpp hanno lunghezze differenti di un byte. [same_binary.sh](same_binary.sh) verifica l'identità di tutto il resto, rimuovendo soltanto i prefissi temporanei e il riempimento di queste tre stringhe in memoria. Firme originali e [controllo successivo](../../goal_crm3/retry-load.log) conservati. La prova HLPW5 usa una copia esatta dell'eseguibile di 690286, SHA256 a74a38361a3de5e0581e960453353bc90cc200e2e51320fe58eacd041a9ee09c. Le verifiche dei dati rimangono specifiche per caso.

## Estensione degli arresti anticipati

[footprint.py](footprint.py) usa triangoli e colonne firmati prima della fusione. Raggruppa i vertici fermati per collisione, orientazione dello strato o validità esterna se un lato di parete li unisce, anche attraverso le giunzioni. La quota di area attribuisce a ogni vertice un terzo dell'area dei suoi pannelli. Il deficit è la somma sulle sole colonne interessate di area per differenza tra tetto locale e quota raggiunta, divisa per la somma di area per tetto locale su tutta la parete. È un indicatore sulla superficie di origine. Non rappresenta il volume reale dei tetraedri e non misura da solo l'effetto sul flusso. Il salto massimo usa le differenze nella frazione locale raggiunta fra vertici dello stesso triangolo. La soglia di metà spessore viene usata per l'analisi.

Per [690286](../../goal_iges3/footprint.csv) gli arresti anticipati sono 8 e 6 in tre componenti per evento, con al massimo quattro vertici per componente. Le frazioni di superficie sono 8,8841·10⁻⁷ e 6,9007·10⁻⁷. I deficit normalizzati sono 3,4551·10⁻⁸ e 2,0363·10⁻⁸. Nessuna colonna sotto metà spessore. Salti massimi 0,38588 e 0,36291. Restano da trattare le celle quasi complanari anche in una zona di area molto piccola.
