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

## CRM-HL a 6° con STEP, job 690290

[SU2_CFD](../../goal_crm3/cad_pair.o690290) conclude sulla mesh iniziale e dopo entrambi i trasferimenti. [SGE](../../goal_crm3/account.log) restituisce 1 in 7.126 s. Il [controllo del volume](../../goal_crm3/check.time) e il [bilancio per evento](../../goal_crm3/ledger.log) falliscono per q/J/L in entrambi gli eventi. Le dodici firme per evento del censimento indipendente concordano con i contatori delle partizioni, [E1](../../goal_crm3/quality-1/comparison.csv) ed [E2](../../goal_crm3/quality-2/comparison.csv). Confronto con [690127](../current.csv). Nel primo evento coincidono base e campioni ordinati di h₀. Nel secondo la soluzione e il target dipendono dal primo. La differenza fra due E2 non isola l'effetto sullo stesso ingresso.

| Misura | 690127 E1 | [690290 E1](../../goal_crm3/quality-1/) | 690127 E2 | [690290 E2](../../goal_crm3/quality-2/) |
|---|---:|---:|---:|---:|
| Punti | 3.682.487 | 3.823.126 | 5.059.099 | 5.077.545 |
| Tetraedri | 22.241.741 | 23.103.904 | 30.700.960 | 30.811.867 |
| Facce H9, tutte coperte | 166.165 | 166.165 | 250.775 | 250.962 |
| Arresti per validità | 796 | 306 | 834 | 426 |
| Arresti per collisione | 61 | 61 | 27 | 25 |
| Minimo della frazione di spessore locale | 0,03628 | 0,05435 | 0,10716 | 0,09749 |
| Forma BL | 120.013 | 91.976 | 37.079 | 43.306 |
| Forma prima riga | 2.174 | 2.174 | 795 | 810 |
| L nel BL | 349.510 | 330.036 | 334.041 | 315.317 |
| Strict BL | 417.753 | 400.062 | 346.413 | 330.888 |
| Strict volume esterno incluso raccordo | 118.651 | 82.202 | 73.540 | 42.482 |
| Forma su tutto il dominio | 154.134 | 119.795 | 48.954 | 49.905 |
| Strict su tutto il dominio | 536.404 | 482.264 | 419.953 | 373.370 |

### Sezioni e copertura

[Fronti](../../goal_crm3/fronts.csv). In E1 si passa da 83.303 punti di parete a 102.407 terminali e 204.373 facce, in E2 da 125.786 a 131.538 e 262.466 facce. Le aperture mantenute sono 2.282 e 1.890. I siti aggiunti a tutte le quote sono 98.441 e 22.567, le fusioni sono 31 e 12. Il raccordo riconnette 44.356 e 12.064 cavità e riduce i rifiuti esterni di 80.591 e 24.990 rispetto a H8. In E1 i 3.366.310 punti BL comprendono cinque punti interni aggiunti alle stelle, in E2 4.533.197 ne comprendono tre. Usare questi conteggi verificati per il totale.

La [misura sulla parete](../../goal_crm3/footprint.csv) attribuisce agli arresti anticipati 0,04299% e 0,04583% dell'area, con deficit pesati 0,01353% e 0,00823%. Le colonne sotto metà del tetto sono 123 in 64 componenti e 206 in 66 componenti. Le componenti maggiori coinvolgono 16 e 28 vertici alle giunzioni ala-fusoliera. Su 489 e 688 triangoli la frazione raggiunta varia di oltre 0,5 fra due vertici. Nel punto di minimo di entrambi gli eventi, intorno a (2171,75, 88,71, 258,35) in, la crescita raggiunge 15 e 20 livelli. Il successo sulle prime altezze non basta a dimostrare la qualità di questi raccordi.

### Forma e taglia

[Distribuzioni complete](../../goal_crm3/severity.csv) con q e J relativi al proprio minimo e conteggi per zona. Intervalli di L aperti a sinistra e chiusi a destra. Per ogni spigolo condiviso si usa il massimo fra le misure incidenti.

