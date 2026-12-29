# Riparazione conforme alla fine delle colonne

R4 del 30 dicembre, e3ddba55cf. [690022](../stitch/README.md) risolve gran parte delle diagonali interne, ma conserva tutti i 9478 e 74004 lati peggiori che collegano due colonne saltando almeno una quota. Una stessa connessione può essere la peggiore di più celle. Su M6 solo 124 scarti di lunghezza toccano una colonna accorciata dal moto del volume. Su HLPW5 restano anche i casi precedenti alla correzione della curvatura. La prova [689420](../../HLPW5_CAD8/cad9/quality_h8.md) con suddivisioni singole e vecchia transizione isotropa peggiorava la forma esterna.

Esaminati RunLocalBL, Growth, Advance, BuildLayerTriangleTets, i vincoli H7, la transizione H8, Mesh::Prepare, EuclideanTetRatio, H9, Measure, CheckedShape, la ricostruzione delle celle protette di 689969 e 689938 e i risultati di 690022. Ogni lato che tocca una colonna al suo termine ha tutta la stella nelle celle con almeno un vertice terminale. Includere il lato esterno già elaborato da H8 e le modifiche verificate delle coppie di strati. Mantenere separati i tensori associati a ciascuna cella. Nessuna media fra i lati di una piega, fra quote diverse o fra volume esterno e protetto.

La prova privata cerca una suddivisione conforme di più lati nella stessa operazione. Si preservano le colonne, la prima fila, le facce di contorno fisiche e le facce ai limiti della fascia. Richiedere l'intera stella chiusa, incluso il passaggio fra proprietari, prima di modificare un lato. Bilanciare i tratti nella metrica P1 più esigente. Comporre i tagli in un ordine comune per imporre la stessa triangolazione su ciascuna faccia. Risolvere le incompatibilità con le celle adiacenti prima di emettere i tetraedri e verificare la copertura di tutta la cavità. Esigere per ogni famiglia segno positivo esatto, nessun peggioramento dei difetti distinti q, J, forma, lunghezza e unione o dei loro estremi fuori soglia. Per H8 rispettare anche il rapporto euclideo e il limite di celle del proprietario. Dopo la decisione controllare di nuovo con identificatori globali, misure indipendenti e bordi orientati.

La falsificazione è un contorno alterato, una quota perduta, un disaccordo sui criteri o uno scambio di scarti fra BL ed esterno. Un calo con tanti residui non chiude l'obiettivo. Se la suddivisione è impedita dall'apertura imposta nel ventaglio o dalla forma dell'interfaccia, occorre rimuovere le connessioni che impongono quella geometria. Non ripetere una serie di sole suddivisioni. Nessun cambiamento del solver in questo confronto.

## 690026 e 690027

[Ricevuta](../goal_terminal1/account.log), [ripresa](../goal_terminal1/resume_account.log), [programma](../goal_terminal1/program.sha256). Ripartire dai file del job 690022 nelle cartelle indicate da [bases.sha256](bases.sha256). Il lettore riprende la connettività di 690022 prima di includere anche le celle dopo H8. Controlla l'identità delle coordinate e dei tensori di sensore su tutti i vertici del fronte.

R3. [M6](../goal_terminal1/m6/check.log) supera il controllo. Su HLPW5 il [lettore](band.py) completa la parte interna e fallisce alla riga 158 del codice generato, con NameError su z. A differenza della versione M6, verify.py del caso STEP libera la tabella delle celle esterne alla riga 127. SGE 3 in 187 s. La [correzione](read.py) riapre outer.bin per contare i proprietari. [690027](resume.sge) esegue soltanto HLPW5, con le stesse librerie e gli stessi dati, SGE 0 in 189 s. Verificati identici i primi 250428784 e 5444104 byte della fascia e delle sue provenienze. Le due copie incomplete sono ricostruibili da questi prefissi e dalle [firme](../goal_terminal1/partial.sha256).

[Controllo indipendente](review.py) su [M6](../goal_terminal1/m6/changes.csv) e [HLPW5](../goal_terminal1/hlp2/changes.csv). Verifica su ciascun tetraedro padre, incluse le celle preesistenti già fuori soglia. Restano 15570 e 130820 facce identiche, orientamento incluso, sul bordo delle cavità riempite. La topologia su una faccia interna è determinata dai lati scelti e dal loro ordine comune. Il punto fisico è unico su tutto l'anello e il valore del tensore dipende dal lato della giunzione.

| Base | Celle incidenti | Lati candidati chiusi e liberi | Punti | Di cui su interfaccia | Fra proprietari | Su salti di livello | Padri con più tagli |
|---|---:|---:|---:|---:|---:|---:|---:|
| M6 |136302|9289|2929|1230|401|1397|3517|
| HLPW5 |1320279|126358|25317|13713|986|7713|30258|

| Base | Celle prima | Dopo | Forma prima | Dopo | L prima | Dopo | Unione prima | Dopo |
|---|---:|---:|---:|---:|---:|---:|---:|---:|
| M6 BL |2085704|2095008|9846|9798|15131|10537|23523|18941|
| M6 esterno |249611|255092|652|634|6591|4860|6784|5059|
| HLPW5 BL |19470029|19553937|269214|269116|357751|312249|564803|519357|
| HLPW5 esterno |3257622|3299878|357714|357599|233055|213914|446139|427047|

Il numero di celle respinte diminuisce da entrambi i lati. Rispetto alle due basi prima delle due trasformazioni, M6 passa da 32354 a 24000 e HLPW5 da 3577956 a 946404. Entrambe restano respinte. La forma domina ora l'esterno della CRM-HL. La prova non include ancora il recupero della curvatura nel punto di simmetria a X circa 1500 in, già identificato come causa di un brusco salto del numero di quote.

Il metodo bilancia la lunghezza integrata P1 a sinistra e a destra, prendendo il massimo sui tensori incidenti. Con un solo nuovo punto per lato sono irrisolvibili i lati oltre 3,6 a campo invariato. Si contano 664 casi M6 e 35827 HLPW5. Una scelta può essere rifiutata anche per il vincolo di forma a un vertice comune del ventaglio. La tabella PATTERN distingue con indicatori 1 segno, 2 rapporto euclideo, 4 forma, 8 massimo L, 16 aumento del numero di celle irregolari nella famiglia. Le combinazioni sono tentativi, non celle. Su HLPW5 800675 tentativi hanno sia forma peggiorata sia più celle in difetto. Non ripetere una serie di suddivisioni. Integrare prima il moto e la misura su geometria aggiornata.
