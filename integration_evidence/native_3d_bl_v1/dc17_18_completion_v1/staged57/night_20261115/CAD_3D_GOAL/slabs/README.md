# Riconnessione tra due sezioni dello strato limite

R4 del 30 dicembre, 917884d1bd. [690060](../refine/README.md) non ha suddiviso corde di lunghezza maggiore di 4,72206 conservando la partizione di ogni prisma nei tetraedri iniziali. Il limite di 18,50865 su un lato dimostra che per quella stazione non basta tagliare una volta. La prova deve consentire un cambiamento di diagonale attraverso tutto il prisma e non deve dipendere dal numero di tetraedri con cui è stato riempito.

Esaminati Advance, emit, IndexedLayer, RowMetric, Prism::Fan, RecombineBLRows, ApplyBLTransition, Check::pair, i generatori di band.bin e le restrizioni di 690060. Riutilizzare i due dati certificati di 690030 e 690032, compresa la ricombinazione di 690036, prima di ogni tentativo successivo. I loro identificativi non vanno applicati a 690061. Ricostruire il gruppo esatto per pannello e livello, comprese le terminazioni e i punti a metà di una sezione già inseriti. I tensori e le coordinate di uno stesso vertice nel gruppo devono essere univoci. Le diverse facce mantengono i propri tensori. La prima fila e gli spigoli assiali non si modificano.

La sezione è definita da un vertice di ciascuna colonna all'indice di avanzamento, fermato se la colonna è terminata. Nel prisma di riferimento i vertici usano il triangolo unitario e la coordinata di livello 0 o 1, oppure 0 per entrambi se fermi. La sezione superiore e quella inferiore possono così avere un numero diverso di vertici. Ricostruire simultaneamente con l'inviluppo inferiore a partire dai tetraedri della cavità, permettendo la cancellazione di tutte le diagonali interne. L'ordine globale e le frazioni diadiche impongono gli stessi nodi e le stesse diagonali sui lati condivisi anche su pareti non piane. Trattare insieme i tetraedri esterni incidenti per le sezioni terminali. Usare solo corde di sezione già oltre la soglia e lasciare nella loro posizione i punti esistenti. La lunghezza tangenziale compatibile con un passo normale unitario è √(1,8²−1). La lunghezza è l'integrale P1 massimo sui diversi lati. Non ridurre la taglia su tutta la superficie.

Misurare la prova simultanea prima dei veti e il risultato strettamente ammesso su ogni gruppo. Per ogni gruppo imporre orientamento esatto SU2, massimi di violazione e conteggi distinti e congiunti non peggiorati. Verificare indipendentemente il contorno globale orientato, la somma dei volumi e i tensori interpolati. A differenza della prova per tetraedro, possono muoversi le facce interne non piane della cavità. Occorre la conservazione di tutto il volume interessato. Quantificare l'effetto sulle corde forzate e sulle due parti del volume. Se le sezioni non bastano, separare il limite dovuto alla transizione esterna da quello dovuto alle colonne senza allentare alcun vincolo. Nessuna promozione prima di una verifica MPI.

## Compatibilità a parete

[envelope.py](envelope.py) riusa la ricostruzione delle celle di prima fila. Ricontrolla i vertici della parete e le misure di ogni tetraedro incidente. Per ogni triangolo considera come sensori di apice i tre del livello successivo, le loro tre medie per lato e il sensore del tappo interno. Sono inclusi anche apici che alcune celle non possono utilizzare. Nelle coordinate trasformate dalla fattorizzazione di Cholesky del tensore medio M, l'altezza z è la distanza dal piano trasformato della faccia. In funzione dell'area doppia A della base e della somma S dei quadrati dei lati il massimo di q sull'apice si ottiene sopra il baricentro, con z² = 2 S / 9 limitato all'intervallo H9. Il Jacobiano normalizzato all'apice non può superare √2 A / z² perché le tre distanze dagli angoli di base sono almeno z. Restano anche i tre limiti sugli angoli di base di [689817](../constraints/README.md).

