# Qualità anisotropa e connettività fra strati adiacenti

R4 del 30 dicembre su 98763e11ce, dopo [l'aggiornamento dell'ordine](../ORDER_20261229.md). La [prova 689972](../midpoint/README.md) rimuove 2.429.050 scarti in coppie di strati completi della CRM-HL. La memoria delle matrici su CFDHub non è più motivo per scartare l'ipotesi. La prova non produce una mesh. Per intervenire nella costruzione mancano la selezione delle modifiche sulle facce condivise, gli identificatori reali e la verifica dei tetraedri sostitutivi dopo l'unione. Su M6 la maggior parte degli errori deve essere affrontata con altre libertà geometriche.

Letti BuildLayerTriangleTets, Advance, l'emissione, la provenienza delle celle esplicite e indicizzate, le correzioni di quota al primo strato, la protezione con celle esterne congelate, H8 e H9, Orientation e NodalShape, i dati di 689938 e 689969, il controllo incrociato di 689949, il riempimento di 689972, i test di orientamento e il controllo del contatto. La metrica di riga prescritta deriva dal sensore locale e dalla quota h₀ g^(k−1) di ciascuna colonna, con la normale prevista a metà del passo, più il contributo di transizione ai soli nodi terminali. Il sensore senza componente normale non è sufficiente. Non si può stimare il passo a posteriori dalla cella ottenuta.

Un prisma ortogonale in queste coordinate con lato 1,6 richiede, usando soltanto i quattro angoli del lato estruso, una diagonale lunga √3,56 = 1,886796. Il limite di 1,8 è incompatibile con **entrambe** le diagonali di quel quadrilatero. Non è una prova di incompatibilità intrinseca della metrica. Il lato obliquo verso il punto medio della sezione opposta costa √1,64 = 1,280625. Quella sezione esiste già nel profilo richiesto, e non si deve dimezzare il passo normale. Il problema è più generale sulle superfici a curvatura elevata o presso terminazioni sfalsate.

## Prova e condizioni per respingere la soluzione

Usare le celle e le metriche effettive del primo evento di 689938 e 689969, con gli stessi proprietari, pannelli, quote, direzioni e fronte a contatto con H8. Distinguere le celle sotto q o J, sopra L, o entrambe. Per ogni livello misurare il ruolo dei lati lungo colonna, tangenti o diagonali e distinguere i salti di livello, le colonne accorciate, l'aggiunta del vincolo esterno, le direzioni di estrusione e le correzioni al primo strato. Separare esplicitamente le sovrapposizioni fra queste cause.

Nella fase di miglioramento, proporre solo punti medi sugli spigoli tangenziali condivisi della sezione intermedia. Mantenere i due estremi della coppia, il contorno fisico, le quote dei vertici, la triangolazione sui lati non modificati e la corrispondenza con la base. I termini metrici dei nuovi punti sono quelli dell'interpolazione P1 lungo lo stesso lato. Le due facce incidenti devono scegliere la stessa suddivisione. Se una combinazione non è valida, valutare anche i sottoinsiemi compatibili in entrambe le stelle. Non far dipendere la rimozione di una diagonale dall'annullamento di un difetto preesistente su un'altra parte della pila. Preservare separatamente il minimo di q e di J, la lunghezza massima e le tre classi di violazioni q/J, L e unione quando una coppia resta provvisoria. Sempre segni esatti positivi e H9. Vietato introdurre un'altra violazione in una cella già sana per fare diminuire un totale.

Produrre le celle effettive sotto forma di sostituzioni indicizzate, verificare ogni faccia ritirata ed emessa con identificatori globali e orientamento, ricostruire la misura di riga con un secondo calcolo e confrontare H9. Se un lato rimane aperto, se si sposta un contorno, se si perde una quota o se una misura non è riprodotta, scartare la prova. Riportare la dimensione finale e le cause residue. Il controllo esatto del contatto con la mesh completa, il collegamento al solver e tutti i criteri di volume restano obbligatori.

## 690022 del 30 dicembre, stato privato

[Script SGE](stitch.sge), [ingressi firmati](bases.sha256), [programma](../goal_stitch1/program.sha256), [ricevuta](../goal_stitch1/account.log), [M6](../goal_stitch1/m6/check.log) e [HLPW5](../goal_stitch1/hlp/check.log). SGE 0. Le due basi sono quelle ottenute nei job 689969 e 689938. Non contengono le successive correzioni delle curvature, della gradazione e delle direzioni. Si ricalcolano i campi sui punti effettivi. Il vecchio determinante espanso conta 3.131.820 scarti per HLPW5. Si usano i 3.131.817 del controllo indipendente con il quale concorda la [misura corretta](../condition/README.md).

L'unità protetta è il prisma di un singolo intervallo del pannello. Se tutte le sue celle erano sane lo sono tutte le sostitutive. Non si può stabilire una corrispondenza tra singoli tetraedri prima e dopo una riconnessione. Dove restano difetti si confrontano separatamente anche i casi q e J e gli estremi oltre soglia. Nessun punto della parete, della colonna originale o del fronte esterno viene mosso. Il campo dei punti ausiliari interpola linearmente i due tensori del lato nella stessa riga. I due lati di un pannello ricevono lo stesso punto fisico. L'orientamento e il bordo si controllano su identificatori globali per ciascuna coppia di righe, compresi i confini di proprietà. Passano 432 combinazioni sintetiche e le due ricostruzioni indipendenti delle modifiche emesse.

