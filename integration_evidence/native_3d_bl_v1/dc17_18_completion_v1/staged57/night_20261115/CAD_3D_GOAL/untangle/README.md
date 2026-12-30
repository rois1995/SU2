# Orientamento delle falde e delle celle di apertura

## R4 del 30 dicembre, 536195eca8

L'ultimo [trasporto](../sector/README.md) toglie l'ostacolo tangenziale su 601 di 602 lati. Una sezione composta da nodi già divisi e nodi ancora indivisi può però chiudersi anche se ciascun passo è positivo rispetto alla parete. Resta da stabilire se l'inversione è imposta dalle incidenze della sezione oppure dalla posizione scelta sul piano tangente.

Esaminati AdvanceTriangle, OuterClearance, la proiezione sui piani di separazione, l'estensione elastica, il vincolo di prima quota, la metrica di fila, la prova di trasporto, il raccordo delle sezioni e le prime inversioni. Gli indici di livello sono condivisi fra le tre colonne della faccia. Se un vertice si ferma, la stessa posizione è utilizzata a tutti i livelli successivi. La variabile fisica da spostare deve quindi appartenere al vertice della sezione, anche sulle interfacce tra falda e striscia o tra due strisce.

Sulle stesse basi, tentare di orientare simultaneamente i tetraedri su tutte le stazioni con un'unica posizione per punto. Gli spostamenti appartengono al piano tangente alla normale di avanzamento assegnata. Immobilizzare prima fila, bordi, creste indivise e colonne lontane. Mantenere tutte le profondità originali, le stesse terminazioni, il numero di vertici e gli stessi tetraedri. Verificare le facce orientate delle stelle toccate e i prodotti scalari su ogni punto. La ricerca di posizioni usa solo i determinanti, con margine per l'arrotondamento come in OuterClearance. Confrontare separatamente q, J e lunghezze a metrica immutata dopo il tentativo. Una sola inversione esclude il risultato. Una prova positiva locale richiederebbe comunque il raccordo con il volume esterno e una verifica esatta di contatto.

## Risultato del 30 dicembre su un core

Prova privata. [Controlli e calcolo](motion.log) in [24,68 s](motion.time), picco 1.525.488 KiB. Riprodurre riunendo i file elencati in [trial.sha256](../fan/trial.sha256), [programme.sha256](../sector/programme.sha256) e [trial-motion.sha256](trial-motion.sha256). Verificare [inputs.sha256](../fan/inputs.sha256) nella cartella dei checkpoint. Avviare `python3 -Bu solve.py CARTELLA` con BLAS a un thread nel launcher locale. Il controllo libero si orienta, quello immobilizzato rimane invertito. Le coordinate condivise vengono controllate ricostruendo le incidenze della prova precedente.

| Zona dopo la prima fila | Tetraedri | Inversioni iniziali | Finali | q o J | L | Unione |
|---|---:|---:|---:|---:|---:|---:|
| [M6](trial-1.csv) falde | 227.706 | 1.341 | 0 | 7.308 | 10.708 | 13.741 |
| M6 striscia | 24.180 | 2 | 0 | 2.561 | 12.039 | 12.206 |
| [CRM-HL](trial-2.csv) falde | 1.466.386 | 108 | 0 | 465 | 272.428 | 272.527 |
| CRM-HL striscia | 775.028 | 12 | 0 | 10.186 | 107.765 | 107.996 |

M6 ha richiesto 51 iterazioni su 3.671 punti mobili di 33.764 tetraedri. Le facce toccate contano 60.974 coppie interne e 2.358 esposte. Su CRM-HL bastano 11 iterazioni su 746 punti e 8.176 tetraedri, 14.530 coppie e 108 facce esposte. Scostamenti massimi lungo la normale assegnata di 1,34e−16 m e 2,27e−13 in. Restano fermi le prime stazioni e i punti vincolati. Massimo spostamento tangenziale di 4,885 e 1,028 passi locali. Non equivale a una verifica delle distanze fra le nuove sezioni.

Le inversioni si possono dunque evitare anche a incidenza invariata. Il solo segno positivo del determinante lascia celle sottilissime. Sulle strisce di CRM-HL 10.087 dei 10.186 difetti di forma si trovano nei livelli da 16 a 23, quando le nuove sezioni iniziano a separarsi. Nei livelli da 24 in poi restano 90 difetti di forma e 45.226 di lunghezza. Sulle falde di M6 1.915 celle falliscono la forma già prima del livello 16 e lì solo 36 eccedono L. Le due cause richiedono rispettivamente spazio per la nuova sezione e una base compatibile con il passo normale. Nessuna deroga. Qualità fallita su entrambi, contatti e raccordo esterno non verificati. Non trasferire al solver il solo movimento.
