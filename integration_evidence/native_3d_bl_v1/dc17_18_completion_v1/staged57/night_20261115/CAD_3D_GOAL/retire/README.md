# Archiviazione del 30 dicembre, 06:09 CET

I [cinque file](old.sha256) sono in `checkpoints/` sul disco locale da 4 TB. Le firme derivano da goal_terminal1/hlp2/band.sha256, goal_heights1/field/outputs.sha256, goal_heights1/second/outputs.sha256 e goal_pair2/results.sha256. [Verifica delle copie](copy.log), [job proprietari](owned.sha256) e [controllo dei file e dei collegamenti](verified.log). Riletti i cinque hash su entrambi gli host immediatamente prima della [rimozione su CFDHub](retired.log), 1.479.971.112 byte. La quota BeeGFS al momento della rimozione non ne riflette ancora l'intero effetto. Resta in sede la base fixed/after_h9.bin di 689547, usata direttamente anche nella prova equivalent. Gli archivi dei risultati dei tre job vanno verificati includendo le cinque copie locali.

## 30 dicembre, 07:02 CET

Altri dieci intermedi M6, 1.922.271.752 byte. Per ciascuno dei job 689564, 689585, 689622, 689653 e 689743 sono ora in `checkpoints/goal_*/first/` i due file after_h9.bin e front-protected.bin. Le [firme](first.sha256) seguono i rispettivi first/outputs.sha256. [Copie locali](first-copy.log) su disco da 4 TB verificate due volte, ultima verifica immediatamente prima del ritiro. [File dei job](first-owned.sha256), [controllo](first-check.py) di percorso, proprietà, hash e collegamenti, [elenco verificato](first-verified.log), [rimozione](first-retired.log). Lasciato sul cluster il file input.bin di goal_coordinate3, ancora usato tramite tre collegamenti. La quota letta subito dopo non registra ancora il recupero.

## 30 dicembre, 07:54 CET

I [dati di partenza](parents.sha256) del riavvio 690085 erano stati copiati in una cartella indipendente prima del lancio. Dopo l'uscita dallo scheduler e la verifica dei risultati, sono stati controllati i nomi, i due job, la proprietà e le firme dei due esemplari di ciascun ingresso di grandi dimensioni e dei sei campioni di parete. [Inventario](donor-verified.log) e [condivisione](donor-shared.log) di 2.452.544.701 byte con i file di origine. Il [programma](donor.py) ha sostituito ogni duplicato con un collegamento relativo e verificato le firme anche nella nuova disposizione. Quota rilevata 277,47 GiB su 300 GiB. La mesh prodotta dal secondo evento, il suo restart, la nuova base, le misure e i file di ricostruzione rimangono in sede. Conservare la mesh di uscita del primo evento di goal_crm1, i relativi file .native_ref e .native_bl_base, il restart e le sei sequenze height-2-*.bin. Per nuove ripartenze creare una cartella nuova e copiare i file materialmente come in isolate.sh.

## 30 dicembre, 08:40 CET

[Verifica](overlaid-check.log) e [consolidamento](overlaid-shared.log) di quattro copie identiche. Le basi osservate del primo evento di 690043 e 690061 sono ora collegamenti relativi ai rispettivi file consegnati dal solver. I due piani da disco di 690092 puntano alla copia memory.bin. [Controllo](overlaid.py) su coda, identità dell'utente, firme iniziali e finali. Risparmiati 350.988.888 byte. Restano disponibili tutti i percorsi di lettura. Non riutilizzare queste directory per scrivere nuovi risultati.

## 30 dicembre, 08:50 CET

I [due pre-BL superati](overlaid.sha256) di 689657 e 689810 restano sul disco locale da 4 TB in checkpoints/. [Firme locali](base-local.log) e [controllo](base-check.py) delle firme remote, del proprietario, di qstat e delle dipendenze su tutti i collegamenti in 153 directory dello studio. [Liberati 531.835.416 byte](base-retired.log). Il checkpoint 689651 è rimasto al suo posto.