| L | Celle E1 | Spigoli distinti E1 | Celle E2 | Spigoli distinti E2 |
|---|---:|---:|---:|---:|
| 1,8–1,9 | 75.926 | 33.552 | 110.827 | 40.776 |
| 1,9–2 | 56.695 | 24.636 | 68.366 | 24.216 |
| 2–2,5 | 149.582 | 66.113 | 89.563 | 41.229 |
| 2,5–4 | 94.285 | 44.153 | 66.782 | 38.145 |
| > 4 | 29.692 | 13.479 | 21.043 | 10.181 |

I 181.933 e 154.547 lati lunghi formano 12.036 e 22.603 componenti per vertice. Le celle strict formano 17.285 e 23.193 componenti per faccia. Delle celle BL che eccedono L, la diagonale è il lato più lungo in 179.203 e 192.351 casi, il lato di sezione in 92.981 e 41.969, la linea di crescita in 1.989 e 3, il collegamento a cavallo di una terminazione in 55.863 e 80.994. Le [popolazioni E1](../../goal_crm3/quality-1/population.csv) hanno 0,1140%, 0,8390%, 3,2001% di eccessi di L ai livelli 1–10, 11–20 e successivi. In [E2](../../goal_crm3/quality-2/population.csv) sono 0,2273%, 0,7552% e 2,4783%. Escludere le sole diagonali isolate fino a 1,9 salverebbe 1.601 e 3.074 celle, lasciandone 480.663 e 370.296 respinte. Nessuna revisione adottata.

Sotto un quarto del minimo di q oppure J si trovano 26.001 e 6.250 celle. Entro il 5% sotto i due limiti di forma se ne trovano 8.370 e 5.226. Sul dorso dell'ala la [cella 20019933](../../goal_crm3/quality-1/witness.csv) raggiunge q 0,0001373 e J 8,315·10⁻⁷ al livello 31, altezza minima circa 30 nm. Le tre colonne del pannello 45858 terminano tutte al livello 32, due su spigolo. In [E2](../../goal_crm3/quality-2/witness.csv) la cella 48554197 scende a q 0,000794 e J 8,003·10⁻⁶ al livello 30. Il pannello 46040 ha invece una colonna arrestata per orientazione dopo il livello 22 e due colonne su spigolo giunte al 30. Il massimo di L passa dal collegamento fra quote diverse sulla fusoliera in E1 (52,009) all'esterno in E2 (35,615). Verificare sia ridistribuzione e scelta delle diagonali in presenza di spigoli, sia gli arresti anticipati e la transizione esterna.

### Geometria e soluzione

Il [bilancio](../../goal_crm3/cycle.csv) comprende 27/27 facce STEP, nessuna proiezione fallita e nessuna regione indeterminata, con 865.247 e 865.564 porzioni certificate. Massimi in pollici da mesh a CAD 0,048728 e 0,043330, campionati in senso inverso 0,048277 e 0,045582. I massimi globali non sostituiscono il controllo per marker. I piani con altezze equivalenti coincidono su entrambe le basi. Il secondo evento riparte dalla base senza BL conservata in memoria, con 474.312 interpolazioni P1 e nessun ripiego.

[I trasferimenti](../../goal_crm3/transfer.csv) producono zero stati inammissibili. Le variazioni massime degli integrali del flusso sono 3,963·10⁻¹⁶ e 1,581·10⁻¹⁶. Per Nu_Tilde sono 1,304·10⁻¹⁵ e 5,589·10⁻¹⁶ con 46.186 e 38.526 valori limitati. I [restart](../../goal_crm3/check.log) hanno coordinate coincidenti con le mesh, minimi di densità 0,0049872 e 0,0051035 e di energia interna per volume 1010,68 e 1041,30. L'uscita iniziale Buffet è finita. I logaritmi RMS di densità sono −0,87810 e −1,12470. Le [differenze di CL e CD](../../goal_crm3/history-delta.csv) in E2 rispetto a 690127 sono +2,642·10⁻⁶ e −5,301·10⁻⁶. Un passo per mesh prova il collegamento, senza dimostrare convergenza aerodinamica.

