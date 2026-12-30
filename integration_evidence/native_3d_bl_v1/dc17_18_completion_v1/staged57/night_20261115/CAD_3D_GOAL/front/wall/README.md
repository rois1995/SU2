# Accoppiamento della parete CAD con i primi strati

## R4, 129d915b92, 30 dicembre 2026

Il [limite superiore di forma](../../publication/adaptive/README.md) calcolato con H9 esclude la prima cella su 469 pannelli di CRM-HL E1. Il 50,58% dei tetraedri BL con q o J insufficiente è associato a questi pannelli. La ridistribuzione a valle vincola la parete e la prima riga. Anche riuscendo a scegliere liberamente il vertice superiore di ogni prima cella entro H9, a basi e tensori invariati resterebbero difetti. Occorre cambiare la discretizzazione tangenziale all'origine.

Rivisti il chiamante in NativeRemeshRun, lo stadio Close, ImproveBLWall, ImproveWallFan, PrismCost, CADWallDisk, RecoverCADDisk, FillCADWall, FillCADRegion e gli altri due utilizzatori del riempimento, CADCavityFill, WallFanWithin, ReverseWithin, CommitCADReconnection e i controlli in orthogonal. La procedura corrente consente solo la cancellazione del centro libero di una stella completa. Il programma dinamico sceglie una sola triangolazione minimizzando il massimo costo. Un lato protetto, una diagonale troppo lunga, un'altitudine insufficiente o un riempimento impossibile possono escludere questa scelta senza escludere il disco. NodalMargin verifica la forma. Nel prisma retto il vincolo di taglia è sul lato alla base, anche se la diagonale del fianco è più lunga. Inoltre nel riempimento l'applicazione dei vincoli volumetrici di metrica dipende dalla presenza del nodo da eliminare. Per una riconnessione senza eliminazione nello stadio BL si devono applicare gli stessi vincoli.

Verificare su copia separata la scelta di un settore con centro conservato oppure di un anello con centro eliminato. Filtrare i triangoli prima della selezione, includere la previsione delle diagonali nel confronto e considerare anche il riempimento dei volumi adiacenti. Nessuna introduzione di punti di parete, movimento dei vincoli, modifica della metrica o riduzione delle soglie. Proteggere le stesse tracce, gli spigoli, i vincoli CAD e le frontiere di proprietà. Confrontare prima e dopo sulle stesse basi, con i controlli di segno, contatto, tolleranza, quote e inventario inclusi i pannelli respinti dal modello. Separare le ricostruzioni private dalle prove del solver. Un guadagno sul solo modello di prisma retto non dimostra un miglioramento di H8. Un peggioramento della copertura o dei difetti gravi richiede un esame prima dell'integrazione.

## Prova sulle basi firmate

La [variante](fan.inc) scompone il contorno nei settori fra raggi che rimangono sulla parete. In un settore sostituisce i raggi interni con una triangolazione nella quale resta un solo triangolo incidente al centro. La variante ad anello elimina il centro dove è ammesso. Prima di scegliere i triangoli si controllano la protezione degli spigoli, le nuove corde nella metrica nodale, le quote minime e la previsione su un prisma di incremento normale unitario. In questa carta la diagonale di ogni fianco ha la stessa lunghezza metrica nei due versi. I tensori dei due punti di ciascuna colonna sono uguali e il blocco normale è ortogonale. L'estrusione effettiva non ha necessariamente queste proprietà.

Nessun peggioramento del numero di triangoli sfavorevoli o di quelli con almeno una diagonale prevista eccessiva nel settore. Devono migliorare il massimo e la somma degli eccessi di costo prismatico. Le alternative ammissibili sono ordinate secondo questa diminuzione e sottoposte al riempimento volumetrico, inclusi gli spigoli interni esistenti che affiorano sulla parete. I vincoli di qualità del volume sulle nuove cavità sono quelli della rimozione di un vertice nel codice di partenza. Il riempimento controlla anche i bordi MPI. Una stella che li interseca non può essere risolta localmente da questo operatore. Il calcolo considera la migliore triangolazione di ciascun settore secondo la ricorrenza del disco. Non enumera tutte le triangolazioni a parità di settore.

Prove previste su CRM-HL E1 e M6 E2, gli eventi con il maggior numero di esclusioni al primo strato per ciascun modello. [Controllo sintetico](pivot.inc) sul cilindro con spigolo protetto, corda libera o bloccata e rifiuto della geometria. Usare [le stesse misure](../equilibrium/README.md) della prova 690380 prima e dopo il moto. Verificare anche la base ricostruita, le tracce, la certificazione bidirezionale e gli esiti H9. La numerazione di cella privata cambia con la riscrittura delle cavità. Nessuna identità del conteggio risultante con i file del solver è attesa in questa prova.

Per ricostruire la prova copiare i file di questa cartella in una directory vuota. Da front/equilibrium aggiungere audit.py, replay.py, overlay.py, slab.py, obstructions.py, run.inc, station.inc, checks.inc, slab.inc, obstacles.inc, equilibrium.inc, route.inc e reinsert.inc. Copiare driver.cpp di front/equilibrium in original.cpp. Eseguire `bash package.sh "$G" "$RPO"` con percorsi assoluti alla raccolta delle prove e alla radice della versione di partenza. Confrontare [le firme](pin.sha256) prima di usare sections.sge in modalità build e poi con sei processi in una directory sorella di goal_build7 e goal_relax2. I file effettivi del nucleo di prova sono rigenerati da [assemble.sh](assemble.sh) su copia separata.

## Controllo sintetico, 690386

