# Qualità M6 dopo la crescita e la transizione esterna

## Scopo e controllo preliminare su 6f7227ccb6

La [prova sulle due basi](quality2/audit.log) ha individuato 46 celle sotto q o J in ciascuna base provvisoria. Il valore della soluzione dopo altre 500 iterazioni contiene un campo diverso da quello che ha guidato la costruzione. Per misurare il prodotto di H8 occorre leggere la metrica direttamente durante l'evento.

In CSinglezoneDriver::ComputeMetric la costruzione Mode S BL riceve il sensore privo della composizione normale degli strati. In RunLocalBL il sensore viene scalato e adattato sulla base. Dopo la crescita, la propagazione della taglia sul bordo esterno di H7 aggiorna il sensore dell'esterno prima di H8. La verifica privata misura con le stesse routine del costruttore le celle libere appena prima di H8, dopo la sua scrittura e sul bordo aggiornato dopo H9. Separa le celle che toccano la superficie esterna degli strati. Riporta q sotto 0,2, J sotto 0,05 e celle con almeno uno spigolo oltre 1,8. Il conteggio per cella evita di confondere gli spigoli replicati fra rank con spigoli distinti.

Le celle protette trasportano il sensore di parete, privo dell'altezza normale della singola riga. Usarlo direttamente per pronunciarsi su q, J e lunghezza dentro lo strato sarebbe scorretto. Lì la misura separata registra lo spostamento effettivo delle colonne, lo confronta con la progressione assegnata e distingue l'ultimo intervallo troncato dallo spessore locale. La direzione imposta da vincoli, il fattore di correzione degli spigoli e la normale geometrica restano distinti. H9 continua a verificare la prima quota fisica dopo l'aggiornamento. Questa misura della crescita lascia aperti i controlli sulla metrica composta all'interno degli strati.

La prova usa copie temporanee dei sorgenti e la stessa riga di collegamento del solver. La base v2 archiviata e gli input devono corrispondere per hash. La prova breve riparte dal primo volume senza strati e confronta i tre file geometrici restituiti con quelli del run integrato. La verifica del ciclo completo usa separatamente il solver di produzione.

## Qualità finale esterna fallita in 689400

La prova su sei rank parte dalla prima base v2 di [689364](angle6/inputs.sha256), M6 IGES con angolo 0°. Il solver strumentato ripete H6–H9 e una sola iterazione dopo il trasferimento. I tre file geometrici [coincidono byte per byte](dedup13.log). H9 supera 16.128 facce e la prova CAD continua passa. Questi risultati coesistono con una violazione di qualità già presente nella mesh precedente alla modifica di memoria. Il primo caso sul [rank 0](h8observer1/exterior-0.txt) è la cella 418, con q 0,63840, J 0,32256 e L 4,270325135994135 contro 1,8. I tre valori rimangono identici prima di H8, dopo H8 e alla fine.

| [Stato](h8observer1/audit.log) | Tetraedri esterni | q o J insufficiente | Almeno una L sopra 1,8 | Entrambi |
|---|---:|---:|---:|---:|
| Dopo crescita e propagazione della taglia | 215.411 | 4.946 | 114.411 | 4.808 |
| Dopo H8 e anche dopo refresh | 544.389 | 10.058 | 178.260 | 9.851 |
| Di cui a contatto con almeno un vertice del fronte | 121.060 | 7.629 | 108.096 | 7.621 |

Sul prodotto finale esterno 178.467 celle violano almeno un criterio. Il minimo q è 0,01146 nella cella 2543221, il minimo J è 0,00087218 nella 2700772, il massimo L è 29,576 nella 308196. I 1.645.164 tetraedri protetti sono contabilizzati separatamente. Dei 277.628 incrementi di colonna, 4.207 raggiungono il limite locale di spessore. Lo scarto vettoriale massimo rispetto al passo direzionale previsto con troncamento e fattore di correzione è 7,46e-11 in unità di passo. La proiezione normale in unità di passo geometrico non troncato è nell'intervallo 0,2501–1,4527. Resta da verificare la qualità metrica dentro gli strati.

La lettura di NativeRemeshRun.inc mostra che dopo il movimento della superficie la taglia normale dell'ultimo strato viene propagata anche alle direzioni tangenziali. Il costruttore H8 lavora senza scambio di proprietà. In CNativeLocalCore3DMesh.cpp le facce aperte prive di entità fisica bloccano i vertici e la stella di un bordo bloccato non può essere divisa. Il conteggio per cella da solo non identifica gli spigoli effettivamente bloccati. Serve distinguere le interfacce col volume protetto dalle partizioni, confrontando gli stessi spigoli prima e dopo l'imposizione della taglia. Nessun criterio di accettazione è cambiato.

