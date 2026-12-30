# Pulizia CFDHub del 30 dicembre 2026

**Recuperati 2,02 GiB.** I 75 duplicati di prove concluse occupavano 2.171.367.093 byte di contenuto. La differenza fra i blocchi allocati ai file e quelli dei collegamenti relativi è di 2.171.344.896 byte. La quota BeeGFS dell’account era 285,15 GiB su 300 alle 12:54 CET. La connessione successiva all’inventario dei collegamenti è stata respinta dal gateway. Nessuna lettura della quota finale.

Lo studio è `/global-scratch/bulk_pool/arausa/SU2_native_3d_bl_study`. I percorsi remoti della [tabella](files.tsv) sono relativi a `cases/hlpw5_cad4e_2cyc/cad8_review_1a8dc00cc2/cad9`. Il job 690177 usava `goal_crm2/replay` con i dati di 690127. Il ciclo continuo, il riavvio, i binari e le sezioni del raccordo di 690164 e 690174 sono rimasti intatti. Nessun intervento sui job.

| Stato | File | Esito |
|---|---:|---|
| shared | 75 | I due file avevano lo stesso SHA-256. Il percorso originale punta alla copia remota indicata in `retained_path`. Mantenere queste prove in sola lettura. |
| pending | 62 | Copia locale verificata, 2.600.111.936 byte ancora su CFDHub. Il gateway ha interrotto la connessione prima dell’esecuzione della rimozione. |
| referenced | 2 | Conservare `goal_chord1/net-16.bin` per `goal_loops1` e `goal_support1`, e `goal_sheet1/early.bin` per `goal_range1`. |
| unconfirmed | 16 | Confronto non superato. Entrambi gli esemplari sono rimasti in sede. |

Per le copie condivise sono stati controllati i job, il proprietario, il percorso reale, il numero di link fisici, la firma e l’identità dei file. Il primo passaggio ha consolidato 25 file prima del timeout. Per gli altri 50 sono state riutilizzate le firme dopo aver ricontrollato dispositivo, inode, dimensione, blocchi, tempi di modifica e cambio di stato. Ogni collegamento è stato verificato sul file di destinazione. L’inventario delle 13:18 ha ritrovato tutti i 75 percorsi fra 1.664 collegamenti nelle cartelle dei dati.

Per `pending` e `referenced`, `retained_path` è relativo a [CAD_3D_GOAL](../../) sul disco locale da 4 TB. Le copie in `checkpoints/` restano fuori da Git. Le firme locali e remote coincidono. Prima di ritirare qualsiasi copia ancora presente, ricontrollare i job, gli utilizzatori, i collegamenti e gli hash delle due copie. La tabella documenta lo stato osservato e non esegue cancellazioni.
