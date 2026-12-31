# Pieghe su un tratto regolare della fusoliera

## Controllo privato sul primo evento di 690434

Campione dal [checkpoint firmato](wall-1.sha256) di 3b07ead7e2 prelevato dopo la chiusura dei file di parete, durante la prova completa. Le dodici firme coincidono con il manifesto finale di 690434. [Ricalcolo](comparison.log) con Python 3.12.14, NumPy e Gmsh 4.13.1 a un thread, 14,30 s, 528.376 KiB. Verificare [le firme](checks.sha256) da questa directory. In un'area vuota con i quattro moduli locali, i tre lettori di goal_iges6 nello stesso percorso Python e lo STEP originale indicato da cad.py, eseguire `python3 -B slide.py DIR_CHECKPOINT 1`. Il manifesto della parete deve trovarsi in DIR_CHECKPOINT insieme ai suoi dodici file. Il lettore riconosce la faccia STEP per coordinate e parametri UV. Tabelle e numeri locali di questa prova si riferiscono solo al checkpoint indicato.

Fra 83.307 colonne, 221 terminano anticipatamente e 58 raggiungono meno della metà dello spessore locale. Di queste 58, 27 sono opposte a una diagonale condivisa con distanza fra gli apici inferiore al 10% della sua lunghezza e 38 al 25%. Ogni vertice conta al massimo una volta. Si tratta di un'associazione, il semplice rapporto non identifica la causa dell'arresto. R3, nel primo esame manuale il lettore sceglieva il primo lato incidente. La selezione riproducibile minimizza il rapporto fra distanza e lunghezza fra tutte le coppie della colonna peggiore.

Il vertice 266389 a X = 1.395,814 in raggiunge 0,409307 in su 4 in, 23 strati. L'altro apice 317812 raggiunge 0,592162 in, 25 strati. Le prime altezze sono uguali a 0,00125463 in, con progressione 1,2. I due vertici di supporto CAD 6 distano 0,201758 in attraverso la diagonale 1121–266413 di 6,885923 in, priva di traccia protetta. Sullo STEP, importato separatamente in mm e riportato in pollici, le quattro distanze dalla stessa superficie sono sotto 7e−13 in. L'angolo massimo fra le normali CAD nei quattro punti è 3,23°. Il diedro fra i triangoli è 57,38° malgrado il massimo campionato di 0,048728 in entro la tolleranza 0,05 in.

## Confronto a connettività fissa

Due stelle complete sul proprietario 0, otto facce e quattordici tetraedri prima del BL. I due apici mobili non condividono tetraedri. Provati i passi 0, 1, 1/2 e 1/4 verso ciascuna proposta, con proiezione e verifica del trimming. Segni con razionali esatti sui float effettivi. Distanze STEP ai tre punti medi e al baricentro, controllo dei parametri trimmati, q e J e lunghezza metrica su tensori nodali congelati. Il costo prismatico usa la miglior sequenza di tre avanzamenti su sei, altezza metrica normale unitaria, lunghezza alla base, q e J. Le diagonali sono misurate a parte.

| Metodo e passi | Diedro ° | Max campionato in | q min | J min | Rifiuti volume | Peggior costo prismatico |
|---|---:|---:|---:|---:|---:|---:|
| Originale | 57,38 | 0,048728 | 0,06095 | 0,01246 | 5 | 2,643 |
| [Media dei vicini](centroid.csv) 1/2, 1/4 | 15,47 | 0,048500 | 0,06424 | 0,01459 | 4 | 2,655 |
| [Centro libero](free.csv) 1, 1/2 | 10,17 | 0,066362 | 0,03112 | 0,00342 | 5 | 1,935 |
| [Centro vincolato](bounded.csv) 1/2, 1/4 | 17,37 | 0,049046 | 0,06581 | 0,01306 | 4 | 2,411 |