[Prima versione del controllo](pivot-690386.inc). 17 casi su 18, 1.216 asserzioni su 1.217, [esito negativo](../../goal_wall4/tests.log) prima delle due basi. La diagonale richiesta tra 5 e 7 non compare. La griglia 2×2 ha i due soli perni possibili della diagonale 4–8 sul perimetro del cilindro. Ciascuno è collegato al vertice di chiusura di raggio 35 da un lato lungo oltre 25 nella metrica unitaria. UnresolvedSurfacePoints li congela. R3, verificare esplicitamente la presenza di questi due vincoli e mantenere la griglia 2×2 come controllo negativo. Riprodurre lo stesso quadrilatero a passo invariato all'interno di una griglia 4×4, con il perimetro del quadrilatero vincolato per escludere rimozioni del centro concorrenti. Nessuna modifica alle 17 prove precedenti. Confrontate le firme dei file rigenerati, cambia solo patch_test.cpp.

## 690387, verifica sulle due basi

[SGE 0](../../goal_wall5/account.log), [18 casi e 1.343 asserzioni](../../goal_wall5/tests.log), [firme](../../goal_wall5/receipt.list). Il confronto è fra prove private con lo stesso lettore e lo stesso moto finale, con e senza un nuovo passaggio sulla parete salvata. Restano diversi dal solver il punto di applicazione della miglioria e la ricostruzione delle normali.

| Misura | CRM-HL E1, 690380 → 690387 | M6 E2, 690380 → 690387 |
|---|---:|---:|
| Vertici eliminati e settori riconnessi nella ripresa | 113 e 79 | 1 e 11 |
| Pannelli incompatibili con il limite ottimistico H9 e forma | 469 → 292 | 11 → 10 |
| Prime celle di parete fuori forma | 655 → 446 | 66 → 62 |
| Primo strato fuori forma, intero | 2.174 → 1.528 | 254 → 223 |
| Celle totali | 23.103.802 → 23.006.769 | 3.234.052 → 3.234.830 |
| Forma q o J, intero | 106.897 → 86.183 | 2.069 → 1.944 |
| Forma grave, intero | 16.631 → 13.551 | 45 → 36 |
| L > 1,8 | 382.439 → 385.018 | 38.604 → 38.551 |
| L > 4 | 28.286 → 30.448 | 409 → 415 |
| Rifiuti strict BL | 377.913 → 362.560 | 35.616 → 35.455 |
| Rifiuti strict complessivi | 452.954 → 434.574 | 40.139 → 39.966 |

[CRM-HL](../../goal_wall5/goal_crm3-1/run.log) supera il certificato 27/27 e H9 sui 165.939 pannelli. [M6](../../goal_wall5/goal_iges3-2/run.log) supera 8/8 e H9 sui 20.673. Massimi diretti 0,048728 in e 0,087861 mm. Inversi campionati 0,048277 in e 0,086598 mm. Gli inviluppi inversi con deflessione raggiungono 0,098189 in e 0,115684 mm. Il certificato continuo risolve le ambiguità, con zero celle indimostrate o violazioni in entrambe le direzioni. Altezza fissa e campioni equivalenti coincidono su entrambe le pareti. La verifica della progressione prima e dopo il moto copre 2.809.024 stazioni ordinarie e 116.423 stazioni di ventaglio su CRM-HL, 297.479 e 1.316 su M6. La prima apertura di 2.282 settori su CRM-HL si riduce a 2.208 dopo i ritiri coordinati. M6 ne conserva 84.

### Copertura

[Il lettore](../termination/paired.py) ricostruisce la profondità ottenibile senza ostacoli con gli stessi h₀, progressione, arresto per residuo sotto un quarto del passo e spessore massimo. Confronta la quota effettiva, pesando ciascun vertice con un terzo dell'area dei triangoli di parete incidenti. La perdita è un integrale di spessore normale. Curvatura e inclinazione delle direzioni modificano il volume fisico. Sommando i conteggi per marker si duplicano i vertici comuni. Le aree sono invece additive.

| CRM-HL E1 | [690380](../../goal_bridge8/goal_crm3-1/control-depth.csv) | [690387](../../goal_bridge8/goal_crm3-1/wall-depth.csv) |
|---|---:|---:|
| Arresti anticipati | 370 | 418 |
| Profondità sotto metà del limite | 124 | 106 |
| Area degli arresti anticipati, in² | 618,48 | 1.684,54 |
| Di cui sotto metà del limite, in² | 297,44 | 275,48 |
| Perdita integrata, in³ | 727,95 | 2.101,96 |
| Frazione della profondità integrata richiesta | 0,01370% | 0,03957% |

La perdita sulla fusoliera sale da 632,14 a 2.001,14 in³. Il contributo singolo maggiore si sposta dal punto 1121 al punto 220969, vicino a X 1395,93 in, che si arresta a 0,4924 in sul limite 4 in. Gli ostacoli del volume provocano il 77,88% della perdita totale del secondo esperimento. L'area sotto metà del limite dell'intradosso sale da 35,13 a 53,50 in². Il miglioramento della copertura più profonda sul totale nasconde quindi un peggioramento locale. Su [M6 di controllo](../../goal_bridge8/goal_iges3-2/control-depth.csv) e [con la nuova parete](../../goal_bridge8/goal_iges3-2/wall-depth.csv) gli arresti passano da 6 a 7, senza colonne sotto metà del limite. La frazione persa sale da 2,049 a 3,324 parti su cento milioni.

La parete entra nella prova integrata perché riduce le incompatibilità alla prima cella su entrambe le basi. Il nuovo ordine degli avanzamenti e la ridistribuzione sul volume assemblato devono essere verificati insieme alla nuova parete. Restano aperti gli arresti precoci e i [collegamenti fra quote distanti](../termination/README.md). Entrambe le prove falliscono il riferimento strict. Nessuna delle due qualifica da sola la copertura o autorizza una deroga.
