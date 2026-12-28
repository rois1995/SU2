# Qualità M6 dopo la crescita e la transizione esterna

## Scopo e controllo preliminare su 6f7227ccb6

La [prova sulle due basi](quality2/audit.log) ha individuato 46 celle sotto q o J in ciascuna base provvisoria. Il valore della soluzione dopo altre 500 iterazioni contiene un campo diverso da quello che ha guidato la costruzione. Per misurare il prodotto di H8 occorre leggere la metrica direttamente durante l'evento.

In CSinglezoneDriver::ComputeMetric la costruzione Mode S BL riceve il sensore privo della composizione normale degli strati. In RunLocalBL il sensore viene scalato e adattato sulla base. Dopo la crescita, la propagazione della taglia sul bordo esterno di H7 aggiorna il sensore dell'esterno prima di H8. La verifica privata misura con le stesse routine del costruttore le celle libere appena prima di H8, dopo la sua scrittura e sul bordo aggiornato dopo H9. Separa le celle che toccano la superficie esterna degli strati. Riporta q sotto 0,2, J sotto 0,05 e celle con almeno uno spigolo oltre 1,8. Il conteggio per cella evita di confondere gli spigoli replicati fra rank con spigoli distinti.

Le celle protette trasportano il sensore di parete, privo dell'altezza normale della singola riga. Usarlo direttamente per pronunciarsi su q, J e lunghezza dentro lo strato sarebbe scorretto. Lì la misura separata registra lo spostamento effettivo delle colonne, lo confronta con la progressione assegnata e distingue l'ultimo intervallo troncato dallo spessore locale. La direzione imposta da vincoli, il fattore di correzione degli spigoli e la normale geometrica restano distinti. H9 continua a verificare la prima quota fisica dopo l'aggiornamento. Questa misura della crescita lascia aperti i controlli sulla metrica composta all'interno degli strati.

La prova usa copie temporanee dei sorgenti e la stessa riga di collegamento del solver. La base v2 archiviata e gli input devono corrispondere per hash. La prova breve riparte dal primo volume senza strati e confronta i tre file geometrici restituiti con quelli del run integrato. La verifica del ciclo completo usa separatamente il solver di produzione.
