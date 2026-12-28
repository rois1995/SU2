# CAD 3D · Decisioni per chiudere la prima fase

28 dicembre 2026 · [Obiettivo](order.md) · [Stato dei controlli](STATUS.md) · [Dossier tecnico](README.md) · [Questioni al reviewer](../QUESTIONS_FOR_REVIEWER.md)

**Raccomandazione.** Mantenere la protezione dai ripiegamenti. Per correggere una regione curva serve poter cambiare insieme i triangoli di parete e i tetraedri che li sostengono. Le prove delimitano dove basta riusare gli operatori esistenti, dove occorre includere le celle vicine e dove la geometria di riferimento impedisce di scegliere una triangolazione.

Il binario di produzione esaminato arriva a `8d34cdbcd7`. Le proposte sotto ricadono in R2 di [AGENTS.md](../../../../../../AGENTS.md). Le prove sulle copie non hanno modificato gli operatori di produzione. Nessuna mesh sperimentale è stata usata per il trasferimento o il calcolo CFD.

## HLPW5 TC1 con STEP

### Che cosa cambia sulla stessa porzione di fusoliera

La [prova a due rank](README.md#ownership-on-the-captured-aft-cavity) taglia 2.692 tetraedri attraverso lo spigolo 323–368. Le cifre indicano il residuo alla fine dei due passaggi. Le celle migrate misurano il lavoro di distribuzione. La partizione è riprodotta per la prova, perché il checkpoint pre-BL v1 non registra il proprietario di scrittura.

| Prova | Vincolo e operazione | Celle migrate | Fuori soglia | Massimo in | Decisione |
|---|---|---:|---:|---:|---|
| A | Taglio iniziale, disponibili 36 delle 456 celle selezionate | 0 | 23 | 1,18980 | La frontiera blocca la stella |
| B | Due chiamate a FocusBorders, disponibili 437/456 | 1.676 | 13 | 0,54925 | Resta lo spigolo 261510–1552598 |
| B | Assegnazione degli estremi e di quattro apici, 456/456 | 420 | 12 | 0,54925 | Occorre ancora accedere ai vertici interni condivisi |
| C | Operatori attuali con intera zona e opposti, 582/582 | 528 | 12 | 0,54925 | La sola proprietà non elimina il massimo residuo |
| D | Stesse 582 celle con riconnessione su copia | 528 | 8 | 0,25653 | Migliora, ma supera ancora 0,05 |

I [tempi di scambio misurati](aft-m2.log) sono 0,186 s per FocusBorders e 0,176 s per le stelle degli estremi e dei quattro apici. Il rapporto fra il massimo delle celle locali e la media scende da 1,70 a 1,55 e 1,39 rispettivamente. Il picco di memoria modellata per rank sale da 4.640.048 a 5.737.952 byte passando da FocusBorders alla scelta mirata. Sulla prova D lo [scambio degli opposti](aft-paired-j2.log) ha richiesto 0,204 s, con un rapporto di 1,31 e 89.121 controlli di contatto al secondo passaggio. La prova conosce a priori l'insieme da trasferire. Il costo di determinarlo in parallelo resta da misurare.

Nel [controllo a un proprietario](aftplans/trial/run.log) la regione osservata contiene 228 triangoli, di cui 32 fuori soglia. La coppia di proposte 1067 e 306736 e due passaggi di produzione lasciano entrambi 13 violazioni e un massimo di 0,54925 in. Qui conviene verificare la disponibilità distribuita delle stelle prima di introdurre un altro operatore.

### Quando servono celle oltre la stella

Per ciascuna riga i due rami ripartono dallo stesso volume, con gli stessi vertici e gli stessi limiti. In tutti e tre il primo rifiuto rilevante è `NoExistingReconn`. Nessun tetraedro aggiunto attraversa il contorno fisico congelato. Il conteggio delle celle sostituite include già le celle vicine liberate. Il limite di 128 rimane attivo.

| Regione e spigolo | Soluzioni escluse a guscio fisso | Vicini necessari nella prova | Tet prima → dopo | Minimo rapporto | Fuori soglia prima → dopo | Massimo prima → dopo, in |
|---|---:|---:|---:|---:|---:|---:|
| [6 · 142130](aftplans/vol6p/trial.log) · 591–857 | 16 | 1 | 15 → 25 | 0,023369 | 10 → 0 | 0,597589 → 0,021044 |
| [6 · 210093](aftplans/face6west/vol6p/trial.log) · 551–813 | 16 | 2 | 15 → 27 | 0,006028 | 10 → 0 | 0,658731 → 0,023210 |
| [7 · 306766](aftplans/vol7/trial.log) · 261510–1552598 | 80 | 2 | 30 → 44 | 0,004756 | 14 → 0 | 0,549247 → 0,045501 |

La dimostrazione di impossibilità riguarda **solo** quei contorni, le 112 triangolazioni ammissibili considerate e i vertici disponibili. La [verifica delle prime due famiglie](aftplans/independent/verify.log) e [quella di 210093](aftplans/face6west/verify.log) sommano pesi interi sulle facce orientate. Ogni tetraedro positivo ha somma non negativa, ogni guscio candidato ha somma negativa. Le facce interne si cancellerebbero a coppie. Aggiungere tentativi sul medesimo guscio non può chiuderlo. Sulle tre copie ampliate la correzione tiene anche al passaggio successivo.

### Quanto migliora l'intera superficie

Le cinque proposte sulla copia privata cambiano 53 triangoli e sostituiscono 79 tetraedri con 115. I [261.510 confronti di contatto](aftplans/five.log) non rilevano conflitti. Con gli stessi 27 supporti attivi e le stesse tolleranze, **tutte e tre le superfici violano il vincolo geometrico**.

| Stato della copia | Triangoli oltre soglia su 394.194 | Max mesh → STEP, in | Campioni inversi oltre soglia | Max STEP → mesh, in |
|---|---:|---:|---:|---:|
| [Originale 688969](bidir.out) | 405 | 1,18980 | 977 / 13.890.165 | 0,54667 |
| [Due regioni 689071](aftplans/paired/bidir.out) | 381 | 1,18980 | 938 / 13.890.947 | 0,54667 |
| [Cinque regioni 689151](aftplans/five/bidir.out) | 352 | 0,42504 | 874 / 13.893.829 | 0,16696 |

Il campionamento inverso è adattivo. Sulla terza copia restano senza prova continua 317.107 triangoli e 5.551.118 celle del CAD. Il massimo in avanti è sul triangolo 1656 a (2318,384 · 54,422 · 251,236) in. Quello inverso è sulla faccia 7 a (2318,549 · 55,450 · 284,233) in. Sono due punti distinti della fusoliera posteriore.

### Quali zone restano sulle parti invariate

Il [conteggio](witness-area.log) usa l'area intera dei triangoli con violazioni osservate. La porzione effettiva oltre soglia entro ciascun triangolo resta ignota. Per dare più peso ai grandi difetti, per ogni triangolo ho moltiplicato l'area per l'eccesso relativo `d_max / tol_marker − 1`. I 53 triangoli interessati dalle proposte pesano il 23,54% dell'area e il 65,11% dell'eccesso iniziale.

| Marker | Vertice / corda / interno | Area dei triangoli, in² | Massimo, in | Tolleranza, in |
|---|---:|---:|---:|---:|
| Fuselage | 65 / 96 / 8 | 576,62 | 0,425044 | 0,05 |
| WingLower | 0 / 27 / 0 | 33,16 | 0,093859 | 0,02 |
| WingUpper | 0 / 61 / 0 | 172,40 | 0,122747 | 0,02 |
| WingTip | 0 / 94 / 1 | 6,63 | 0,290841 | 0,01 |

I due marker del bordo d'uscita hanno zero violazioni campionate in avanti. La [lista dei massimi fisici](aftplans/five.log) distingue i marker. In fusoliera 59 vertici distinti spiegano 65 triangoli. Sono legati al singolo spigolo originario 4971 fra 1473 e 1474. Gli estremi [proiettano su due curve STEP diverse](curve-after.log), la 51 e la 52, con un vertice comune. Gli stessi dati escludono una catena utilizzabile restando sulla singola faccia prevista. Conservare il piano di simmetria e trattare insieme le facce incidenti prima di scegliere un punto della curva.

### Perché uno split della curva non basta sul WingTip

Tre regioni comprendono 65 dei 95 triangoli fuori soglia. Il [posizionamento sulla geometria originale](tip_active/projection.log) riesce su tutti e tre gli spigoli vincolati. Gli estremi coincidono con quelli del volume pre-BL salvato. Su questo volume tutti i [26 tetraedri figli](tip_active/volume.log) sono positivi e il loro rapporto minimo supera 0,004.

| Regione | Estremi | Curva STEP | Spostamento dal centro corda, in | Rapporto minimo dei figli | Primo ostacolo geometrico |
|---|---|---:|---:|---:|---|
| 12466 | 8235–8236 | 138 | 0,0002332 | 0,04837 | La metà verso 8235 resta senza triangolo |
| 330521 | 25525–25526 | 142 | 0,0000116 | 0,07414 | L'unico triangolo candidato conserva la vecchia corda, senza secondo triangolo incidente |
| 330444 | 25523–25524 | 142 | 0,0004100 | 0,07116 | Entrambe le metà restano senza triangolo |

Il [confronto prima e dopo l'inserimento](tip_chart/result.log) non trova alcuna triangolazione sulla faccia 32 nei tre contorni. Anche esaminando separatamente i [27 supporti per i triangoli incidenti](tip_chart/screen.log), resta il vincolo indicato in tabella. Questa è una prova sui vertici disponibili e sui punti proposti, con un supporto per triangolo. Il codice non ricostruisce dal checkpoint la causa storica di rifiuto o la metrica composta.

Per il prossimo esperimento serve consentire altri vertici interni della superficie o coinvolgere triangoli adiacenti, conservando su entrambi i lati le tracce di WingLower e WingUpper. La scelta richiede revisione prima di intervenire sul solver.

## ONERA M6 con IGES

Stesso stato pre-BL di [688973](m6-688973.log), 15.833 triangoli di parete, 214.692 tetraedri, soglia 0,1 mm. Ho usato il modello con bordo d'uscita a spessore finito compatibile con le coordinate della mesh. Quest'analisi non modifica il controllo separato NativeMapped.

| Prova | Prima limitazione | Lavoro osservato | Violazioni M→S / S→M | Massimo M→S, mm |
|---|---|---|---:|---:|
| A | Costruzione distribuita originale | 6 rank | 18 / 208 | 0,485247 |
| B | [Stella completa](m6reader/ms1/result.log), 7 rifiuti di posizionamento, 3 di distanza e 2 di validità | 12 spigoli, un proprietario | 18 / 208 di partenza | 0,485247 |
| C | [Selezione ordinaria](m6stage/selective/result.log) oppure [scansione completa](m6stage/direct/result.log) | 2 oppure 14 riconnessioni, rimangono i 12 spigoli | 18 / 208 oppure 20 / 219 | 0,485247 |
| D | [Due transazioni C++](m6plans/expanded/result.log) su supporto ammissibile | Incluse 3 celle per completare il bordo | 10 / 94 | 0,27609 |
| D su ipotesi geometrica | [Sei regioni](m6free/cert.log), con più supporti ammessi fra i campioni | 33 → 25 tet, 10.725 confronti | 0 / 5 | 0,0996503 |
| D su ipotesi geometrica | [Sette regioni](m6second/m6free/witness/cert.log), compreso il triangolo 7380 | 35 → 27 tet, 11.556 confronti | 0 / 0 | 0,0996503 |

**La prova di distanza sulla copia ora copre l'intero dominio nominale.** Il certificatore SU2 lascia ancora 15.832 triangoli e 860.479 celle del CAD senza dimostrazione. La [prova indipendente 689174](m6bounds/README.md) racchiude invece 216.862 porzioni CAD e tutti i 15.833 triangoli entro 0,1 mm nei due versi. Il confronto richiede 27,95 s su un core, dopo aver preparato le superfici. Il modello IGES ha [30 spigoli senza adiacenze condivise](interfaces-scan.log). La distanza dall'unione delle otto facce non dimostra l'identità di corpo, bordo o vincolo attraverso una giunzione. L'ammissione in produzione resta aperta.

Ho verificato anche la possibilità di preparare un riferimento con topologia già cucita. [Due prove OCCT](m6bounds/join.log) alla precisione del kernel, con e senza le tolleranze locali importate, lasciano 22 spigoli liberi e due gusci. Fra le quattro coppie ottenute mancano 0/1, 1/4, 1/2 e 4/5. I casi 5171, 5972 e 2777 richiedono queste adiacenze. La scelta più prudente è acquisire una B-Rep di riferimento con le giunzioni convalidate e lo stesso bordo d’uscita, verificando la copertura rispetto al modello originale prima del riuso.

Conservare [7380](m6free/inverse.log) come regressione. Il campionamento diretto ordinario non rilevava il difetto. Cinque campioni inversi, tre punti distinti, lo localizzano sullo stesso triangolo. Il campionamento più fitto in avanti conferma 0,100783 mm. Dei tre scambi possibili, [solo quello sullo spigolo 66257–67937](m6free/local.log) riduce il massimo inverso osservato e rimane sotto soglia in avanti.

## Intervento minimo da sottoporre a revisione

1. **Proprietà e scelta delle celle.** In `FocusBorders`, `RunCADPatches` e `RunCADMultiApexReconnection` verificare prima che lo stesso proprietario disponga di tutta la stella, compresi gli opposti necessari. Misurare le celle migrate e lo squilibrio. Trattare i bordi MPI incompleti come proposte da rimandare. I numeri non giustificano altri passaggi globali alla cieca.
2. **Ricostruzione simultanea.** Nei casi dimostrati estendere solo attraverso le facce interne che impediscono la riconnessione. Valutare sulla copia di `PatchRepair` l'intero contorno prescritto, segno esatto, contatti locali e remoti, associazioni e ritorno allo stato iniziale in caso di rifiuto. La ricerca combinatoria offline prova l'esistenza di soluzioni. Prima dell'integrazione serve una regola deterministica per generarle entro i limiti di lavoro e memoria. Nessuna di queste prove richiede un nuovo vertice volumetrico.
3. **Supporto CAD.** In `CADModel3D`, `StateSurfaceGeometry` e `BoundaryParameterState` distinguere una giunzione regolare validata da una feature fisica. Per M6 scegliere fra una sorgente con topologia cucita verificata e una validazione esplicita delle adiacenze all'importazione. Mantenere la tracciabilità delle curve e del dominio trimmato. La sola distanza dal punto più vicino può mascherare uno scambio di corpo. Le [misure dei parametri sulle due rappresentazioni](m6bounds/summary.log) mostrano perché bisogna verificare la corrispondenza in coordinate fisiche. Sul bordo 75 della faccia STEP 18 il disaccordo allo stesso parametro è 1,299 mm. Il punto 3D trova una rappresentazione sulla curva della faccia entro 0,00120 mm con un parametro diverso.
4. **Prova continua.** In `CertifyHausdorff` servono limiti superiori su tutto il dominio trimmato in entrambe le direzioni, con gli stessi marker e le stesse unità. Mantenere la distinzione tra violazione dimostrata e copertura incompleta. Usare [la regressione con e senza 7380](m6bounds/control.log), il foro nel piano, la porzione mancante e i cambi d'ordine MPI prima di usare la prova per l'ammissione.
5. **Ripartenza e verifiche condivise.** Decidere come rendere equivalente la proprietà delle celle tra memoria e `ReadBLFreeBase`. In v1 i proprietari non sono salvati. Verificare anche la scelta del riferimento piano e il riavvio CFD, che differisce già in seriale. Tenere separati i confronti GQ, G3, saved_current e G5 con i riferimenti storici. Restano falliti.

Le modifiche di produzione vanno riesaminate sui due casi completi fino al confronto del secondo evento isolato, inclusi qualità, strato limite, H9, trasferimento e prosecuzione del flusso. Il 2D di scenario e la campagna prestazionale seguono l'accettazione 3D.
