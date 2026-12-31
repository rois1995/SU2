# Sensibilità del gradiente alle perturbazioni dei valori nodali

## Domanda e verifica delle fonti su 3b07ead7e2

Una cella anisotropa con angolo solido fisico molto piccolo può trovarsi in una stella ben disposta. Sulla mesh di 690424 rimangono 133 e 41 violazioni gravi di forma e 1.257 e 532 di L oltre 4. In che misura il loro contesto locale amplifica una perturbazione dei campi rispetto a una ricostruzione lineare sugli stessi punti? Verificarlo prima sulle stelle complete firmate senza alcun altro passo del solver. Solo se la misura distingue configurazioni di interesse estenderla ai punti interni delle quattro mesh pubblicate, nello stesso esame indipendente già previsto.

In entrambi i run.cfg la ricostruzione è GREEN_GAUSS. Rivisti CFVMFlowSolverBase.inl, computeGradientsGreenGauss.hpp, correctGradientsSymmetry, CPhysicalGeometry::SetControlVolume e CEdge::SetNodes_Coord. Per la ricostruzione ordinaria dei campi primitivi simplexRecovery è falso. Non confondere la procedura opzionale di recupero per il calcolo di Hessiani con il calcolo di flusso. In una stella completamente interna e senza periodicità, la colonna del gradiente per il vicino j del punto i è l'area vettoriale orientata del lato duale divisa per due volte il volume duale in i. Nessun termine di parete. Escludere tutti i vertici su superfici fisiche, compresa la simmetria.

In un tetraedro di volume V il contributo al volume duale è V/4. I due triangoli tra centro del lato, centri delle facce e baricentro del tetraedro danno insieme il vettore V(∇Nⱼ − ∇Nᵢ)/4 con N le coordinate baricentriche. Sommando sulle celle, il coefficiente del nodo centrale è l'opposto della somma degli altri, nullo nel continuo geometrico. Su una stella interna completa l'operatore riproduce gli affini. Verificare su orientazioni permutate e per integrazione diretta delle superfici duali.

## Confronto

Sia X la matrice delle coordinate di centro e vicini, con media sottratta. Sia B la matrice 3 × n del gradiente. Si misura la norma spettrale di XB. Il prodotto rappresenta le variazioni lineari ricostruite sulle stesse coordinate centrate a partire da un errore unitario sui dati. La stima ai minimi quadrati non pesati sugli stessi nodi dà una proiezione ortogonale di norma 1. Una ricostruzione esatta sugli affini dà una proiezione eventualmente obliqua, di norma almeno 1. Un cambio di coordinate lineare invertibile moltiplica X a destra per la matrice di cambio e B a sinistra per la sua inversa. La misura è quindi insensibile allo schiacciamento uniforme dello strato e alla scelta delle unità di lunghezza. Controllare l'errore di riproduzione delle costanti e dei campi lineari insieme alla norma. Il rapporto misura una sensibilità nel caso peggiore, non un errore CFD osservato, un condizionamento della matrice ILU o una stima del carico aerodinamico. Non fissare una soglia di accettazione a partire da questa sola misura.

## Illustrazione sui dati firmati del caso M6

[Controllo in Python](stencil.py) con gli stessi moduli e i manifesti di [front/blocks](../../front/blocks/). Tre direzioni cartesiane con due vicini opposti ciascuna e otto tetraedri danno un rapporto 1. Spostando il vicino in direzione x positiva a distanza a e lasciando l'altro a distanza 1, la sola componente x diventa la differenza divisa per 1+a. Il rapporto è la radice di 2·(1+a²−(a−1)²/7) divisa per 1+a. Verifica anche dopo una trasformazione con taglio, spessore relativo 10⁻⁵, traslazione e inversione dell'ordine degli assi locali. Confronto indipendente della matrice del gradiente ottenuta dalle facce elementari e dai cofattori in tutti gli intorni salvati. Verifica della norma anche tramite fattorizzazione QR e coordinate ortonormali. Picchi di errore nella riproduzione affine 1,13·10⁻¹³ e 4,68·10⁻¹⁴. I dati sono selezionati tra i vertici delle celle gravi e gli estremi inferiori dei collegamenti troppo lunghi tra quote non consecutive. Le categorie sono sovrapposte.

| Evento | Nodi interni osservati | Esclusi sul bordo | Gruppo | Nodi | Mediana | P95 | P99 | Max |
|---|---:|---:|---|---:|---:|---:|---:|---:|
| [E1](gain-1.csv) | 866 | 19 | Forma grave BL | 129 | 3,02 | 20,89 | 28,83 | 31,47 |
| E1 | | | Forma grave esterna | 59 | 1,82 | 3,31 | 4,02 | 4,17 |
| E1 | | | L oltre 4 | 328 | 1,67 | 2,40 | 3,83 | 4,84 |
| [E2](gain-2.csv) | 785 | 20 | Forma grave BL | 39 | 2,56 | 12,08 | 14,50 | 15,76 |
| E2 | | | Forma grave esterna | 14 | 1,51 | 2,73 | 2,75 | 2,76 |
| E2 | | | L oltre 4 | 124 | 1,72 | 2,10 | 3,49 | 5,03 |

Picchi vicino alla tip nei due eventi. Lo studio della [forma adimensionalizzata localmente](../stations/README.md) non esclude un problema della ricostruzione nei pressi di superfici curve. Anche in uno strato regolare, le diverse inclinazioni dei pannelli adiacenti possono produrre spostamenti normali superiori alla prima altezza locale. Occorre la distribuzione completa per confrontare i difetti con zone vicine dove le soglie originali sono rispettate. Su un core i due calcoli sono durati 8,86 e 8,33 s con 93.196 e 99.848 KiB.

[Verifica sulle mesh complete](green.inc) incorporata in [assemble.py](../../publication/joint/assemble.py) per l'esame indipendente delle quattro pubblicazioni. Selezionare i punti di bordo solo da facce fisiche. Verificare sempre presenza e unicità dei punti e delle celle respinte nei file effettivi. La classe only_mild_diagonals richiede che tutti i rifiuti incidenti al nodo siano dovuti esclusivamente a diagonali fra due quote consecutive con L al massimo 1,9. L'isolamento di una regione connessa è misurato separatamente nei file quality. Il gruppo near_severe_clear richiede che il punto sia adiacente a un vertice di una cella grave e che nessuna cella incidente al punto sia respinta. I gruppi severe_terminal e severe_sector possono includere colonne condivise. Il [lettore](summary.py) confronta conteggi e percentili completi sulle stelle M6 salvate e verifica i denominatori su tutte le mesh.