## 30 dicembre, 09:40 CET

Copiati [16 risultati](batch.sha256) in `checkpoints/` sul disco locale. [Controllo di proprietà e collegamenti](batch-check.py), [inventario](batch-check.log), [copia e firme](batch-copy.log) e [ricontrollo prima della rimozione](batch-retired.log). Su CFDHub ritirati 15 file superati di 690012, 690084, 689640, 689881 e 689628, per 2.191.419.171 byte. Le riproduzioni storiche possono ripristinarli dai percorsi omonimi sotto checkpoints verificando batch.sha256. Lasciato sulla macchina anche goal_fresh2/prebl.bin, elencato negli ingressi di 689859, 689881 e 689921. Gli alias verso goal_qualified1 usati da goal_terminal1 e i file che li servono non sono stati toccati.

### Coppia IGES 690113 e 690123

[Confronto preliminare](goal_iges2-copies.log) e [consolidamento](goal_iges2-shared.log) di 22 copie per 1.016.283.470 byte. [paired.py](paired.py) controlla che entrambi i job siano terminati, che esistano i registri di accounting, che gli hash dei manifest siano quelli salvati e che origine e doppione siano file ordinari dell'utente senza alias. Sostituisce solo i doppioni firmati con link relativi agli originali del ciclo continuo e verifica tutte le firme alla fine. Ingressi, target, soluzione, entrambi gli eventi e percorsi per i lettori restano disponibili. Non eliminare gli originali con utenti in replay.

Il 30 dicembre, verificati gli esiti di 689992, 689994, 690061, 690085, 690162 e 690164. Il [controllo](checkpoint.py) e il [confronto in sola lettura](checkpoint-copies.log) precedono la [condivisione di sei copie](checkpoint-shared.log) per 580.927.606 byte. I quattro ingressi della ripartenza NativeMapped sono identici ai quattro risultati del primo evento. La base pre-BL pubblicata da 690085 coincide con prebl-2.bin di 690061, anche se le mesh finali sono diverse. La prima sezione di 690162 è identica alla sezione firmata della prova successiva. Rimangono invariati i percorsi, le origini e le prove dei fallimenti.

### Celle fuori soglia di 690239

Il controllo iniziale ha rilevato che goal_reconcile1 legge direttamente quattro directory di goal_sections1. Nessuna rimozione in questi percorsi né in goal_integral2, usato da goal_panels1. Per i tre eventi completi di 690239, [18 file](sections/files.sha256) failed-0…5.bin da 213.862.888 byte sono ora in checkpoints/goal_fans1 sul disco locale. I sostituti sono stati verificati con [sha256sum](sections/local.log) prima della [rimozione su CFDHub](sections/retired.log), dopo due controlli di firme e collegamenti. Per rieseguire la sola analisi di gravità, ripristinare i file nella stessa posizione relativa dell'elenco. Restano nel cluster i volumi, le celle a contatto col fronte, i dati dei vincoli, il fallimento di CRM-HL E2, gli ingressi della prova di riconnessione e i resoconti firmati. Il controllo raw.sha256 completo richiede il ripristino. Le verifiche di verified.sha256 e delle celle usate dalla prova di raccordo restano autonome.

### Sezioni superate di 690263 e 690273

Il 30 dicembre alle 19:04 CET sono stati [ritirati 112 file](adaptive/retired.log), 1.958.480.928 byte. La quota dell'account dopo il ritiro era 265,00 GiB su 300. [Elenco e firme](adaptive/files.sha256) relativi a checkpoints/ sul disco locale da 4 TB. Le [copie](adaptive/copy.log) sono state [verificate](adaptive/local.log) prima e dopo il ritiro. Per ricalcolare i vecchi raw.sha256 ripristinare questi file nei medesimi percorsi sotto cad9. Le firme di verified.sha256 restano consultabili direttamente sul cluster.

