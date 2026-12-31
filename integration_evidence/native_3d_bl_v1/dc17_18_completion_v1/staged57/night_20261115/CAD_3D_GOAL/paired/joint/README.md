# Due eventi e ripresa del target nel driver

## Candidata 644ba5cc0d, preparazione

Riferimenti con [lettore privato](../adaptive/README.md) della versione edd95ec9fd. Gli ingressi continui delle due prove provengono dai pacchetti firmati di 690286 e 690290. L'unica nuova opzione nel controllo continuo è `WRT_ADAP_TARGET= YES`. In ripartenza si aggiunge `ADAP_TARGET_FILENAME= donor.native_target`. Non occorrono i file privati separati di altezze o tensori. La costruzione della mesh continua a usare base, riferimento e donatore. Il file aggiuntivo conserva il target già calcolato e lo associa agli ingressi del donatore.

Dalla cartella delle prove, verificare `assembly.sha256` in questa directory. Eseguire `python3 -B paired/joint/generate.py goal_iges3 /percorso/goal_iges4 /percorso/goal_build8`, poi l'equivalente per crm. Occorrono i sorgenti della build e il relativo compile_commands.json. I controlli delle cinque unità strumentate vengono ripetuti su CFDHub e verificati con template.log. Eseguire `bash events.sge build` sullo stesso host della build originale. La seconda geometria verifica che le cinque firme, il generatore del binario e le firme della candidata coincidano con M6. Riusa la copia verificata dell'eseguibile.

Il driver contiene solo un'osservazione passiva dopo la lettura del target. Scrive la numerazione globale e i quindici campi di ogni punto posseduto, ossia coordinate, incognite di flusso e turbolenza e tensore. Il confronto con il restart ed eventualmente il VTU avviene a posteriori. [isolate.sh](isolate.sh) predispone la directory di lavoro, compresa la verifica del riferimento CAD. Le verifiche a posteriori leggono il calcolo continuo. Il solver riceve gli ingressi della sola ripartenza.

## Criteri del confronto