Il [centro](center.py) massimizza la minima altezza relativa alla lunghezza del lato opposto nel piano tangente. Il dominio vincolato è l'intersezione dei semipiani di volume positivo e dei vincoli linearizzati di distanza firmata dalle corde e dai baricentri. Le distanze vanno ricontrollate dopo proiezione. A passo intero il punto vincolato porta a 0,050008 in e J minimo 0,00251. Delle 16 combinazioni, comprese le posizioni iniziali, mantengono segni, estremi q/J/L e numero di rifiuti, tolleranza sui campioni, massimo e somma degli eccessi di costo prismatico e diagonali entro il maggiore fra riferimento e soglia, rispettivamente 4, 4 e 8.

La prova indica che la posizione delle linee alla parete può incidere sulla piega anche a numero di punti e connettività fissi. Non dimostra ancora il recupero dello spessore, la fedeltà bidirezionale, l'assenza di contatti né la qualità dopo trasferimento del sensore. Lo strict fallisce in tutte le proposte positive. Valutare il movimento nella stessa transazione di parete, conservando i controlli reali di cavità e la proiezione del sensore prima dell'estrusione.

## Secondo evento sulla stessa versione

Stesso codice, selezione sulla colonna di spessore relativo minimo fra 125.639, stessa sequenza di proposte senza scelta manuale del punto. [Firme](event2/checks.sha256) e [inventario della seconda parete](event2/wall-2.sha256), 12 firme su 12 confermate dal manifesto finale di 690434. Eseguire il comando del primo evento sostituendo 1 con 2 in un'altra directory. In 17,92 s su un core, 742.692 KiB. [Risultato](event2/comparison.log) su una stella diversa, otto facce e dieci tetraedri, proprietario 0. I quattro vertici hanno supporto STEP 7. La diagonale 261167–260861 priva di traccia protetta misura 7,08320 in contro 0,12998 in fra gli apici. Diedro 71,544° e differenza massima 4,779° fra le normali CAD. L'apice 1841836 a X = 2.171,753 in si ferma per incompatibilità col volume esterno dopo 0,258885 in, il 14,29% dello spessore locale. L'altro apice 261431 raggiunge la terminazione ordinaria.

| Metodo e passi | Diedro ° | Max campionato in | q min | J min | L max | Rifiuti volume | Peggior costo prismatico |
|---|---:|---:|---:|---:|---:|---:|---:|
| Originale | 71,54 | 0,041369 | 0,05138 | 0,00764 | 1,653 | 2 | 5,280 |
| [Media dei vicini](event2/centroid.csv) 1, 1 | 3,75 | 0,041369 | 0,35556 | 0,14104 | 1,308 | 0 | 0,726 |
| [Centro libero](event2/free.csv) 1, 1 | 2,99 | 0,041369 | 0,34688 | 0,18384 | 1,308 | 0 | 0,726 |
| [Centro vincolato](event2/bounded.csv) 1, 1 | 2,99 | 0,041369 | 0,34688 | 0,18384 | 1,308 | 0 | 0,726 |

Le limitazioni aggiuntive non sono attive su questa coppia. La diagonale peggiore del prisma retto passa da 1,937 a 1,648. La misura del volume si riferisce ai soli dieci elementi della cavità con tensori congelati. Ci sono 239 arresti, 68 sotto metà spessore. Dei 68, solo 6 hanno distanza relativa fra gli apici sotto il 10% e 13 sotto il 25%. La stessa configurazione locale può spiegare solo una frazione delle perdite. La prova completa deve valutare anche i cambiamenti nelle altre regioni.

## Quali pannelli sono cambiati tra E1 ed E2