Confermati gli esiti dei job [690263](../goal_fans2/account.log) e [690273](../goal_fans3/account.log). Rimangono sul cluster tutti i dati letti da [690283](../front/integration/clear.sge), compresi after e fringe di 690273, i frame di entrambi i job, le stelle, il fallimento di CRM-HL E2, la traiettoria di crescita e le valutazioni per zona. Il calcolo 690290 usa una cartella separata. Il ritiro riguarda solo gli intermedi riproducibili di sette costruzioni private completate.

R3. Il primo invio della verifica attraverso due interpretazioni della shell ha trasformato il separatore di find in un byte nullo nel comando. I [112 hash](adaptive/names.log) coincidevano ma il controllo dei collegamenti non era stato eseguito. Nessuna rimozione in quel passaggio. Trasmettendo lo script tramite ingresso standard, [inventory.py](adaptive/inventory.py) ha controllato firme, processi, percorsi, proprietà e [2.858 collegamenti in 175 cartelle](adaptive/checked.log), poi li ha ricontrollati prima del ritiro. L'elenco iniziale coincide col finale.

## Riprese della candidata edd95ec9fd

Dopo la chiusura dei due job di ciascuna coppia e dopo il confronto integrale, [M6](goal_iges3-shared.log) e [HLPW5](goal_crm3-shared.log) condividono rispettivamente 32 e 31 file identici con il ciclo continuo. Confronto di dimensioni e SHA256 prima della sostituzione con collegamenti relativi e verifica dei manifesti dopo il consolidamento. Liberati 1.032.415.022 e 7.303.926.413 byte. Entrambe le directory continue sono dipendenze dei risultati di ripresa e restano disponibili. Quota utente osservata al termine 265,54 GiB su 300.

## Copie temporanee del PC, 30 dicembre

Rilasciati 8.427.543.031 byte in 116 copie di transito nella directory temporanea locale della sessione. [Verifica](tmp-duplicates.py) con un solo core riservato. Sono state escluse le cartelle raggiunte mediante collegamenti simbolici. Prima di ogni rimozione sono stati confrontati tutti i byte, dimensioni, identità dei file e stato prima e dopo il confronto. I corrispondenti checkpoint su disco da 4 TB restano intatti. [Elenco dei riscontri](tmp-duplicates.log). Spazio libero osservato sul filesystem temporaneo da 6,1 a 14 GiB. La quota CFDHub è indipendente.

## 31 dicembre, uscita isolata 690085

[Inventario](resume/files.sha256) del target, dei risultati volumetrici e di superficie del vecchio riavvio. 690085 e il controllo del file pubblicato 690099 risultano conclusi. La mesh serve per riprodurre [690099](../goal_tets1/meshes.sha256). I riferimenti, gli input e i log sono conservati. I file grandi sono in `checkpoints/goal_resume1/replay` sul disco locale da 4 TB. La base senza BL condivisa con goal_crm1 è rimasta sul cluster.

3.515.463.724 byte trasferiti a 27 MB/s, CPU locale 16% su un core, [confronto dei sei hash](resume/local.log) inclusa la superficie già presente. Verifiche su tutta la cartella di studio prima e dopo la copia, comprendenti 3.942 collegamenti. [Ritiro](resume/retired.log) di 3.602.488.046 byte senza alterare gli altri file. La quota riguarda tutto l'utente e viene aggiornata in differita.

Per riprodurre il controllo 690099, dalla cartella CAD_3D_GOAL verificare le firme e ricopiare i sei file nella cartella cad9 indicata da `RC`. Non sovrascrivere eventuali altri dati nel frattempo comparsi. Verificare anche la mesh d'ingresso dal controllo 690099.

```bash
(cd checkpoints && sha256sum --quiet -c ../retire/resume/files.sha256)
rsync -rt --ignore-existing --files-from=retire/resume/files.txt checkpoints/ "nodevg-a-1_:$RC/"
ssh nodevg-a-1_ "cd '$RC' && sha256sum --quiet -c -" <retire/resume/files.sha256
```