- I bilanci originario, ritirato e inserito dei tetraedri per strato devono riprodurre le misure prima del riallineamento alla simmetria. Il numero di celle deve coincidere anche dopo il moto. Le misure finali devono concordare con il riepilogo del solver e con la misura separata del volume esterno. Il controllo strict usa le coordinate finali. I rifiuti prima e dopo sono distinti.
- Misurare la quota normale a ogni livello di ogni colonna e di ogni linea nata durante la crescita, prima del riallineamento e sulle celle effettive dopo il moto. Verificare anche la prima altezza faccia per faccia. Confrontare i conteggi dei punti con il numero delle suddivisioni stellari osservate.
- Riusare [l'acquisizione dei log](../adaptive/capture.sh) e i lettori di risorse, storia temporale e distribuzioni della prova precedente. I confronti fra versioni ammettono la sola differenza nella richiesta di scrittura del target. Il confronto fra esecuzione continua e ripresa comprende anche l'identità di quel file, le sei tabelle di strato prima del riallineamento e le sei collezioni di celle incidenti.
- Confrontare singolarmente le soluzioni e i tensori ripristinati e l'ordine dei campioni di parete. Restano necessari i quattro file di uscita, l'ammissione del trasferimento conservativo, la storia CFD successiva e tutti i controlli fisici e geometrici.

## Dati per il raccordo

La [misura finale](measured.inc) registra le stelle complete dell'estremo inferiore di ciascuno spigolo BL con salto di almeno due livelli e L maggiore di 1,8. Registra anche le stelle di tutti i vertici di tetraedri sotto il 25% di almeno una soglia di forma. La scelta avviene soltanto dopo la misura. Si riuniscono gli identificatori di tutti i processi e si conservano anche i tetraedri conformi adiacenti, compresi quelli del raccordo e del volume esterno.

Ogni record neighbours occupa 400 byte. Contiene gli identificatori di cella e dei quattro punti, le coordinate e i quattro tensori nell'ordine xx, xy, xz, yy, yz, zz, la normale e i passi locali, il pannello, il livello, le maschere per facce di bordo, punti sul fronte e centri selezionati, gli indici dei quattro vertici rispetto al pannello e le rispettive quote discrete. Il bit alto dell'indice identifica le fasce di apertura. Un apice interno nella prima riga usa quota 255. Per il volume esterno valgono i tensori propri e il livello zero. Questi record servono per provare le modifiche di connettività a valle della costruzione. Non entrano nei file di ripartenza o nel contratto di produzione.

## Preparazione degli strumenti

Il primo aggiornamento del controllo delle copie ha trovato due verifiche per la versione precedente, prima e dopo il consolidamento. Entrambe ora si applicano anche alla nuova coppia. Nessun file rimosso. Una sostituzione di variabile del percorso locale si è interrotta prima della generazione. Ripristinata l'espansione nella shell corretta, le due copie generate sono state verificate contro i sorgenti, gli ingressi precedenti e fra loro.

## Verifica dei lettori precedenti

[Controllo locale](local.sh) con un solo core riservato. L'interprete di sistema non dispone di SciPy, come mostra il [primo tentativo](python-default.log). Usato Python 3.12.14 già installato, senza modifiche ai pacchetti. [Risultato](local.log). Le tabelle cycle, severity, fronts, i due confronti per strato e la tabella di riproduzione coincidono byte per byte per entrambi i cicli della versione edd95ec9fd. Le tabelle verificate sono state generate in directory separate. Il controllo delle stelle su due celle riconosce l'assenza di una cella sul secondo proprietario.

Per ripeterlo copiare local.sh nella cartella di prova con [small.py, stars_at_end.py e contour.py](../../front/termination/roof/), aggiungendo regions.py, volume.py, stars.py e physical.py da goal_iges3. Passare alla shell il percorso assoluto di CAD_3D_GOAL come primo argomento. I file grezzi delle vecchie prove devono essere disponibili. I gruppi funzionali di [690400](../../front/published/README.md) hanno superato la verifica di scrittura e lettura a 1, 2 e 4 processi.

## 690408, controllo iniziale fallito

SGE 1, SU2 1 in [quattro secondi](../../goal_iges4/account.log). Il [primo errore](../../goal_iges4/run.log) riguarda la configurazione. Nessuna lettura della mesh, nessuna misura di adattamento. Riesame R4 e R5 del collegamento fra lettori. SU2_CFD.cpp crea CConfig con due argomenti e dimensione provvisoria 1. I costruttori di base a tre argomenti passano 0. Solo il costruttore di zona legge GetnDim dalla mesh e imposta base_config a false. Il vincolo aggiunto per il target in 644ba5cc0d interpretava 1 come dimensione fisica. Applicare il vincolo 3D alla configurazione di zona e preservare ogni altro controllo. Estendere lo stesso test di scrittura e lettura al costruttore del programma principale e verificare la configurazione reale di 690408 senza alterarne i parametri. Il controllo esistente ADAP_BL_BUDGET è indipendente e non richiesto dai due ingressi.

## 5c8d4ea84b dopo 690408

[690409](../../goal_build9/suite.csv) supera tutti i 24 gruppi con i 46 risultati di processo attesi. Il confronto con 690400 differisce per la sola asserzione aggiunta al test del costruttore iniziale, presente su tutti i processi a 1, 2 e 4 rank. Le due unità ricompilate sono CConfig e CSinglezoneDriver_tests. [Firme](../../goal_build9/runtime.sha256) del binario ordinario e del programma di test. Il test di avvio è necessario per raggiungere il solver. Non prova da solo il ciclo.

Per riprodurre le cartelle goal_iges5 e goal_crm5, usare il generatore sopra con goal_build9. Nel ramo che riusa l'eseguibile di M6 sostituire il percorso ../goal_iges4 con ../goal_iges5 in events.sge per entrambi i casi e aggiornare la sua riga in pin.sha256. Le due coppie di configurazioni, le cinque unità registrate in template.log e lo script events.sge condiviso fra le due geometrie sono stati confrontati prima del lancio. Nessuna opzione numerica modificata. Avviare il caso M6 per primo. La ripartenza pubblica si verifica dopo il controllo delle firme del caso continuo.

## 690410 · M6 IGES a 10° su 5c8d4ea84b

[Controllo dei file](../../goal_iges5/check.log), [collegamento delle fasi](../../goal_iges5/ledger.log), [bilanci](../../goal_iges5/transfer.csv), [ciclo](../../goal_iges5/cycle.csv), [sezioni](../../goal_iges5/fronts.csv) e [consumi](../../goal_iges5/resources.csv). SU2 esce con 0 dopo 20 + 500 + 500 passi. SGE esce con 1. Il controllo strict originario trova celle rifiutate già prima dell'aggiornamento dei parametri. Il controllo indipendente sulla mesh finale fallisce su q/J/L e sulla [quota a macchina dopo il vincolo al piano](../../front/published/plane/README.md).

| Misura | Primo evento | Secondo evento |
|---|---:|---:|
| Punti / tetraedri | 338.414 / 2.006.017 | 534.321 / 3.225.221 |
| Base senza BL, punti / tetraedri | 39.441 / 213.918 | 171.832 / 1.001.327 |
| H9, pannelli conformi | 15.498 su 15.498 | 20.345 su 20.345 |
| CAD, supporti e tasselli | 8/8 e 33.707 | 8/8 e 33.694 |
| Massimo mesh → CAD e inverso campionato, mm | 0,09655 e 0,09578 | 0,08786 e 0,08660 |
| Massimo inverso più deflessione globale, mm | 0,12486 | 0,11568 |
| Colonne / vertici di interfaccia | 7.867 / 8.288 | 10.292 / 10.533 |
| Vertici addizionali dei settori / fusioni | 1.752 / 0 | 911 / 0 |
| Cavità esterne e celle sostituite → nuove | 1.483 e 7.333 → 7.902 | 2.680 e 12.679 → 13.961 |
| Strati min / p10 / mediana / p90 / max | 20 / 28 / 36 / 38 / 39 | 15 / 23 / 27 / 37 / 40 |
| Media della stima con altezza nominale / campionata / reale e strati prodotti | 40,801 / 34,973 / 34,973 e 35,154 | 40,935 / 28,552 / 28,552 e 28,781 |
| h₀ minimo / massimo, µm | 1,540 / 9,171 | 1,423 / 50 |
| Quote ordinarie e di ventaglio misurate | 275.668 e 2.642 | 295.646 e 1.477 |
| Arresti di validità / collisione, minimo spessore relativo | 126 / 3 e 0,23991 | 0 / 6 e 0,55293 |
| Punti spostati dopo vincolo | 7.193 | 14.213 |
| Rifiuti dopo vincolo → dopo moto | 22.222 → 21.439 | 41.885 → 39.996 |
| Di cui q o J, gravi fra parentesi | 2.626 (230) → 2.157 (124) | 2.225 (103) → 1.839 (32) |
| Di cui L > 1,8 e L > 4 | 21.057 e 1.400 → 20.458 e 1.234 | 40.368 e 358 → 38.723 e 285 |
| Rifiuti BL / esterno finali | 18.012 / 3.427 | 35.754 / 4.242 |
| Errore conservativo massimo flusso / SA | 5,276e−16 / 4,321e−16 | 1,759e−16 / 5,428e−11 |
| Densità ed energia interna volumetrica minime al restart | 0,55825 e 115.437 | 0,42638 e 87.552 |
| log RMS densità all'ultimo passo | −2,729 | −4,299 |

Nessun fallimento o elemento senza prova nei due versi CAD. Il limite grossolano che somma la deflessione globale supera 0,1 mm. Il verdetto positivo viene dal controllo continuo locale. I piani a h₀ fissata e a campioni equivalenti coincidono su tutti i siti. Tutti i punti attesi sono contabilizzati incluse le riconnessioni. La profondità è distinta dalla prima altezza e dalla progressione sui tratti presenti. Gli arresti prima della profondità ordinaria interessano 251 e 17 pannelli. Nel primo evento 50 colonne non raggiungono metà dello spessore. La quota d'area di parete attribuita per terzi alle colonne arrestate precocemente è circa 0,0398% e 0,0000375%. Questa stima non misura la perdita di volume. La copertura rimane aperta.

[Distribuzioni complete](../../goal_iges5/severity.csv). Per q e J le fasce sono frazioni del rispettivo minimo, 0–25–50–75–90–95–100%. Per L le separazioni sono 1,8–1,9–2–2,5–4–∞. Conteggi per ruolo in [E1](../../goal_iges5/quality-1/by_role.csv) ed [E2](../../goal_iges5/quality-2/by_role.csv). Gli spigoli in [E1](../../goal_iges5/quality-1/edges.csv) ed [E2](../../goal_iges5/quality-2/edges.csv) sono distinti per identificativi e misurati sul caso incidente peggiore nella zona.

| Evento | q | J | L dei tetraedri | L degli spigoli distinti |
|---|---|---|---|---|
| 1 | 32 / 169 / 329 / 428 / 232 / 316 | 121 / 190 / 272 / 448 / 160 / 218 | 4.566 / 2.766 / 5.727 / 6.165 / 1.234 | 1.743 / 1.090 / 2.811 / 3.105 / 523 |
| 2 | 11 / 64 / 271 / 344 / 234 / 316 | 30 / 172 / 288 / 352 / 143 / 165 | 16.505 / 8.247 / 8.823 / 4.863 / 285 | 5.611 / 2.861 / 3.749 / 2.453 / 109 |

Le 40.661 e 61.261 incidenze lunghe interessano 9.272 e 14.783 spigoli in 919 e 3.264 gruppi connessi per vertice. Le celle rifiutate formano 1.082 e 3.280 componenti per faccia. Solo L fallisce su 19.282 e 38.157 celle. Restano regioni estese e casi gravi. I [controlli fisici delle sezioni e delle nuove cavità](../../goal_cavity9/README.md) spiegano perché non basta tollerare modesti scarti di L.

Rispetto a [690286](../../goal_iges3/cycle.csv), diminuiscono i rifiuti complessivi da 22.048 e 42.428. Peggiorano gli arresti di validità su E1 da 5 a 126. Nelle [ultime 50 iterazioni di E2](../../goal_iges5/history-delta.csv) la media CD passa da 0,01624 a 0,01787 e CL da 0,20055 a 0,19499. I due cicli non sono convergenti a sufficienza per attribuire lo scarto a una scelta geometrica o proporre una soglia di accettazione alternativa.

## 690414 · secondo evento M6 da disco

[Ingressi](../../goal_iges5/replay/start.sha256), [controllo del donatore](../../goal_iges5/replay/check.log), [confronto dei risultati](../../goal_iges5/replay/reproduction.csv) e [registri](../../goal_iges5/replay/ledger.log). Stesso eseguibile di 690410, sei processi. Con il target pubblico da 16.495.760 byte sono state ripristinate le coordinate, il flusso, SA e le sei componenti del tensore per tutti i 338.414 punti. Identici anche i 7.867 campioni di altezza nell'ordine originario. Nessun file privato di target fornito al solver.

Coincidono tutti i 97 confronti di firme, di cui 4 prodotti del secondo evento, 1 target, 8 descrizioni delle sezioni, 66 riscontri per processo e 18 tabelle di analisi. Sono identici i 9.000 valori sui 500 passi CFD dopo l'adattamento, i bilanci di trasferimento e le associazioni sui 15.296 punti di bordo. La ricostruzione delle colonne è completa a partire dalla base senza strati. L'identità dei risultati verifica la ripartenza di E2. Restano da verificare la ripetizione del ciclo completo e le altre geometrie con questo contratto.

SU2 esce con 0 dopo 500 passi. Il controllo dei risultati di ripartenza passa. SGE esce con 1, perché il controllo indipendente riproduce le due violazioni di E2, ossia la quota finale a precisione macchina e la qualità strict con 39.996 rifiuti.

R3. In un controllo preliminare il primo nome che iniziava con quello della mesh era il riferimento con suffisso .native_ref. La ricerca col nome intero ha confermato il file corretto. Il confronto delle 97 firme usa i nomi interi. Nel registro MPI cinque righe dei timer del processo 2 dividono il tempo di sostituzione del processo 4 fra 80,111830212 e 000029. [resources.py](../../cycles/resources.py) ora ricongiunge anche una separazione interna alle cifre del tempo. Conservati i record dei timer, tutte le verifiche di rango, le firme e il log originale. Riprodotti gli stessi file resources.csv e transfer.csv per i due cicli M6 690286 e 690410 e per le loro ripartenze.

## 3b07ead7e2, prova successiva

La prima build e1433c493d ha dato il [fallimento di LayerAbort](../../front/withdrawal/README.md) in 690420. Il percorso dell'inclusione di NativeRemeshRun.inc nella verifica dei quattro oggetti è CNativeRemesher3D.cpp, riga 391. [verify.sh](../../goal_build10/verify.sh) verifica l'inclusione, tutti e quattro gli oggetti e l'identità di entrambi gli eseguibili prima e dopo il riallineamento dei tempi di link. Ripetizione con un solo oggetto ricompilato per il collegamento del ritiro, verificando l'intero manifesto di ingresso e di runtime della build precedente.

Stessa procedura a partire dalla coppia goal_iges3 e goal_crm3. Costruire in cartelle nuove con goal_build11. Su ognuna verificare il primo pin.sha256, poi eseguire [trace.py](trace.py) nella cartella generata e aggiornare template.log con STUDY impostata alla build e il comando `python3 -B paired.py --sources`. Impostare nel controllo di identità del binario di events.sge il percorso di goal_iges6. Ricalcolare le tre righe per sections.py, template.log, events.sge del pin.sha256. Le due configurazioni devono coincidere con quelle generate per la prima prova del target persistente. Le cinque firme strumentate e gli script SGE devono essere uguali nei due casi.

Verificare le aperture con [sections_check.py](sections_check.py). Il lettore autonomo ricostruisce da ciascuna prima altezza e progressione le quote, l'ultimo passo e il raggio, verifica quante divisioni sono richieste a ogni livello ed esige l'uguaglianza degli ID sulla pelle e del numero totale di punti. Verifica sia lo stato continuo che la corrispondenza delle due tabelle aggiuntive in ripartenza. La prova analitica con crescita e ultimo passo troncato rifiuta il ritorno alla prima altezza. Il controllo geometrico dei punti effettivi resta in BL_PROGRESSION.

## 690424 · 3b07ead7e2 su ONERA M6 IGES a 10°

[SU2](../../goal_iges6/check.log) termina con codice 0. [Il controllo](../../goal_iges6/ledger.log) termina con 1 dopo entrambi i trasferimenti. Restano fuori specifica q/J/L in entrambi gli eventi. Le dodici firme della misura preliminare E1 coincidono con quelle definitive. La riga vuota finale di census.inc è quella del file firmato di 690410.

| Misura | E1 | E2 |
|---|---:|---:|
| [Base](../../goal_iges6/cycle.csv), punti / celle | 39.441 / 213.918 | 171.674 / 1.000.026 |
| Punti / tetraedri pubblicati | 337.270 / 1.998.991 | 535.911 / 3.234.595 |
| CAD supporti / tasselli | 8/8 · 33.707 | 8/8 · 33.694 |
| Mesh → CAD / CAD → mesh campionato, m | 9,655e-5 / 9,578e-5 | 8,786e-5 / 8,660e-5 |
| H9 / colonne / massimo strati | 15.498 / 7.867 / 39 | 20.565 / 10.402 / 40 |
| Spessore minimo rispetto al richiesto in 690410 → 690424 | 24,0% → 73,9% | 55,3% → 56,1% |
| Arresti per validità / collisioni | 7 / 3 | 0 / 2 |
| [Aperture](../../goal_iges6/fan.csv) proposte → mantenute, tentativi | 165 → 29, 6 | 98 → 98, 1 |
| Archi / punti aggiunti / punti sui raggi | 133 / 189 / 322 | 552 / 871 / 1.423 |
| Primo passo sui raggi diviso h₀ | 31,948–95,396 | 10,699–31,948 |
| [Fronte finale](../../goal_iges6/fronts.csv) / cavità / fusioni | 7.927 / 1.397 / 0 | 10.633 / 2.800 / 0 |
| [Errore conservativo](../../goal_iges6/transfer.csv) massimo flusso / SA | 5,276e-16 / 2,881e-16 | 0 / 4,231e-11 |
| Minimo densità / energia interna per volume | 0,54951 / 114.014 | 0,41741 / 84.935 |
| log RMS densità dopo 500 passi | −2,974 | −4,580 |
| [Strict](../../goal_iges6/severity.csv) 690410 → 690424 | 21.439 → 22.744 | 39.996 → 40.415 |
| Di cui BL / esterno | 19.111 / 3.633 | 35.883 / 4.532 |
| Forme respinte / gravi | 2.482 / 133 | 1.787 / 41 |
| Celle con L > 1,8 / L > 4 | 21.807 / 1.257 | 39.153 / 532 |
| Spigoli distinti L > 1,8 / componenti connesse | 9.901 / 900 | 15.066 / 3.189 |
| Minimi q, J e massimo L | 0,014235 · 0,001222 · 9,996 | 0,020870 · 0,002619 · 6,600 |

I due eventi usano il campo locale. I piani ad altezza fissa e a campioni equivalenti coincidono nel controllo affiancato. Le quote dopo l'imposizione del piano tornano entro 0,562 unità dell'errore normalizzato su tutti i 276.874 e 296.522 punti ordinari e su tutti i punti dei ventagli. Anche l'inversione indipendente della legge di crescita supera la verifica. Nessun riavvio a h₀. La prima sostituzione pubblica la base e la seconda rigenera dalla sua copia in memoria.

Dopo il vincolo alle superfici e prima della ridistribuzione rimanevano 23.463 e 42.470 celle fuori strict. I [dati di E1](../../goal_iges6/quality-1/analysis.log) e [di E2](../../goal_iges6/quality-2/analysis.log) isolano appena 20 e 65 diagonali marginali indipendenti fino a 1,9. Anche escludendo le rispettive 87 e 252 celle rimarrebbero 22.657 e 40.163 rifiuti. La priorità è la [perdita di aperture](../../front/openings/README.md) dove è aumentato lo spessore. La classe di forma grave sale da 124 e 32 a 133 e 41. Nessuna revisione delle soglie.

[Storia CFD](../../goal_iges6/history-delta.csv) identica nei primi 20 passi rispetto a 690410. Sulle ultime 50 iterazioni di E2 la media di CD passa da 0,017866 a 0,016813 e quella di CL da 0,194990 a 0,196720. Le escursioni sulla nuova mesh sono 0,000546 e 0,003803. Il secondo target dipende già dalla prima sostituzione. Non si può attribuire l'effetto alla singola operazione né concludere sulla convergenza aerodinamica. Restano [i controlli indipendenti](../../publication/joint/README.md) sulle uscite di entrambi i casi.

## 690430 · ripartenza pubblica M6 E2 su 3b07ead7e2

[SGE 1](../../goal_iges6/replay/account.log), SU2 0. [Confronti del driver](../../goal_iges6/replay/check.log) positivi. Il solo [verdetto negativo](../../goal_iges6/replay/ledger.log) è lo strict, 40.415 su 3.234.595 tetraedri, fra cui 1.787 di forma e 39.153 di lunghezza. L'evento numerato 1 nella directory isolata corrisponde al secondo del ciclo. La metrica pubblica contiene il campo sui 337.270 punti donatori e i 7.867 campioni nell'ordine originario. La base arriva da disco. Al termine H9 verifica 20.565 facce con rapporto in [0,914634, 1,07984]. Il bilancio di SA ha scarto 4,231e-11 dopo la limitazione su 6.852 punti.

[Tutti i 97 confronti](../../goal_iges6/replay/reproduction.csv) sono esatti, inclusi i quattro file di mesh, riferimento CAD, base senza BL e soluzione. [Confronto separato delle aperture](../../goal_iges6/replay/fan.csv), identità byte per byte anche di sectors e arcs. Il controllo indipendente ritrova 98 aperture, 552 archi e 1.423 punti sui raggi. Il massimo di L e le distribuzioni restano quelli di E2. I 9.000 valori dello storico CFD coincidono su 500 passi. La prova copre E2 su identico stato donatore. La ripetizione del ciclo dal primo passo è un controllo separato.

## Copertura rispetto al tetto locale M6

[Misura](../adaptive/footprint.py) sui due cicli firmati. Un arresto anticipato è dovuto a collisione, strato o volume. Sono escluse dal deficit le colonne che concludono la progressione con il normale ultimo passo, compreso il troncamento prescritto. L'area nodale attribuisce a ogni colonna un terzo dell'area dei triangoli incidenti. Il deficit è la somma sull'area nodale delle profondità mancanti per gli arresti anticipati, divisa per l'integrale del tetto locale su tutta la parete.

| Evento | Colonne interrotte | Componenti | Area nodale mm² | Frazione area in ppm | Deficit in ppm | Pannelli con salto di frazione > ½ |
|---|---:|---:|---:|---:|---:|---:|
| [690410 E1](../../goal_iges5/footprint.csv) | 129 | 2 | 620,72 | 398,09 | 159,76 | 28 |
| [690424 E1](../../goal_iges6/footprint.csv) | 10 | 4 | 2,93 | 1,88 | 0,0754 | 0 |
| 690410 E2 | 6 | 3 | 0,584 | 0,375 | 0,0205 | 0 |
| 690424 E2 | 2 | 2 | 0,346 | 0,222 | 0,0149 | 0 |

La coordinazione delle celle esterne in E1 elimina 119 interruzioni da volume e tutte le 50 colonne sotto metà del tetto. I due arresti residui di E2 sono per collisione. Il minimo è alla radice al livello 17, mentre in E1 è vicino alla tip al livello 24. Anche col recupero integrato in E1 i difetti di forma e le diagonali devono essere giudicati nella zona coinvolta. I dati E2 includono la variazione della soluzione CFD e della nuova base. La prima verifica del lettore non ha trovato i manifesti perché la variabile del percorso locale non era esportata al comando figlio. Esportato il percorso, entrambi i manifesti sono stati verificati prima del calcolo.

## Ripetibilità a parità di eseguibile dei due eventi continui

[Preparazione](same.sh) di una nuova esecuzione continua con l'esatto eseguibile strumentato, configurazione, ingressi e firme di goal_iges6 o goal_crm6. Controllare [le firme](same.sha256) dalla cartella CAD_3D_GOAL. A job concluso e controllato eseguire dalla cartella cad9 di CFDHub il comando `nice -n19 bash -s -- goal_iges6` con same.sh sullo standard input. Inviare events.sge dalla nuova cartella goal_iges7 dopo la verifica delle risorse e della coda. Analogamente per goal_crm6 e goal_crm7. Non ricompilare tra le due prove. Acquisire ogni esito con [capture.sh](../adaptive/capture.sh), che controlla anche le firme dei file binari in sede prima della copia dei riepiloghi.

[Confronto](same.py) fra registri di due job distinti con ricevute verificate, inclusi i file della mesh, le basi, i riferimenti, i restart, il target, la storia CFD, i settori e le raccolte dei sei processi. Eseguire `python3 -B paired/joint/same.py goal_iges6 goal_iges7` dopo aver controllato le due receipt.list e ripetere sul CRM. Esclusi run.log, il log della verifica preliminare e i picchi individuali, rendicontati a parte. Restano separati gli esiti strict e la ricostruzione del secondo evento da disco.

R3. Con la sola cartella goal_iges6 il confronto verifica le precondizioni reali e i controlli in memoria. Rilevati un arco mancante, una stella diversa e un campo aggiunto al manifesto. La prova in miniatura della preparazione si è fermata correttamente sul file di contabilità fittizio vuoto. Popolato quel file con il numero di prova e aggiornata la sua firma, la copia ha escluso il log di esecuzione e il secondo tentativo ha rifiutato la destinazione già esistente. Nessun risultato di ripetibilità deriva da queste prove preliminari.

## 690434 · CRM-HL continuo su 3b07ead7e2

[Esecuzione su sei processi](../../goal_crm6/cycle.csv) a 6° e Re 5,9 milioni con il binario di 690424. Unica differenza di opzioni rispetto a 690290, scrittura del target donatore. SU2 termina con stato zero, due trasferimenti e tre passi nella [storia CFD](../../goal_crm6/history-delta.csv). SGE 1 dopo [due rifiuti strict](../../goal_crm6/ledger.log). LogRMS della densità dopo i due trasferimenti −0,8780 e −1,1235. Scarto massimo nei bilanci di flusso 3,96 e 3,16 × 10⁻¹⁶, SA 1,30 × 10⁻¹⁵ e 5,59 × 10⁻¹⁶. Una sola iterazione per stato documenta il collegamento fra le fasi. Convergenza aerodinamica non misurata.

| Controllo | Evento 1 | Evento 2 |
|---|---:|---:|
| Copertura STEP, massimi in pollici mesh → STEP e campioni STEP → mesh | 27/27, 0,048728 e 0,048277 | 27/27, 0,047262 e 0,045582 |
| Pannelli H9, tutti conformi | 166.173 | 250.670 |
| Colonne, decisioni identiche a campo equivalente | 83.307 | 125.639 |
| Strati medi previsti con h₀ nominale, sul campo, realizzati | 38,67 / 33,86 / 34,07 | 39,33 / 29,99 / 30,22 |
| [Aperture conservate](../../goal_crm6/fan.csv) sulle proposte e nuovi vertici del fronte | 2.286/2.286, +19.164 | 456/1.945, +1.242 |
| Livelli ordinari e quote dei nuovi raggi verificati anche dopo il vincolo al piano | 2.811.852 e 125.239 | 3.793.834 e 7.134 |
| [Arresti anticipati](../../goal_crm6/footprint.csv) per collisione, strato, volume esterno | 78, 27, 116 | 33, 79, 127 |
| Area duale degli arresti in in², quota della parete | 355,49, 0,0261% | 151,00, 0,0111% |
| Sotto metà spessore, gruppi connessi e gruppo maggiore | 58, 41, 4 | 68, 35, 11 |
| [Strict prima e dopo il moto](../../goal_crm6/severity.csv) | 478.089 → 449.190 su 23.098.993 | 391.476 → 379.341 su 30.676.272 |
| Spigoli distinti con L > 1,8 e gruppi di spigoli | 165.436 e 14.987 | 158.485 e 22.366 |
| Gruppi di celle respinte per faccia | 19.610 | 23.329 |
| q minimo, J minimo, L massimo dell'intera mesh | 0,000103, 1,32 × 10⁻⁶, 69,205 | 0,002788, 5,75 × 10⁻⁵, 20,695 |

[Primo evento](../../goal_crm6/quality-1/analysis.log) e [secondo evento](../../goal_crm6/quality-2/analysis.log) distinguono 798 e 1.017 diagonali BL isolate con L fino a 1,9 e sola violazione di lunghezza. Anche togliendo 2.807 e 3.683 celle corrispondenti rimarrebbero 446.383 e 375.658 rifiuti. L massimo sul raccordo fra colonne con arresto differente al livello 34 in E1 e su una sezione al livello 7 in E2. L'ampiezza dei difetti di forma e delle terminazioni rende ingiustificata una deroga generale. Rispetto a 690290 diminuiscono i difetti gravi di forma e aumentano gli spessori minimi. Peggiorano il conteggio strict E2 di 5.971 e gli arresti per collisione in entrambi gli eventi. Il confronto include il cambiamento della fase di misura e un donatore E2 differente.

Verificati i dodici file per evento per i conteggi e le dodici firme per evento per le [due pieghe sulla fusoliera](../../front/folds/README.md) rispetto a receipt.list e results.sha256. [Firme dei riepiloghi](../../goal_crm6/report.sha256) e [della copertura](../../goal_crm6/footprint.sha256). Ripetere i lettori di 690424 sostituendo goal_iges6 con goal_crm6, 690424 con 690434 e il termine di confronto con goal_crm3. Come in 690424 il file census.inc conserva l'ultima riga vuota del sorgente acquisito per mantenere l'identità binaria. L'audit indipendente della pubblicazione resta separato.

## 690442 · ripartenza pubblica CRM-HL E2 su 3b07ead7e2

[SGE 1](../../goal_crm6/replay/account.log) dopo 4.665 s, SU2 0. La base usata per la rigenerazione completa proviene dal disco. Le [97 verifiche](../../goal_crm6/replay/reproduction.csv) comprendono quattro file di uscita, il target, otto stati di sezione, 66 riscontri per processo e 18 tabelle di qualità. Corrispondenza esatta anche su arcs-1.csv e sectors-1.csv contro le rispettive tabelle E2. Confronti eseguiti prima del consolidamento dello spazio. [Ricostruzione delle aperture](../../goal_crm6/replay/fan.csv) identica, fra cui 7.134 passi e 1.242 siti aggiuntivi sul fronte.

Stesso ordine dei 3.822.164 valori nodali e degli 86.705 campioni. [Verifica della soluzione](../../goal_crm6/replay/check.log) su 5.054.632 punti in uscita, densità minima 0,00510134 ed energia interna volumetrica minima 1.040,69. Identici anche i 25 valori confrontati nell'iterazione successiva e i [bilanci](../../goal_crm6/replay/transfer.csv) del trasferimento conservativo. Lo [strict](../../goal_crm6/replay/ledger.log) ripete il fallimento su 379.341 celle, incluse 338.678 nel BL. La voce event 1 del log isolato corrisponde al secondo adattamento continuo. Il conteggio di 347.349 del lettore originale riguarda lo strato prima del moto. Rimane distinto dall'esito finale.

Per riprodurre usare il procedimento della coppia M6 con goal_crm6. Conservare il file census.inc identico al caso continuo, compresa la riga vuota finale. La successiva verifica indipendente sulle mesh pubblicate e la ripetizione del ciclo intero restano prove separate.

## Ripetibilità del ciclo dopo il controllo delle cavità

Il medesimo [script](same.sh) usa il manifest della build 11 per le coppie 6 e quello della build 12 per le coppie 7. Le destinazioni sono rispettivamente 7 e 8. Solo una cartella sorella inesistente può essere creata. Sui quattro ingressi sintetici con firme calcolate, tutti e quattro i controlli hanno lasciato il log del solver nel solo originale e copiato l'eseguibile. Respinte la seconda copia sullo stesso percorso e una sorgente con percorso relativo esterno. Le [firme](same.sha256) identificano lo script e il comparatore. La misura di ripetibilità richiede due esecuzioni complete.

## Preparazione su 12c7f76035

Eseguire su copie separate di goal_iges6 e goal_crm6, limitate ai file elencati in pin.sha256 e ai manifesti necessari. Confrontare i file di configurazione e gli ingressi dimensionali con i manifesti originali. Nel solo events.sge aggiornare il riferimento da goal_build11 a goal_build12 e la sorgente dell'eseguibile della seconda geometria da goal_iges6 a goal_iges7. Usare STUDY impostata alla nuova build con src e candidate.sha256, poi `python3 -B paired.py --sources >template.log`. Delle cinque righe cambia solo bl. Entrambi i template.log hanno impronta b76deb46e661b1d9081202952534c3f53b5bf1242d10d570f3d1bf04930d62f0. In pin.sha256 aggiornare esclusivamente events.sge e template.log conservando l'ordine.

R3. La prima generazione locale del testo ha richiesto il file build/compile_commands.json anche se il percorso --sources termina prima della compilazione. Ripristinata la lista vuota del precedente controllo locale della sorgente. Entrambe le generazioni concordano, le altre righe di pin.sha256 restano identiche. Il controllo completo sulla build di CFDHub usa obbligatoriamente il database reale e ripete il confronto delle cinque righe prima di generare l'eseguibile.
