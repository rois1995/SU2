# Spostamento simultaneo di stelle adiacenti

## Scopo e verifica delle fonti su 3b07ead7e2

In 690424 dopo quattro passate sui singoli vertici rimangono 133 e 41 forme sotto un quarto dei minimi originali. Nel controllo 690431 di CRM-HL la ridistribuzione passa da 21.755 a 13.621 forme gravi senza alcun ritiro delle aperture. Cambiare l'ordine di rilascio non offre una soluzione a queste celle. Sulle stelle di 690424 verificare se i gradi di libertà tangenziali consentono di recuperare una parte significativa degli scarti soltanto coordinando più vertici. La prova inizia sui punti già ottimizzati della versione pubblicata. Non riguarda la fattibilità del movimento partendo dai punti precedenti la ridistribuzione.

Rivisti ImproveBLQuality, Survey, Route, Color, Move, Evaluate, Preserves, LinearizeMetricShape e NodalEdgeLength, il vincolo al piano, il controllo H9, i raggi su ogni livello e la distribuzione degli incidenti. Il calcolo attuale assembla un sistema 3×3 per singolo vertice. Un passo che accorci un bordo lungo può peggiorare quello accanto o la forma sulla stella condivisa. La stella vicina può avere uno spostamento compatibile se si calcolano e provano i passi insieme. Il test indipendente deve poter smentire questa ipotesi.

Ricostruire gli assi con le tabelle sectors e arcs per le colonne divise. Preservare tutti i punti fisici, la prima riga, gli apici interni e le correzioni delle quote. I movimenti esterni hanno tre gradi di libertà. Nello strato il piano tangente ne lascia due, un punto con assi incompatibili rimane fisso. Non ammettere cambi di triangolazione né cambi dei tensori di giudizio. Usare l'intera stella su tutti i proprietari per ogni punto candidato. Le stelle salvate includono gli estremi delle celle gravi. Classificare per strato ordinario, striscia di apertura, terminazione, ultima fila, raccordo ed esterno. Conservare limiti, conteggi ed estremi per gruppo, verificare gli orientamenti esatti, lo spazio fisico e la proiezione delle quote. Gli spostamenti di prova sono limitati rispetto alla configurazione finale salvata. Restano da verificare sullo stato iniziale in caso di esito utile.

Confrontare la direzione calcolata ignorando i termini misti tra vertici e la soluzione accoppiata sullo stesso dominio, con gli stessi vincoli e prove di ammissione. In assenza di un vantaggio sulle forme gravi in entrambi gli eventi, evitare un nuovo ramo nel codice produttivo. Non estrapolare i risultati a CRM-HL senza misure su quel caso.

## Direzione di discesa e confronto privato su M6

[block.py](block.py) ripete il calcolo di q, J e L dai tensori di giudizio di ciascuna cella. Nessuna decisione diversa sulle 12.489 e 12.284 celle scartate coperte dai file delle stelle. La prova usa tutte le celle incidenti ai vertici dei 133 e 41 tetraedri gravi. Rimangono mobili rispettivamente 164 vertici su 187 e 44 su 72, in 7 e 8 componenti. I punti intermedi delle riconnessioni sono tenuti fissi cautelativamente. Non si può ricostruire il margine residuo di ogni movimento rispetto al punto precedente la prima passata con le sole coordinate pubblicate. La prova riparte da queste ultime. Non produce una nuova mesh.

Per il costo della produzione, metà della somma dei quadrati degli scarti logaritmici positivi, confrontare con quattro passi le equazioni normali di Gauss-Newton complete e quelle a blocchi diagonali. Coordinate tangenziali in unità di raggio locale, regolarizzazione unitaria. I movimenti di tutti i vertici della componente avvengono insieme. Per gruppo devono conservarsi o migliorare i sette conteggi e i tre estremi. Ogni tentativo verifica la quota normale, le corde, il raggio e la distanza fisica minima, con orientazione e confronto finale della distanza anche su interi. Il limite esterno è 0,004 con fattore 5 in NativeRemeshRun. Si controllano gli orientamenti della configurazione finale di ogni passo. Nessuna prova globale delle intersezioni per queste alternative private.

Poiché il controllo a posteriori dei conteggi e degli estremi domina i rifiuti, includere nel confronto anche una direzione che diminuisca contemporaneamente costo ed estremi attivi. Nella norma del sistema si cerca la combinazione convessa di norma minima dei gradienti normalizzati delle misure mobili. Il suo opposto deve avere prodotto scalare negativo con tutti i gradienti considerati. La lunghezza tiene conto della curvatura del costo, con un unico fattore per mantenere la direzione. Controlli del gradiente per differenze centrate e di due coni di discesa di cui uno vuoto. Le due serie di controllo della prima esecuzione sono identiche riga per riga dopo l'inclusione di questa variante.

| Metodo | E1 gravi | E1 strict sulle 2.425 celle | E2 gravi | E2 strict sulle 1.102 celle |
|---|---:|---:|---:|---:|
| 690424 | 133 | 1.170 | 41 | 531 |
| Blocchi diagonali | 118 | 1.170 | 41 | 531 |
| Sistema completo | 118 | 1.170 | 41 | 531 |
| Discesa comune a blocchi | 124 | 1.170 | 40 | 528 |
| Discesa comune completa | 125 | 1.170 | 40 | 528 |

[Evento 1](blocks-1.csv), [evento 2](blocks-2.csv). Il miglioramento di 15 forme gravi viene interamente da una sola componente con 54 vertici mobili. Nessuno dei due sistemi riduce le code oltre 4. La discesa con gli estremi attivi accetta più passi, ma recupera una sola forma grave in E2. L'accoppiamento non offre vantaggi rispetto ai blocchi diagonali sugli stessi punti. Escludere la modifica del protocollo MPI per assemblare questi sistemi. Nessun cambiamento produttivo o dei criteri, nessuna estrapolazione a CRM-HL.

Per ripetere, raccogliere in una cartella i quattro moduli indicati in [check.sha256](check.sha256) da [equilibrium](../equilibrium/), [roof](../termination/roof/) e [goal_iges6](../../goal_iges6/) con lo script. Usare i file firmati del caso 690424 con i due manifesti event-1.sha256 ed event-2.sha256 nella sua cartella. Passare alla prova il percorso della cartella del caso e il numero di evento. I log conservano il calcolo e i contatori. Su un core locale con Python 3.12.14, 3,18 e 2,47 s, picchi 110.784 e 117.468 KiB. Non includere nel costo di costruzione della mesh.