### Coppia M6 690410 e 690414

Atteso l'esito di 690417 che utilizzava la prima base. [Inventario](goal_iges5-copies.log) e [consolidamento](goal_iges5-shared.log) di 39 file identici per 1.058.813.227 byte. Verificate le firme degli ingressi, delle uscite continue e da disco e la corrispondenza delle due anomalie riprodotte, quote e strict. Quota utente letta dopo la verifica 262,92 GiB su 300. Il delta di quota comprende anche altre attività.

## 31 dicembre, 01:43 CET

[Ricerca delle dipendenze](winter/links.log) estesa a 4.069 collegamenti su tutto lo studio. Nove file di sedici hanno dipendenze attive. Conservati inoltre goal_fans3 per il controllo dei conflitti e goal_traceends2 per gli esperimenti sulla parete. I cinque [intermedi superati](winter/subset.sha256) sono in checkpoints sul disco locale. Due copie esistevano già. Gli altri 1.037.936.942 byte sono stati [trasferiti](winter/copy.log) in 52,56 s, con il 14% di un core e banda limitata. [Verifica delle copie](winter/local.log), [controllo iniziale](winter/checked.log), [verifica ripetuta e ritiro](winter/retired.log) di 1.569.741.926 byte. Quota osservata subito dopo pari a 264,22 GiB su 300 per l'intero account. Dimensione, proprietario, firme, inode e dipendenze verificati prima del ritiro.

Per riprodurre le vecchie elaborazioni su disco, incluso il controllo di sections.sha256 di goal_capvol2, ripristinare i file necessari in cad9 con gli stessi nomi. Dalla cartella CAD_3D_GOAL usare RC impostata alla cartella di studio cad9.

```bash
(cd checkpoints && sha256sum --quiet -c ../retire/winter/subset.sha256)
rsync -rt --ignore-existing --files-from=retire/winter/subset.txt checkpoints/ "nodevg-a-1_:$RC/"
ssh nodevg-a-1_ "cd '$RC' && sha256sum --quiet -c -" <retire/winter/subset.sha256
```

## Coppia M6 690424 e 690430, 31 dicembre

Dopo la verifica degli esiti e la chiusura dei due job, [inventario](goal_iges6-copies.log) e [consolidamento](goal_iges6-shared.log) di 41 copie identiche, 1.059.955.465 byte. Il controllo di [paired.py](paired.py) include anche le tabelle di archi e aperture e l'identità dell'esito strict fra eventi corrispondenti. Conservare le due directory insieme, anche per leggere ogni firma dopo la sostituzione con collegamenti relativi. Quota utente osservata prima del successivo invio 263,37 GiB su 300 GiB.

## Coppia CRM-HL 690434 e 690442, 31 dicembre

[Inventario](goal_crm6-copies.log) e [consolidamento](goal_crm6-shared.log) di 40 copie identiche per 7.633.649.976 byte dopo la chiusura dei due job. I confronti delle firme e delle dipendenze hanno preceduto la sostituzione con collegamenti relativi e la verifica integrale dei manifesti. Quota utente osservata alla fine 272,75 GiB su 300 GiB. La directory della ripresa dipende ora dalla directory continua. Conservare la coppia insieme.

## Prove precedenti all'uso del lettore pubblico su CRM-HL, 31 dicembre

[Archivio su un core](history/README.md) per le mesh e le soluzioni di 690127 e 690290 riusate nelle due ripartenze. Otto file compressi sul PC per circa 5,0 GiB con firme decompresse identiche e otto collegamenti relativi ricostruibili. Dopo il secondo controllo delle firme sul PC e sul cluster e la verifica dei 4.294 collegamenti, liberati 10.021.435.517 byte. Quota personale 265,24 GiB su 300 prima della [build 12](../goal_build12/load.log).