## Prova di compatibilità al bordo esterno di H7

Manteniamo gli stessi punti, colonne, taglie, soglie e partizione di 689400. Per ogni rank, [l'osservatore](measure_front.inc) estrae le terne degli ID globali di ogni faccia aperta priva di entità fisica. [Il confronto](check_front.py) richiede che quelle con una sola incidenza corrispondano esattamente all'intero fronte esterno di H7 e che le altre abbiano due incidenze. Verifica gli stessi insiemi dopo H8. Un bordo in entrambe le categorie resta vincolato dal fronte anche dopo un cambio di proprietario. Ogni spigolo viene contato una sola volta con precedenza fronte, MPI, faccia fisica, resto.

La lunghezza di ogni spigolo vincolato si misura con Mesh::Length dopo lo spostamento dei punti, dopo l'imposizione della taglia e dopo H8. Con gli autovalori imposti non inferiori a 1/h², l'integrale di P1 sulla corda calcolato con le sole norme euclidee agli estremi divise per h è un limite inferiore. Se supera 1,8, nessuna modifica dei tetraedri liberi a fronte e target fissati può risolvere la violazione. La proiezione della stessa corda sulle normali della parete fornisce un secondo limite inferiore per studiare la componente normale. La prova non cambia la metrica. Si richiedono identità dei tre artefatti, H9 e certificato CAD, conteggi coerenti tra rank e invarianza della lunghezza sui vincoli. L'esito riguarda solo la possibilità di chiudere la taglia a interfaccia invariata.

Le due porzioni di volume al confine H7/H8 sono salvate nel formato di connettività v2 con i tensori disponibili e i proprietari effettivi. Hanno volutamente un payload di riferimento vuoto. Vanno usate esclusivamente per verifiche geometriche offline. Il riavvio del solver richiede sempre la base originale con lo stato completo, archiviata in angle6.

## Risultato su tutti gli spigoli di M6, 689410

[Le due prove](h8observer2/audit.log) riproducono gli stessi tre file geometrici, gli stessi 2.189.553 tetraedri e gli stessi valori ai tre controlli. [Durata 177 s](h8observer2/account.log) con una sola iterazione dopo il trasferimento. Le 16.128 terne di vertici con una sola incidenza corrispondono esattamente al fronte generato. Altre 8.372 terne sono condivise tra due rank. Entrambi gli insiemi sono invarianti.

| [Spigoli distinti con L oltre 1,8](h8observer2/front.log) | Dopo crescita | Dopo imposizione della taglia | Dopo H8 |
|---|---:|---:|---:|
| Fronte, su 24.308 | 309 | 21.186 | 21.186 |
| Solo interfaccia MPI, su 12.127 | 64 | 2.296 | 2.296 |
| Altri spigoli su facce fisiche | 15 | 505 | 505 |
| Resto del volume esterno | 2.123 | 63.981 | 87.238 |
| Totale | 2.511 | 87.968 | 111.225 |

Il solo vincolo isotropo imposto da H8 implica L maggiore di 1,8 per almeno 21.185 spigoli del fronte. Per (227427, 308854) L passa da 1,10432 a 29,57608 con taglie di 0,0005 e 0,00054030 m. Il limite inferiore basato sulla sola componente normale alla parete supera ancora 1,8 su 1.104 spigoli, con massimo 7,15560. Quest'ultimo conto riguarda le normali di H7. Non valuta una metrica alternativa completa. La prova chiude la diagnosi sul vincolo. Né una nuova partizione da sola né ulteriori passaggi esterni a fronte fisso possono soddisfarlo.

I file front-outer.bin e front-protected.bin restano in cad9/h8observer2 con [hash](h8observer2/outputs.sha256). Servono a valutare sullo stesso input una transizione conforme sull'intera stella degli spigoli del fronte e a controllarne il costo e l'effetto sulle celle già protette. Si conservano vincoli di quota e progressione, geometria e controlli di qualità. L'aumento delle violazioni nel volume libero richiede un controllo separato della chiusura dopo l'ultimo giro.

## Prova di costruzione con stella completa sul fronte

Domanda successiva. Rendere entrambe le parti del volume accessibili alla primitiva Split esistente è sufficiente? La prova riunisce in memoria privata le 215.411 celle dell'esterno e tutte le celle protette con almeno un vertice del fronte. Include così ogni tetraedro incidente a uno spigolo del fronte ed esclude il corpo degli strati non coinvolto. Le altre interfacce restano bloccate. Rilegge front-wall.txt e distingue gli spigoli dei triangoli dagli spigoli con estremi sul fronte che attraversano invece il volume. Verifica prima di intervenire i 24.308 spigoli, i 21.186 valori oltre soglia e la coerenza dei nodi ricostruiti.

[Prova offline](front_split.cpp) e [lancio](front_split.sge) usano il binario di libreria della misura, le regole ordinarie di Mesh::Split, il limite euclideo 1/(50×5) della configurazione e gli stessi incrementi di celle consentiti per H8, addebitando anche le nuove celle del lato protetto. L'ordine è decrescente in L, con chiave secondaria data dagli ID. Ciascun giro accetta solo spigoli senza estremi comuni. Ogni split deve mantenere entrambe le facce incidenti conformi. Vengono ricontrollate connessioni e positività e si riportano q e J esclusivamente sulle celle identificate con certezza come esterne.

La somma di ceil(L/1,8) − 1 sugli spigoli lunghi dà il numero minimo di punti aggiunti se si mantengono le corde di partenza e il campo P1 su ciascuna. Non comprende i nuovi spigoli trasversali. Chiusura della taglia significa zero spigoli lunghi sul fronte, a controlli invariati. Ogni residuo distingue l'insufficienza del singolo operatore da un problema di distribuzione. Non si installano modifiche nel solver.

### Esito negativo della sola suddivisione, 689420

[Registro](front1/replay.log), 49 s. La fascia contiene 283.647 celle, con 68.236 dal lato protetto e 215.411 dal lato esterno. Conservare tutti gli spigoli originali richiederebbe almeno 60.132 punti in più solo per dividerli. Il controllo della mesh passa sia prima sia dopo 39.227 transazioni. Al passo 26 la superficie ha 94.582 triangoli, 74.030 spigoli oltre soglia e massimo 22,008. Nessuno split passa. Size ne rifiuta 73.240 per il vincolo sulle nuove connessioni, Validity 245, Blocked 424 e Ineligible 121. Le celle strettamente esterne sotto soglia q o J salgono da 4.942 su 215.405 a 19.024 su 303.452. Le 6 e 18 celle con tutti i vertici sulla pelle sono conteggiate a parte.

Riunire la stella sullo stesso proprietario lascia quindi irrisolta la transizione. Serve coordinare fronte e connessioni volumetriche adiacenti con il lato protetto, conservando prima altezza e progressione. Prova privata scartata. Nessuna modifica al solutore.

### Costo minimo di una suddivisione conforme con la metrica precedente

[Calcolo](front_capacity.py) e [misura sulla base di 689410](capacity1/capacity.log). Per ogni vertice si usa come s il minimo autovalore della metrica, ridotto di 1e-10 volte il massimo e limitato inferiormente a zero. Si verifica la positività di M − sI e si interpola s linearmente dentro ogni elemento padre. Questa analisi riguarda suddivisioni che conservano la metrica P1 e i confini di ciascun elemento. Una riconnessione che attraversa questi confini richiede una nuova stima.

In un figlio di dimensione d, sia S il massimo di s ai vertici e siano xᵢ i rapporti sᵢ/S negli altri d vertici. Se S è zero il contributo è nullo. Per ogni lato di lunghezza fisica lᵢ dal vertice di massimo, il controllo P1 implica

    1,8 ≥ (2/3) lᵢ √S (1 + xᵢ/(1 + √xᵢ)) ≥ (2/3) lᵢ √S (1 + xᵢ/2).

La misura euclidea del simplesso è al più il prodotto delle lunghezze diviso per d!. L'integrale di s^(d/2) è al più questa misura per S^(d/2) (1 + Σ xᵢ)/(d+1), per convessità e xᵢ fra zero e uno. Il massimo di (1 + Σ xᵢ)/Π(1 + xᵢ/2) è 4/3 per d=2 o 3. Basta valutare i vertici del cubo perché la funzione è frazionaria lineare in ciascuna variabile separatamente. La capacità di un figlio è perciò al più 1,62 per i triangoli e 1,0935 per i tetraedri. Per il padre il valore alla media di s dà un limite inferiore all'integrale. Il calcolo numerico riduce il quoziente di una frazione 1e-8 prima dell'arrotondamento per eccesso. Si tratta di una stima conservativa in virgola mobile.

Risultato di 0,54 s su un thread. Occorrono almeno 121.307 triangoli rispetto ai 16.128 attuali e almeno 371.755 tetraedri esterni rispetto ai 215.411 iniziali. Il tetto per un proprietario è 862.644 celle esterne. Con sei proprietari il margine fisso di 1.000 si applica per rank. Il confronto non dimostra né impossibilità né sufficienza di memoria. Le 94.582 facce ottenute in 689420 sono insufficienti già in base al solo vincolo di taglia.