Si può eliminare anche la posizione del terzo vertice. Sia a il lato fissato, y la distanza del terzo vertice dalla retta del lato, sempre nella metrica media. La somma dei quadrati dei sei lati vale almeno 2 a² + 8 y² / 3 + 3 z². Il massimo di q per a e z fissati richiede y² = 3 (2 a² + 3 z²) / 16. Pertanto q³ ≤ 24 r² / (2 r² + 3)², r = a / z. Per arrivare a 0,2 occorre r ≥ 0,05488 circa. Per un lato si prende il massimo r ammesso da tutti i sensori e da tutto H9. Il limite vale per i tensori prescritti e la famiglia di apici esaminata. Una nuova triangolazione o un campo geometricamente diverso possono modificare sia M sia la quota di riferimento. Non ne segue un'incompatibilità universale, né una deroga a q.

## Riproduzione

Preparare i file nella directory di studio assieme a [atlas.py](../regrid/atlas.py), [forced-initial.csv](../goal_opening1/hlp/forced-initial.csv), [build.py](../terminal/build.py), [terminal.inc](../terminal/terminal.inc) rinominato previous.inc, [chords.inc](../refine/chords.inc), [lift.inc](../refine/lift.inc), [bases.sha256](../refine/bases.sha256) e band.py di [690060](../refine/README.md) rinominato segments.py. Con `python3 -B mount.py` si rigenerano i due file modificati. Controllare con `sha256sum -c pin.sha256 -c bases.sha256`. [Lo script](intervals.sge) verifica le sorgenti, gli stati utilizzati e gli eseguibili. Il [controllore](review.py) ricostruisce le proprietà delle celle senza riusare i risultati C++ per decidere l'esito. In requests.bin ogni record comprende due ID a 64 bit, L in doppia precisione, numero di tagli e motivo del rifiuto a 64 bit. I valori 0, 1, 2, 3, 4, 8 indicano rispettivamente accettazione, veto BL, veto esterno, entrambi, lato fisso o non appartenente a una sezione, stella aperta.

## 690079 su una copia dei due stati iniziali, prova scartata

[Contabilità](../goal_slabs1/account.log) del 30 dicembre, 304 s SGE, un processo, maxvmem 9,635 GB. Riletti i manifesti del programma, degli ingressi, di entrambe le fasce e di ogni risultato su CFDHub. L'uscita 0 riguarda la coerenza della prova. Restano scarti di qualità e non si pubblica alcuna mesh.

| Misura | [M6](../goal_slabs1/m6/intervals.log) | [CRM-HL](../goal_slabs1/hlp/intervals.log) |
|---|---:|---:|
| Lati accettati sul totale oltre 1,8 | 2.020 / 7.819 | 32.445 / 123.801 |
| Lati accettati oltre 3,6 | 8 / 625 | 56 / 32.754 |
| Punti, lati fra proprietari, lati all'interfaccia | 2.112, 11, 1.160 | 33.024, 68, 14.629 |
| Gruppi verificati, residuo di volume relativo | 5.863, 8,35e−18 | 94.910, 6,94e−18 |
| Scarti BL iniziali e finali | 23.412 → 19.648 | 565.817 → 487.807 |
| Forma, lunghezza dopo | 9.785, 11.245 | 265.939, 276.577 |
| Scarti esterni | 6.769 → 6.538 | 131.120 → 114.934 |

Contorni orientati identici. La lunghezza massima accettata è 3,835 e 4,189. Il primo ostacolo strutturale è il lato fra 4470870 e 4470872 di lunghezza 21,723 che richiederebbe qui 14 punti. I due lati della transizione lo respingono. Dei [602 lati forzati](../opening/README.md) con profondità realizzate nessuno passa, 596 incontrano entrambi i veti e sei il solo veto esterno. CRM-HL ha 602.741 scarti contro 537.808 in 690060. Anche cambiando tutte le diagonali interne, i nodi delle sezioni e la stella esterna già esistenti impediscono di aprire il ventaglio necessario al bordo d'uscita. Occorre generare lo spazio fra le normali divergenti prima di bloccare la pelle esterna.

