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
