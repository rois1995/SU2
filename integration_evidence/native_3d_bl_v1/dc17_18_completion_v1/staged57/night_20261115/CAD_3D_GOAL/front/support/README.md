# Apertura e terminazione delle sezioni a quote diverse

## R4, 54d287c8df e 690260

Nelle stelle firmate dell'evento 2 HLPW5 il risolutore del raccordo di 690239 si arresta con 295 vincoli residui dopo l'intero lavoro consentito. I 441 punti coinvolti corrispondono a 141 colonne identificabili sulla superficie. Delle 66 terminate prematuramente, 60 si sono fermate per invalidità dello strato e sei per il volume. Per 131 colonne su 141 esiste un arresto anticipato nella stella superficiale chiusa del punto. I 242, 241 e 327 incidenti punto-pannello appartengono ad ala inferiore, superiore e bordo d'uscita esterno. Alla quota 21 il punto 21969 ha percorso circa 0,39 in su 1,499. Il vicino 21972 raggiunge 1,499 in in 29 passi. Questi dati sono rilevanti anche se il primo vicino non genera un arco.

Verificati AdvanceTriangle, gli arresti per parete, strato, volume e spessore, la legge ColumnStep, i dati in ingresso a Layout, Section::Advance, Extension, Sections::Grow, Normals, Join, Recover, la ricombinazione, le protezioni, i controlli di quota e la distribuzione MPI. Il criterio precedente apre il settore quando la separazione prevista raggiunge l'unità metrica. Il prolungamento impone pieno raggio residuo anche in presenza di una colonna contigua fermata per ingombro o per invalidità. La stessa ricostruzione delle stazioni determina sia la direzione metrica sia il centro delle aperture. Usare per entrambi l'effettivo livello di nascita.

Preservare la legge normale e gli arresti necessari. Misurare la distanza sulla parete da arresti geometrici o estremi incompatibili della cresta lungo i lati della triangolazione. Usare la minore fra le distanze disponibili per limitare il raggio di influenza e lo spostamento imposto rispetto all'estrusione convenzionale. Un punto già fermo per ingombro non riceve lo scorrimento delle falde circostanti. Far nascere il settore alla prima **stazione intera** in cui il raggio residuo rientra in tale distanza e l'apertura ha significato metrico. Se non c'è spazio per un intervallo mantenere lì la colonna convenzionale. La prima cella resta comune. Misurare l'effetto sul numero e sulle quote di apertura, sugli arresti, sullo spessore e sulla coda grave ai due lati. La pianificazione è una previsione, non un certificato di contatto. Conservare il controllo esatto di positività e il controllo di tutti i triangoli condivisi.

L'avanzamento comprende anche la correzione di [advance](../advance/README.md) per i punti di sezione a cui il volume impedisce di avanzare. Misurare separatamente il suo effetto sulle stazioni ancora convenzionali e confrontare il successivo raccordo con i due controlli precedenti. Nessuna conclusione causale sul contributo individuale dei due cambiamenti al risultato finale globale.

## 690263, secondo evento CRM-HL

Dati [del controllo](../../goal_sections1/goal_crm2-2/report.log) e [della nuova prova](../../goal_fans2/goal_crm2-2/report.log), sulla stessa base. Il raccordo che in 690239 si fermava prima di H8 raggiunge zero vincoli violati al passo 17. Fra le 2.271 aperture previste, 126 sono su estremi bloccati, 307 non hanno abbastanza spazio per un intervallo, 1.838 si aprono, di cui 105 in ritardo rispetto al primo livello di ampiezza metrica unitaria. I [raggi](../../goal_fans2/goal_crm2-2/rays.csv) iniziano al livello 14. Le 5.546 linee aggiuntive e le 13 fusioni portano il fronte da 125.691 a 131.224 vertici. Errore assiale massimo in unità di passo 1,770e−12, spostamento tangenziale massimo 3,086 passi. H9 superato su tutte le 250.775 facce, intervallo 0,914634–1,07999935.

| Indicatore | 690197 | 690263 |
|---|---:|---:|
| Celle | 30.701.717 | 30.833.517 |
| Respinte strict, BL + raccordo + esterno | 346.371 + 58.451 + 15.434 | 329.610 + 52.926 + 16.008 |
| Totale strict | 420.256 | 398.544 |
| Forma, q oppure J | 49.078 | 52.450 |
| Solo lunghezza | 371.178 | 346.094 |
| J inferiore a 0,0125 | 5.190 | 6.586 |
| J minimo | 7,849e−6 | 8,699e−11 |
| L massimo | 42,2523 | 38,8974 |
| Spigoli distinti con L oltre 4 | 12.279 | 10.557 |
| Componenti di celle con difetti | 23.210 | 24.177 |
| Colonne ferme prima del limite | 867 | 1.097 |
| Colonne sotto metà spessore locale | 283 | 208 |
| Triangoli con salto di frazione di spessore oltre 0,5 | 1.020 | 862 |

[measure.py](measure.py) legge in sequenza le due directory firmate, partendo dal percorso del nuovo evento sotto la cartella di riproduzione, con goal_sections1 allo stesso livello di goal_fans2. [Esito](../../goal_fans2/goal_crm2-2/motion.log) con 1.917 incrementi corretti, scostamento assiale massimo 1,275e−13 in e nessuna prima riga modificata. Dopo il risolutore restano 635 violazioni volumetriche contando anche le ripetizioni, 409 con segno errato. Sono proposte scartate. Le 908 terminazioni per il volume, 155 per lo strato e 34 per collisione sono conteggi di colonne. La distribuzione di spessore migliora sulla maggior parte dell'area danneggiata, ma il minimo passa dall'8,88% al 7,67% dell'obiettivo.

R5. Esito negativo di qualità, con la prima anomalia grave nella [cella 41968732](../../goal_fans2/goal_crm2-2/witness.csv) del livello 21, lato superiore dell'ala vicino alla fusoliera. [slab.py](slab.py) verifica le firme delle sei partizioni, incrocia il vertice avanzato con la faccia parziale e [ricostruisce le due altezze](../../goal_fans2/goal_crm2-2/slab.log) a partire dai dati dell'evento. La correzione tangenziale accetta un tetraedro quasi complanare. Questo esclude la promozione della variante privata. La [prova successiva](../volume/README.md) vincola entrambi i lati dello spostamento e consente di ricostruire il volume prima della terminazione.