## Compatibilità della prima fila

Con i [tensori della riga](envelope.py), nelle [20.420 facce M6](../goal_slabs1/m6/obstruction.csv) ci sono 30 pannelli esclusi, 21 per q e 29 per J. Dei [168.649 di CRM-HL](../goal_slabs1/hlp/obstruction.csv) sono esclusi 2.100, 1.727 per q e 2.033 per J. Il solo limite del lato corto esclude rispettivamente 10 e 456 facce. I massimi analitici superano i valori misurati sui tetraedri esistenti, con controllo numerico di 2e−6. Questi limiti valgono per la triangolazione, h₀ e le scelte di tensore descritte sopra. Non provano un'incompatibilità generale fra soglie e discretizzazione.

[Verifica dei ruoli](mixed.py) con `python3 -B slabs/mixed.py goal_slabs1` nella cartella del Goal, lettura dei file firmati di 689905, [risultato](../goal_slabs1/mixed.log). Il primo controllo R3 assumeva legame CAD diretto per ogni vertice e si è fermato su 25527, versione 7, dimensione 0. Si usano ora le due semantiche di FrozenSeamPoint. Per i legami ereditati si ricostruiscono gli spigoli originali ordinati e i vertici imposti, per i legami diretti le classi dei marker incidenti. Il campo corner_pair verifica solo gli angoli espliciti del primo elenco. Da solo non misura il blocco dei nuovi punti CAD alle giunzioni con tolleranze diverse.

| Regione | Pannelli esclusi | Area in² |
|---|---:|---:|
| Fusoliera | 1.661 | 1.093,423 |
| Dorso | 309 | 0,458 |
| Tip | 120 | 1,752 |
| Ventre | 10 | 0,420 |

Prendendo per ogni pannello il lato col minimo rapporto fra lunghezza e altezza trasformate, 266 lati distinti cadono sotto 0,05488224. Di questi 78 sono congelati ai due estremi, tutti fra fusoliera e dorso. Il pannello 165247 occupa solo 2,85e−5 in², ma il lato 309468–311202 sulla curva 113 di 0,014681 in (0,373 mm) con h₀ medio di 0,001142 in (29 µm) dà rapporto massimo 0,0146503. Anche scegliendo l'apice liberamente nel range H9, sul triangolo attuale q ≤ 0,00954 e J ≤ 0,000330. Il rapporto fisico da solo non rivela il problema. Nessuna conclusione sulle forze aerodinamiche.

Prima dei passaggi pre-BL la giunzione ha 100 lati, minimo 0,5000 in. Prima dello scambio di proprietà sono 551, minimo 0,014681 in e decile inferiore praticamente uguale al minimo. Dopo lo scambio e sino ai 554 lati finali i 78 lati e i due estremi di ciascuno sono identici per ID e coordinate. All'ingresso non c'è alcuno dei loro estremi con lo stesso ID e posizione. Intervenire sulle suddivisioni prima del vincolo permanente e mantenere la curva e le due tolleranze. Le 1.221 facce di fusoliera senza traccia, senza estremi bloccati sul lato peggiore e sopra la soglia del lato corto richiedono anche un intervento sulla forma della triangolazione.

## Spazio restituito su CFDHub

30 dicembre 05:42 CET. Gli otto file band.bin e source.bin di 690060 e 690079 sono ora in checkpoints/goal_segments2 e checkpoints/goal_slabs1, mantenendo le sottocartelle m6 e hlp. [Firme](retired.sha256) applicabili sia alla directory checkpoints locale sia a cad9 sul cluster. I file non erano destinazione di collegamenti nelle cartelle del Goal. Primo controllo di ritiro fermato prima della rimozione perché i due submit.log di questi job sono locali. Verificati gli ID locali, i log di uscita dello scheduler su CFDHub, la coda, i percorsi reali e le firme dei due esemplari. [Ricevuta](retired.log) di 1.357.902.568 byte rimossi dalla cartella di studio. Gli ingressi di crescita, le connettività proposte, le diagnosi e i file necessari alle prove in corso restano sul cluster.
