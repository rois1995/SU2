# Trasporto tangenziale nelle falde di una cresta

## R4 del 30 dicembre, 06b967d4b7

Nella [prova precedente](../fan/README.md) tutte le inversioni toccano insieme colonne aperte e colonne senza separazione. La posizione all'apertura contiene anche uno spostamento tangenziale che cresce fino a quella quota nella direzione del bisettore. Sul bordo d'uscita lo spessore risultante della sezione tra le due creste è così già eccessivo all'inizio dell'apertura. I vicini regolari conservano inoltre la componente tangenziale derivata dal bisettore durante le quattro medie di BuildBLWallFrame. Occorre risolvere insieme il moto dei due lati e la forma della nuova sezione.

Letti BuildBLWallFrame, la legge di ColumnStep, FirstAdvanceOrder, Advance, l'estensione elastica della superficie, ApplyBLTransition, RowMetric, NodalMeasures, la riproduzione delle colonne con i dati di 690030 e 690032, il controllo dei lati forzati, la scomposizione delle sezioni e la diagnosi delle inversioni. Gli indici della triangolazione seguono l'ordine originale della base. Le metriche per i controlli in questo esperimento privato derivano dalla parete e dalle quote di progetto a metà passo. L'incremento della pelle viene tenuto fisso per il confronto e andrebbe ricalcolato nella ricostruzione dell'esterno.

A parità di posizioni della prima cella, sequenze di altezze, terminazioni osservate e criteri, risolvere per le velocità una diffusione sulle falde tagliate dalle creste. Bloccare i punti sulle giunzioni non separabili, sui bordi e oltre la profondità di influenza delle due falde. Conservare il passo lungo la normale regolare. Sulle falde che si aprono imporre come dato la direzione del proprio settore. Valutare tutte le stazioni modificate e i loro vicini, comprese quelle che precedono la separazione. Il campo usa la geometria e le profondità delle colonne, senza leggere la sorgente di h₀.

Dal primo punto di ogni colonna alla quota di apertura il moto del vertice di cresta è quello del controllo. Sia a il vettore fra queste due posizioni. Su ciascun raggio di versore r e tangente angolare t si rimuove la componente di a lungo t. Il primo punto nuovo avanza quindi del passo richiesto lungo r rispetto all'ultimo vertice indiviso. Gli incrementi successivi sono radiali. Il nuovo profilo elimina l'allargamento tangenziale accumulato tra le due creste sulle facce piane. La distanza dall'apice al primo arco impone anche un limite all'angolo tra raggi consecutivi. Per un intervallo di semiampiezza b è sufficiente imporre |a| sin² b inferiore all'avanzamento per cos b, verificando comunque ogni elemento nello spazio.

Richiedere gli stessi segni dei controlli, corrispondenza delle sezioni anche nel verso opposto, prima cella invariata e riduzione delle violazioni nelle due famiglie di celle e sui 602 lati. Salvare i primi rifiuti con orientamenti, quote, spostamenti, cause e distribuzione per strato. Una sola inversione esclude l'adozione diretta. Non confondere la fattibilità cinematica con la prova del raccordo H8 o l'assenza di contatti.

## Esito R5, 30 dicembre 07:49 CET

Prova privata esclusa. Le sedici verifiche della triangolazione di raccordo e i tre controlli radiali sono superati. Il calcolo [a un core](transport.time) è durato 21,16 s compresa la verifica dei dati e ha richiesto 539.364 KiB RSS. Per riprodurlo riunire i file firmati di [fan](../fan/trial.sha256) e [transport](programme.sha256), verificare gli [ingressi](../fan/inputs.sha256) nella cartella dei checkpoint e lanciare `python3 -Bu transport.py CARTELLA`. [Log con i primi elementi](transport.log) e [firme](results.sha256). I conteggi comprendono solo le stazioni dopo la prima sui pannelli raggiunti e le nuove strisce. La popolazione è più ampia di quella di fan. Gli scarti sulle proposte con inversioni sono descrittivi.

| Zona | Celle | Invertite | q o J | L | Unione |
|---|---:|---:|---:|---:|---:|
| [M6](layer-1.csv) prima | 227.706 | 0 | 2.989 | 10.925 | 13.055 |
| Falde trasportate | 227.706 | 1.341 | 6.368 | 9.475 | 12.174 |
| Nuova striscia | 24.180 | 2 | 2.414 | 12.495 | 12.614 |
| [CRM-HL](layer-2.csv) prima | 1.466.386 | 0 | 38.231 | 442.545 | 442.601 |
| Falde trasportate | 1.466.386 | 108 | 379 | 272.371 | 272.427 |
| Nuova striscia | 775.028 | 12 | 10.177 | 107.781 | 108.006 |

Le aperture costano 4.778 punti M6 e 140.631 CRM-HL. Per i [602 lati obbligati](forced.csv) di CRM-HL si misura la lunghezza sul campo tangenziale di partenza, sui due lati dove presenti. Da 602 a 1 sopra 1,8. Tra 9662 e 25547 si scende da 21,723 a 1,438, il contributo di partenza dell'interfaccia rientra. L'eccezione 5755–5756 corrisponde a un lato di parete lungo circa 9,18 in alla radice alare, L da 6,00853 a 6,00853, entrambi i vertici raggiungono 22 stazioni su uno spessore locale di 0,4 in. La modifica dei settori risolve il limite imposto dall'apertura lungo lo spigolo d'uscita ma non assicura le lunghezze finali di tutte le celle. Il conto dei tetraedri include anche normali e diagonali.

Prime inversioni al livello 16 su entrambi i casi. Sul pannello M6 6671 il passo di 4391 ha proiezione +55,04 µm sulla normale iniziale e −67,61 µm su quella della terna da avanzare. Sul pannello CRM-HL 78207 per 1886947 le proiezioni sono +0,016219 in e −0,004205 in. In nessuna delle 1.341 e 108 inversioni il moto va all'indietro rispetto al pannello originale. In 1.244 e 92 si ribalta la sezione superiore, 658 e 49 includono una colonna terminata, 243 e 30 coincidono con l'apertura di un settore. Nella striscia le due inversioni M6 seguono una terminazione. Le 12 di CRM-HL coincidono tutte con l'apertura. I gruppi non sono disgiunti.

Un trasporto definito una volta sulla parete non controlla l'area orientata della sezione corrente. L'effetto è presente già prima degli arresti. Su M6 peggiorano sia gli scarti di forma sia gli scarti totali. Le stazioni con apertura o arresto richiedono libertà di cambiare l'incidenza fra le due sezioni, con vincoli geometrici al passo corrente. Nessun aggiornamento al solver e nessuna deroga. Il calcolo non convalida i contatti o il nuovo volume esterno.
