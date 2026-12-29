# Termine della crescita in presenza di colonne disuguali

R4 del 29 dicembre, 07090eb84b. Il [confronto per triangolo](partition.awk) va eseguito sui due file quality-step.csv e wall-step.csv di 689898 in quest'ordine. [Gruppi disgiunti](partition.log). Su 20.902 basi, le 1.781 con L di interfaccia oltre 1,8 raccolgono 11.768 difetti interni. Su 973 di queste nessuna colonna perde un passo intero rispetto al piano. Altre 3.881 hanno dislivelli fra estremi maggiori di un passo terminale e raccolgono 19.215 difetti. Fra le 14.590 basi con lato minimo almeno 0,2 e senza le due condizioni precedenti ne restano 1.524. Le classi di lunghezza minima servono solo per leggere i risultati.

Controllati il piano locale di BuildBLWallFrame, il limite geometrico di spessore, lo stesso ordine per tutte le facce di Advance, la legge di crescita, le due costruzioni di tetraedri, la condivisione delle normali e dei sensori iniziali e lo stato consegnato a H8. Un limite fisso alla differenza di indice come in 689622 propaga la riduzione di spessore su un'intera zona, senza garantire continuità in distanza. In 689893 l'angolo del fronte, il dislivello e l'ultima taglia agiscono insieme. Non modificare la normale di progetto, la metrica o le quote in funzione della mesh uscita.

Prima della crescita ordinare le colonne per quota fisica disponibile. Controllare i collegamenti con le colonne già concluse usando entrambe le taglie di transizione e la metrica normale di ogni triangolo al passo di chiusura. Se un collegamento supera la lunghezza ammessa, cercare il più alto termine della sequenza originale che ripristina la conformità senza introdurre nuovi superamenti nei lati vicini già controllati. Se nessuna scelta migliora il vincolo lasciare il piano originario. Nessuna modifica alle quote, nessun passo parziale aggiuntivo, nessuna misura di q o J durante la costruzione. Mantenere il limite t_loc anche per misurare la copertura rispetto alla domanda originale. Conservare il trattamento di simmetria, contatto, rapporto minimo di altezza dei tetraedri esterni e il campo di altezze delle due prove già eseguite.

La verifica parte da base/prebl.bin del job 689893 con le stesse sei proprietà, geometria e sorgenti. Ricostruire colonne e avanzamenti esatti, ripetere H9 e H8, confrontare con 689893 sia la parte interna sia quella esterna, le quote e gli spessori. Una riduzione del solo numero di strati o il trasferimento dei difetti fra i due lati non convalida il metodo. La prova non copre la correzione delle basi troppo corte.

[Proposta](limits.inc) e [lancio](exits.sge). Il punto fisso e i raggi della colonna non cambiano. L'ordine usa la distanza, con identificatore locale replicato in caso di parità. Si esaminano i triangoli su tutti i lati già chiusi e si conserva il termine più alto, non inferiore alla quota corrente, che ripara il lato e non peggiora quelli già valutati oltre soglia. Restano possibili violazioni. La norma di progetto e il tensore tangenziale restano quelli iniziali. Il limite alla lunghezza è valutato con l'integrale P1 mediante NodalEdgeLength. Il contributo di H8 è sommato alla richiesta della riga, con i due vincoli calcolati indipendentemente sul medesimo tensore. La propagazione del controllo comune si valuta nel vero H8. Riutilizzare le dipendenze sigillate di balance con le [firme](pin.sha256). Solo assemblaggio finora.

## 689903, 29 dicembre, prova privata respinta

[Controllo](../goal_exits1/compare.log), [colonne](../goal_exits1/exits.csv), [strati](../goal_exits1/layers-step.csv), [verifica](../goal_exits1/verify.log). SGE 0. La parete, le altezze e i raggi sono quelli di 689893. I sei processi confermano H9 su 20.902 triangoli con rapporti 0,914634–1,079963. Restano 1.334 insuccessi nella prima fila. R5, prima modifica sulla colonna 68 da 35 a 33 passi, 6,279 a 4,575 mm. Sul triangolo 68–17815–64461 il salto in passi finali passa da 3,27 a 0,92 ma la lunghezza massima sul fronte cresce da 1,245 a 1,567. A parità di tensore di fondo il passo terminale ridotto richiede una transizione normale più stretta. Il controllo locale del lato non protegge tutti i salti di quota ai vertici adiacenti e le diagonali di raccordo all'esterno.

| Misura sullo stesso volume | 689893 | 689903 |
|---|---:|---:|
| Passi effettivi |351402|340094|
| Frazione di spessore p10 e mediana |0,9523 e 1|0,4668 e 0,9642|
| Triangoli con lunghezza di interfaccia oltre 1,8 |1781|1613|
| Triangoli con salto oltre un passo |5284|7078|
| Difetti interni su basi con lato lungo al fronte |11768|8297|
| Difetti su altre basi con salto oltre un passo |19215|16740|
| Difetti interni sotto le altre basi |8298|8274|
| Totale interno con metrica di riga |39281/2084791|33311/2016705|
| Totale esterno dopo H8 |9054/259136|10183/282724|

Somme per terna orientata sulle colonne a,b,c di quality-step.csv dei job 689898 e 689903, classificate con Linterface e jump in wall-step.csv. I 4507 accorciamenti pianificati si traducono in 4183 riduzioni e 266 recuperi di quota rispetto al controllo. Il beneficio interno si paga con perdita di spessore e degrado esterno, pur con una riduzione del totale da 48335 a 43494. Abbandonata questa proposta, mai applicata al solver. Proseguire con lo spessore pieno e il vincolo sulla parete.