[Calcolo indipendente](limits.py) sulle due basi senza BL di 690434. Dalla cartella CAD_3D_GOAL usare PYTHONPATH con goal_crm6 e publication/adaptive ed eseguire `python3 -B front/folds/limits.py checkpoints/goal_crm6 front/folds/limits.csv` su un thread. Le firme di wall-1.sha256 e wall-2.sha256 devono coincidere con quelle qui e in event2. [Impronte del controllo](limits.sha256), [tempi e minimi](limits.log), [pannelli e indicatori](limits.csv). La prima esecuzione in 7,30 s ha ricostruito i conteggi. La seconda aggiunge le dimensioni fisiche dei triangoli, 7,65 s e 406.436 KiB su un core. Nessuna nuova soluzione CFD.

Su ogni faccia e per ciascuna delle sette scelte del tensore dell'apice si misura il triangolo trasformato dalla metrica media di cella. Si usa il determinante della matrice di Gram dei due lati per l'area doppia e si applicano i [limiti superiori di q e J](../../publication/adaptive/foot.py) con e senza il vincolo di altezza di H9. Si massimizza il minimo di q/0,2 e J/0,05 sulle sette scelte. Un valore sotto 1 − 2×10⁻⁶ esclude l'intera famiglia. Un valore superiore non garantisce un apice ammissibile. La rimozione del vincolo serve a distinguere due cause matematiche, senza alcuna modifica di h₀. Verifiche interne su triangolo regolare, copia molto piccola e triangolo schiacciato. La popolazione è l'intera parete. I 448 e 78 pannelli esclusi, i due indici peggiori 165725 e 68180 e i minimi 0,11544075 e 0,14060424 coincidono con la [misura sulle celle effettive](../../publication/joint/README.md).

Sono identiche le coordinate di 74.770 su 83.307 vertici E1 e i tre vertici di 67.059 su 166.173 facce. Identificazione per terna di coordinate, senza affidarsi agli ID della partizione. Sui pannelli di E1 con tre punti presenti anche in E2, la colonna metric2 sostituisce soltanto i tensori con quelli del secondo evento, mantenendo posizione, h₀, prima direzione e mitra di E1. La colonna limited2 indica l'esclusione calcolata sui dati effettivi di E2 se anche la faccia rimane. I valori metric_area2 e area2_metric2 sono l'area doppia nella media dei tre tensori pre-BL di parete, misurata prima dell'incremento normale.

| Fusoliera E1, causa di esclusione | Pannelli | Angolo minimo mediano | Altezza triangolo mediana, in | Lato maggiore mediano, in | Conservano la faccia | Ancora esclusi cambiando solo M su queste facce | Ancora esclusi in E2 |
|---|---:|---:|---:|---:|---:|---:|---:|
| Anche ad altezza libera | 153 | 3,18° | 0,195 | 5,049 | 48 | 11 | 10 |
| Solo con vincolo di altezza | 283 | 13,74° | 0,590 | 3,217 | 190 | 2 | 2 |

Dei 436 pannelli della fusoliera, 170 perdono almeno un vertice, 28 conservano i vertici ma cambiano connettività, 238 rimangono identici. Dei 24 esclusi sulla fusoliera E2, 12 erano già esclusi fra questi 238. La mediana del rapporto di area metrica E2/E1 sulle 48 e 190 facce conservate è 8,88 e 9,32. Su 225 delle 238 il solo campo aggiornato rimuove la prova di impossibilità. Non si può attribuire l'intera differenza al miglioramento della triangolazione o alla sola altezza di prima cella. Nessun tensore di E2 è disponibile durante E1.

Nel primo gruppo tutti i 153 triangoli hanno un angolo sotto 10° e 73 sotto 3°. Nel secondo, 177 hanno ogni angolo sopra 10°. Perciò il numero totale di prismi fuori soglia non è sufficiente per scegliere dove intervenire sulla parete. Dare priorità a pieghe fisiche, perdita di copertura e angoli effettivamente sfavorevoli, distinguendoli dalle piccole aree nella metrica corrente. Conservare lo strict su entrambe le versioni. Il calcolo non propone deroghe di accettazione.

## Distanza da una giunzione e pendenza dello spessore

