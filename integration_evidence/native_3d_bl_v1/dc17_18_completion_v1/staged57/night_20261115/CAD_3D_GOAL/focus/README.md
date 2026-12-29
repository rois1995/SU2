# Chiusura del volume esterno dopo H8

R4 del 29 dicembre, c1c6979635. Sullo [stato 689969](../goal_disk1/compare.log) 846 dei 2.564 lati esterni lunghi sono distribuiti fra processi e non appartengono al contorno. Compaiono su 3.052 celle. Altre 1.305 celle falliscono in lunghezza solo per il fronte, che richiede una decisione accoppiata con lo strato. Separare le due limitazioni è necessario per stabilire quali interventi assegnare alla crescita.

Esaminati RunLocalBL, l'estrazione con H7, WriteBLFreeBase e ReadBLFreeBase, Mesh::BuildFaces, EdgeRing e Split, Port1Splits, QualityWork, FocusBorders, LocalBorder, BorderReplies e ShiftBorders. Il passaggio esterno di RunLocalBL esegue un solo RunPass per rank, senza ricomporre le stelle dei lati remoti. In assenza di celle protette LocalBorder annuncia anche i punti delle facce di taglio al partner MPI. BorderReplies richiede almeno due annunci. Il fronte interno al sottodominio non ha partner. Non si può invocare FocusBorders su questa mappa senza esplicitare il contorno comune con lo strato.

Provare la stessa ricomposizione già adottata in chiusura del volume, escludendo dai soli annunci le triple di ID del fronte globale. La faccia rimane taglio bloccato durante tutte le operazioni geometriche. Un vertice del fronte presente anche su una faccia di partizione continua ad avere tutti gli annunci. Nessuna etichetta fisica fittizia, nessun cambio dei vincoli sulle facce o delle soglie. Verificare che ogni punto del taglio sia bit per bit uguale, incluse coordinate e metrica, ogni triangolo abbia incidenza unica e orientamento opposto, le condizioni fisiche siano identiche e la migrazione conservi tutti i campi tranne il proprietario. Usare il numero di scambi, i limiti e i controlli di suddivisione e qualità di chiusura già disponibili. Confrontare con le stesse operazioni puramente locali e il risultato conservato di H8. Misurare rifiuti, tetraedri non conformi, estremi di qualità e occupazione prima di estendere il metodo al solver. Non autorizza l'accettazione dell'interno o di H8.

## Riproduzione della prova

Completare una cartella vuota con questi [file](pin.sha256), [plan_outer.cpp](../plan_outer.cpp), build_h8.py, volume.py, interfaces.py e stars.py della prova 689969. [build.py](build.py) applica le modifiche a CNativeLocalCore3DShift.cpp di 689941 in memoria. Ricompila la copia e risolve la misura con l'oggetto di 689971 prima della libreria congelata. Confrontare con [expect.sha256](expect.sha256). [focus.sge](focus.sge) lancia gli stessi operatori su due letture della medesima partizione. [verify.py](verify.py) ricava i massimi ID comprendendo anche i punti e i tetraedri protetti, i limiti di occupazione della mappa originale per processo e il fronte immobile. Ogni ingresso resta nell'ordine degli ID globali. Il controllo esamina i file dopo migrazione e dopo le due chiusure, inclusa l'eliminazione a coppie delle facce interne con verso opposto.

## 689975, H8 a sei processi

[Contabilità](../goal_focus1/account.log) con codice 0. [Confronto indipendente](../goal_focus1/audit.log) su tutti i tetraedri e gli spigoli lunghi, con i [limiti di occupazione](../goal_focus1/limits.txt) del passaggio originale. Dopo la migrazione 11.430 celle cambiano proprietario. Tutti gli altri campi delle 249.611 celle e tutti i vertici coincidono. In entrambe le alternative sono identici i dati delle 4.894 facce fisiche, i 20.420 triangoli interni con verso opposto a quello dell'estrusione e i valori ai nodi delle due superfici. Il controllo completo dell'incidenza verifica anche il verso sui lati interni e l'assenza di facce duplicate o spaiate. Il test di segno avviene nel driver C++.

| Misura | 689969 dopo H8 | [Chiusura locale](../goal_focus1/local/run.log) | [Scambio e chiusura](../goal_focus1/moved/run.log) |
|---|---:|---:|---:|
| Celle | 249.611 | 250.254 | 256.083 |
| q o J sotto soglia | 652 | 617 | 332 |
| L oltre soglia | 6.591 | 6.134 | 2.929 |
| Almeno una violazione | 6.784 | 6.317 | 3.052 |
| Lati lunghi su fronte, contorno fisico | 787, 187 | 787, 187 | 787, 187 |
| Lati lunghi su partizione, altri interni | 846, 744 | 846, 612 | 17, 464 |
| Suddivisioni accolte su tentativi | — | 133 su 470 | 1.273 su 1.523 |
| Rifiuti per progressione, segno | — | 316, 21 | 212, 38 |

Nel confronto per ID, degli 846 spigoli distribuiti iniziali ne spariscono 832, dei 744 interni 278. Un solo nuovo spigolo lungo. Il conteggio per classe dopo l'intervento include anche il cambio di proprietario di spigoli sopravvissuti. Il rifiuto per progressione deriva dal requisito che ogni nuovo raggio sia più corto dello spigolo eliminato. Il conteggio delle stelle bloccate da facce fisiche lunghe è di 340 per entrambe le chiusure, sommando le misure locali prima del miglioramento della forma.

R5, **qualità fallita**. Nella variante con scambio la cella 1002216942 resta a q 0,016198 e J 0,001222. Il massimo L 6,92008 è già sullo spigolo di fronte 1000189052–1000268623. Le 1.369 celle troppo lunghe solo sul fronte e le 90 troppo lunghe solo su facce fisiche non sono accessibili a questa chiusura interna. Serve una costruzione dei due lati che impedisca di congelare queste incompatibilità. L'evidenza sostiene lo scambio delle stelle per il resto del volume. Nessuna modifica produttiva in questa prova.
