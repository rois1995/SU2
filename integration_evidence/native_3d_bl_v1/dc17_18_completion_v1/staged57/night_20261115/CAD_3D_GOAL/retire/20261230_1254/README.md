# Pulizia CFDHub del 30 dicembre 2026

**Recuperati 4,44 GiB.** Il consolidamento dei 75 duplicati ha liberato 2.171.344.896 byte netti dopo aver conteggiato i collegamenti. Il ritiro di altri 62 intermedi ha liberato 2.600.128.000 byte allocati. In totale sono 4.771.472.896 byte.

Alle 13:27 CET BeeGFS riportava 275,88 GiB su 300 per l’account, con 24,12 GiB disponibili. Alle 12:54 erano in uso 285,15 GiB. Anche le altre sessioni modificano i dati della quota condivisa. La cartella dello studio misurava 42.986.901 KiB, circa 41 GiB, al controllo finale.

Lo studio è `/global-scratch/bulk_pool/arausa/SU2_native_3d_bl_study`. I percorsi remoti della [tabella](files.tsv) sono relativi a `cases/hlpw5_cad4e_2cyc/cad8_review_1a8dc00cc2/cad9`. Il job 690177 usava `goal_crm2/replay` con i dati di 690127. Il ciclo continuo, il riavvio, i binari e le sezioni del raccordo di 690164 e 690174 sono rimasti intatti. Nessun intervento sui job.

| Stato | File | Esito |
|---|---:|---|
| shared | 75 | I due file avevano lo stesso SHA-256. Il percorso originale punta alla copia remota indicata in `retained_path`. Mantenere queste prove in sola lettura. |
| archived | 62 | Rimosse le copie remote di 2.600.111.936 byte di contenuto. Le copie locali sono verificate e disponibili nei percorsi indicati. |
| referenced | 2 | Conservare `goal_chord1/net-16.bin` per `goal_loops1` e `goal_support1`, e `goal_sheet1/early.bin` per `goal_range1`. |
| unconfirmed | 16 | Confronto non superato. Entrambi gli esemplari sono rimasti in sede. |

Per le copie condivise sono stati controllati i job, il proprietario, il percorso reale, il numero di link fisici, la firma e l’identità dei file. Il primo passaggio ha consolidato 25 file prima del timeout. Per gli altri 50 sono state riutilizzate le firme dopo aver ricontrollato dispositivo, inode, dimensione, blocchi, tempi di modifica e cambio di stato. Ogni collegamento è stato verificato sul file di destinazione. L’inventario delle 13:18 ha ritrovato tutti i 75 percorsi fra 1.664 collegamenti nelle cartelle dei dati.

Per `archived` e `referenced`, `retained_path` è relativo a [CAD_3D_GOAL](../../) sul disco locale da 4 TB. Le copie in `checkpoints/` restano fuori da Git. Per riprodurre le prove storiche usare queste copie e verificare lo SHA-256 nella tabella.

Il primo accesso per la rimozione si è interrotto al gateway. Alla ripresa, una stringa generata in modo errato ha bloccato il controllo del job prima di ogni modifica. Corretto il confronto del percorso e verificata la sintassi, sono state ricontrollate le copie locali e le firme remote, la proprietà, i job e i 1.664 collegamenti nelle cartelle dei dati. Il primo passaggio ha rimosso 47 file prima del timeout, il secondo i 15 restanti. Alle 13:27 un controllo indipendente ha confermato 62 assenze, la presenza dei due file con dipendenze e tutti i 75 collegamenti alle copie previste.
