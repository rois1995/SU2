# Qualità M6 dopo la crescita e la transizione esterna

## Scopo e controllo preliminare su 6f7227ccb6

La [prova sulle due basi](quality2/audit.log) ha individuato 46 celle sotto q o J in ciascuna base provvisoria. Il valore della soluzione dopo altre 500 iterazioni contiene un campo diverso da quello che ha guidato la costruzione. Per misurare il prodotto di H8 occorre leggere la metrica direttamente durante l'evento.

In CSinglezoneDriver::ComputeMetric la costruzione Mode S BL riceve il sensore privo della composizione normale degli strati. In RunLocalBL il sensore viene scalato e adattato sulla base. Dopo la crescita, la propagazione della taglia sul bordo esterno di H7 aggiorna il sensore dell'esterno prima di H8. La verifica privata misura con le stesse routine del costruttore le celle libere appena prima di H8, dopo la sua scrittura e sul bordo aggiornato dopo H9. Separa le celle che toccano la superficie esterna degli strati. Riporta q sotto 0,2, J sotto 0,05 e celle con almeno uno spigolo oltre 1,8. Il conteggio per cella evita di confondere gli spigoli replicati fra rank con spigoli distinti.

Le celle protette trasportano il sensore di parete, privo dell'altezza normale della singola riga. Usarlo direttamente per pronunciarsi su q, J e lunghezza dentro lo strato sarebbe scorretto. Lì la misura separata registra lo spostamento effettivo delle colonne, lo confronta con la progressione assegnata e distingue l'ultimo intervallo troncato dallo spessore locale. La direzione imposta da vincoli, il fattore di correzione degli spigoli e la normale geometrica restano distinti. H9 continua a verificare la prima quota fisica dopo l'aggiornamento. Questa misura della crescita lascia aperti i controlli sulla metrica composta all'interno degli strati.

La prova usa copie temporanee dei sorgenti e la stessa riga di collegamento del solver. La base v2 archiviata e gli input devono corrispondere per hash. La prova breve riparte dal primo volume senza strati e confronta i tre file geometrici restituiti con quelli del run integrato. La verifica del ciclo completo usa separatamente il solver di produzione.

## Qualità finale esterna fallita in 689400

La prova su sei rank parte dalla prima base v2 di [689364](angle6/inputs.sha256), M6 IGES con angolo 0°. Il solver strumentato ripete H6–H9 e una sola iterazione dopo il trasferimento. I tre file geometrici [coincidono byte per byte](dedup13.log). H9 supera 16.128 facce e la prova CAD continua passa. Questi risultati coesistono con una violazione di qualità già presente nella mesh precedente alla modifica di memoria. Il primo caso sul [rank 0](h8observer1/exterior-0.txt) è la cella 418, con q 0,63840, J 0,32256 e L 4,270325135994135 contro 1,8. I tre valori rimangono identici prima di H8, dopo H8 e alla fine.

| [Stato](h8observer1/audit.log) | Tetraedri esterni | q o J insufficiente | Almeno una L sopra 1,8 | Entrambi |
|---|---:|---:|---:|---:|
| Dopo crescita e propagazione della taglia | 215.411 | 4.946 | 114.411 | 4.808 |
| Dopo H8 e anche dopo refresh | 544.389 | 10.058 | 178.260 | 9.851 |
| Di cui a contatto con almeno un vertice del fronte | 121.060 | 7.629 | 108.096 | 7.621 |

Sul prodotto finale esterno 178.467 celle violano almeno un criterio. Il minimo q è 0,01146 nella cella 2543221, il minimo J è 0,00087218 nella 2700772, il massimo L è 29,576 nella 308196. I 1.645.164 tetraedri protetti sono contabilizzati separatamente. Dei 277.628 incrementi di colonna, 4.207 raggiungono il limite locale di spessore. Lo scarto vettoriale massimo rispetto al passo direzionale previsto con troncamento e fattore di correzione è 7,46e-11 in unità di passo. La proiezione normale in unità di passo geometrico non troncato è nell'intervallo 0,2501–1,4527. Resta da verificare la qualità metrica dentro gli strati.

La lettura di NativeRemeshRun.inc mostra che dopo il movimento della superficie la taglia normale dell'ultimo strato viene propagata anche alle direzioni tangenziali. Il costruttore H8 lavora senza scambio di proprietà. In CNativeLocalCore3DMesh.cpp le facce aperte prive di entità fisica bloccano i vertici e la stella di un bordo bloccato non può essere divisa. Il conteggio per cella da solo non identifica gli spigoli effettivamente bloccati. Serve distinguere le interfacce col volume protetto dalle partizioni, confrontando gli stessi spigoli prima e dopo l'imposizione della taglia. Nessun criterio di accettazione è cambiato.