| Base | Celle BL iniziali | Ritirate | Inserite | Totale | Punti aggiunti | Fra proprietari | Quota H9 minima e massima fra i nuovi apici alla prima riga |
|---|---:|---:|---:|---:|---:|---:|---|
| M6 |2082964|3912|6652|2085704|359|5|0,977643–1,013117|
| HLPW5 |17068353|3192012|5593688|19470029|334418|2575|0,955414–1,074997|

Le [righe M6](../goal_stitch1/m6/effect.csv) e [CRM-HL](../goal_stitch1/hlp/effect.csv) sono riconciliate da [summarize.py](summarize.py). La forma conta almeno uno fra q e J, l'unione conta almeno uno fra q, J e lunghezza L. Le ultime due colonne indicano rispettivamente il lato più lungo che salta più di un livello fra colonne distinte nelle celle conservate e le celle inserite ancora lunghe.

| Base | Strati | Forma prima | Dopo | L prima | Dopo | Unione prima | Dopo | Salti | Nuove oltre L |
|---|---|---:|---:|---:|---:|---:|---:|---:|---:|
| m6 | 1–1 | 698 | 698 | 4 | 0 | 702 | 698 | 0 | 0 |
| m6 | 2–10 | 4136 | 4136 | 87 | 0 | 4223 | 4136 | 0 | 0 |
| m6 | 11–20 | 2118 | 2118 | 442 | 252 | 2557 | 2367 | 21 | 7 |
| m6 | 21–30 | 2473 | 2469 | 13196 | 12076 | 14524 | 13404 | 7143 | 271 |
| m6 | 31–39 | 425 | 425 | 3449 | 2803 | 3564 | 2918 | 2314 | 8 |
| m6 | 1–39 | 9850 | 9846 | 17178 | 15131 | 25570 | 23523 | 9478 | 286 |
| hlp | 1–1 | 9019 | 9018 | 75477 | 405 | 84462 | 9390 | 0 | 214 |
| hlp | 2–10 | 67652 | 67623 | 717361 | 9491 | 782384 | 74514 | 2098 | 2598 |
| hlp | 11–20 | 69004 | 68967 | 836856 | 50917 | 899491 | 113555 | 17030 | 15801 |
| hlp | 21–30 | 92127 | 92119 | 902534 | 185104 | 955900 | 238470 | 33017 | 42484 |
| hlp | 31–37 | 31519 | 31487 | 392540 | 111834 | 409580 | 128874 | 21859 | 6833 |
| hlp | 1–37 | 269321 | 269214 | 2924768 | 357751 | 3131817 | 564803 | 74004 | 67930 |

Sulla CRM-HL la prima riga scende da 75.477 a 405 celle lunghe. Lungo il BL i difetti di forma scendono solo di 107. A fronte del 14,07 % di tetraedri in più, le celle che superano soltanto L passano da 2.862.496 a 295.589. Restano 207.052 celle con sola forma insufficiente e 62.162 con entrambi i problemi. I due criteri si intersecano. Dei 67.935 nuovi tetraedri ancora respinti, 67.930 sono lunghi. Gli elementi ridotti a sola forma o a sola lunghezza restano respinti. Su M6 dominano due effetti diversi. I primi dieci strati mantengono 4.834 scarti di forma. Gli strati dal 21 in avanti contengono 14.879 dei 15.131 scarti di lunghezza.

### Attribuzione sul volume di partenza

Si assegna ogni cella oltre L al suo lato peggiore. I casi su HLPW5 si dividono in 1.066 assiali, 80.016 sullo stesso livello, 2.769.682 diagonali fra livelli adiacenti, 74.004 fra livelli più distanti e zero su apici ausiliari. Per M6 si trovano 0, 1.331, 6.369, 9.478, 0. Per ciascuna base la somma coincide con il totale L.

Le seguenti condizioni si sovrappongono. La colonna accorciata è una delle tre che non ha raggiunto il suo piano. Una colonna già ferma può invece aver raggiunto tutta la propria quota. Per la prova delle direzioni si mantengono i due spostamenti scalari e i due tensori e si orientano entrambi gli spostamenti prima secondo l'una, poi secondo l'altra direzione. Si conta il lato peggiore se rientra in entrambi i calcoli. La prova non attesta la fattibilità dello spostamento, né il rientro degli altri lati.

| Condizione sulle celle lunghe di partenza | M6 | HLPW5 |
|---|---:|---:|
| Diagonale, lato a parete fra √2,24 e 1,8 | 169 | 2457166 |
| Diagonale, lato a parete già oltre 1,8 | 0 | 10318 |
| Lato peggiore rientra con raggi paralleli |3286|233024|
| Rientra prima di sommare il vincolo di interfaccia |3897|21008|
| Almeno una colonna si ferma qui |10051|153585|
| Almeno una è già ferma |12736|116196|
| Almeno una termina prima del piano |124|258881|

I 9.478 salti M6 non sono spiegati dai soli arresti anticipati. L'estrusione riutilizza lo stesso vertice dopo la fine del suo piano mentre le colonne adiacenti continuano. Questo produce ventagli lunghi anche con avanzamento completo. Una correzione che conserva tutti i bordi fra righe lascia tali salti intatti, come verificato su entrambe le basi. Occorre intervenire sulla connessione alle quote finali insieme alla regione esterna. Non emerge una ragione per cambiare le soglie. La correzione riduce un errore di discretizzazione, senza dimostrare un effetto aerodinamico. Restano da provare il contatto sull'insieme ricostruito, il volume esterno e l'integrazione nel remesher.