Il minimo di CRM-HL E2 dopo lo spostamento di parete in [690452](trial/README.md) cade sul vertice 254303. La [giunzione](trial/ridge.log) lunga 9,18232 in fra 5755 e 5756 è protetta tra WingLower e Fuselage. Il nuovo minimo era già presente, identico, tra gli arresti per collisione del solver in 690434. L'altezza sul triangolo rispetto alla giunzione è 0,25010 in. La distanza dall'estremo più vicino è 4,59783 in. Il rapporto 18,38 fra le distanze non si può dedurre dal solo diedro.

BuildBLWallFrame propaga sia la distanza dagli spigoli concavi sia il limite di pendenza 0,4 lungo i lati della parete. Sulla prima corona, con spessore Tₐ e Tᵦ alle due estremità di un lato lungo L, la pendenza ammette al terzo vertice il limite

    min per u in [0,L] di Tₐ + (Tᵦ − Tₐ) u/L + 0,4 sqrt((z − u)² + d²)

dove z è la coordinata della proiezione sulla retta e d la distanza trasversale. Ai soli estremi si ritrova il limite su grafo. L'analisi attraverso la faccia assume variazione lineare sul lato e usa le T originali dei due estremi. Valutazione singola di ogni triangolo, nessuna propagazione successiva, nessuna sostituzione delle T di produzione. Non si tratta di una misura della profondità realizzabile senza collisioni.

[Verifica](corners.py) dal dossier CAD_3D_GOAL con `python3 -B front/folds/corners.py result.csv goal_iges6 goal_crm6`. Confrontare con [i valori per gli arresti](corners.csv). [Ingressi e firme](corners.sha256). Casi di controllo interni con lato a valori uniformi, pendenza inferiore e superiore al limite, inversione del lato. Tutte le disuguaglianze sugli spigoli sono soddisfatte. In [corners.log](corners.log) dopo ciascun caso seguono terminazioni ordinarie, collisioni, invalidità dello strato, volume esterno e profondità sotto metà del limite sul grafo. Colonne del log in ordine di totale, diminuzione, limite attraverso faccia sotto metà del limite originale, diminuzione con entrambi gli estremi classificati concavi, diminuzione sotto metà con entrambi concavi. La classificazione degli estremi nel piano BL non identifica una traccia CAD.

| Evento | Pannelli con previsione diversa | Vertici con previsione diversa | Limite attraverso faccia sotto metà | Tra i vertici fermati prima di metà spessore |
|---|---:|---:|---:|---:|
| M6 E1 | 694/15.498 | 598/7.867 | 0 | 0 su 0 |
| M6 E2 | 933/20.565 | 836/10.402 | 0 | 0 su 0 |
| CRM-HL E1 | 15.937/166.173 | 13.338/83.307 | 9 | 6 su 58 |
| CRM-HL E2 | 15.603/250.670 | 12.076/125.639 | 6 | 4 su 68 |

Ai due estremi della giunzione T vale 0,4 in. La previsione attraverso faccia è 0,50004 in sul lato dell'ala, 0,50000 in sulla fusoliera. Le profondità E2 sono 0,40982 e 0,40982 in, con obiettivi locali 2,23913 e 1,87501 in. La pendenza sul triangolo vicino alla giunzione non è quella calcolata sui lati. Con una contrazione dei limiti al valore interpolato, gli stessi punti passerebbero dal 18,30% e 21,86% a circa 82% senza alcuna cella aggiunta. Non attribuire a tale cambio di denominatore un recupero di strati.

Sulla piega non fisica che interessa 1841836, il limite attraverso faccia scenderebbe da 1,81169 a 0,42340 in. Qui [il movimento della parete](trial/outcomes.csv) ha ristabilito la profondità di 3,82554 in. Il confronto esclude una riduzione generalizzata dello spessore sulla base della sola classificazione dei vertici o della distanza su un triangolo. L'informazione geometrica resta utile per prevedere una compressione. Controllare le terminazioni fisiche e le profondità assolute nella prova continua.