## Riavvio M6 da disco, 690337

[Ingressi](../../goal_iges3/replay/start.sha256) isolati dal primo adattamento di 690286. Il lettore privato usa il restart compatto, i tensori del VTU e i sei flussi di altezze ordinati. La mesh donatrice ha 339.795 punti. Si ripristinano l'archivio IGES e la base senza strati salvata dal primo adattamento. Nessuna genealogia di linee di griglia nel riavvio. Il [controllo](../../goal_iges3/replay/check.log) trova 15.464 vertici di contorno comuni con associazioni uguali, nessun vertice esclusivo e nessun errore nelle coordinate del restart. Le 8 superfici CAD, H9 sulle 20.675 facce e i piani con altezze equivalenti sui 10.457 siti si ripetono.

[Confronto delle firme](../../goal_iges3/replay/reproduction.csv) tramite [pair.py](pair.py). Ripetuti esattamente i quattro file del secondo adattamento, gli otto archivi delle sezioni e delle basi, 54 registrazioni per processo e 18 tabelle di qualità, incluse componenti, copertura e celle peggiori. I 9.000 valori fisici della storia CFD sono identici, 500 righe per 18 campi. Coincidono le variazioni degli integrali del trasferimento e i 6.834 valori limitati. Minimi di densità ed energia interna volumetrica 0,404149 e 84.495,9. [Esito](../../goal_iges3/replay/pair.log) del solver 0, del controllo dei file 0, di SGE 1 per la qualità. Si ripetono i 37.367 rifiuti BL e 5.061 esterni su 3.234.047 tetraedri.

Le firme sono state acquisite prima del [consolidamento](../../retire/goal_iges3-shared.log) di 32 duplicati, 1.032.415.022 byte logici, e ricontrollate dopo. La ripresa verifica il contratto di dati con il lettore di prova. Restano separati la ripetizione del ciclo completo e il collaudo del lettore ordinario.

## Riavvio HLPW5 da disco, 690347

[Ingressi isolati](../../goal_crm3/replay/start.sha256) del primo evento di 690290, lettore privato. Verificate le coordinate e le sei componenti CFD di tutti i 3.823.126 punti. Ripristinati 86.701 campioni di altezza ordinati. La base rigenerata coincide con quella di E2. Le previsioni medie sono 39,333 strati con il valore nominale, 29,994 coi campioni e 29,997 col campo effettivo. Realizzati 30,218 in media. I piani a parità di campo coincidono per tutti i 125.786 siti. Con 1.890 aperture e 12 fusioni il fronte terminale ha 131.538 vertici e 262.466 triangoli. H9 superato su 250.962 facce. Il minimo di spessore relativo 0,0974891 e i 206 arresti sotto metà del limite restano un problema fisico da valutare. La prova CAD copre le stesse 27 superfici e 865.564 porzioni senza proiezioni fallite o regioni senza prova. Registrati 15.224.869 campioni inversi.

[Confronto](../../goal_crm3/replay/reproduction.csv) dopo la terminazione del job. Identici i quattro file di E2, gli otto file di costruzione, 54 file distribuiti fra i sei processi e 18 tabelle. [Trasferimento](../../goal_crm3/replay/transfer.csv) identico su sei campi, zero stati inammissibili, 38.526 valori limitati. La soluzione sul nuovo reticolo di 5.077.545 punti ha densità minima 0,00510346 ed energia interna minima per volume 1041,30. [Verifica CFD](../../goal_crm3/replay/check.log) con tutti e 25 i valori uguali in un passo. SU2 termina con codice 0. [SGE](../../goal_crm3/replay/account.log) termina con codice 1 per il solo [controllo strict](../../goal_crm3/replay/ledger.log), con 330.888 celle respinte nello strato e 42.482 esterne, 373.370 su 30.811.867. La ripresa da disco riproduce il risultato sul medesimo eseguibile. Non stabilisce la ripetibilità di due cicli completi né la convergenza aerodinamica.
