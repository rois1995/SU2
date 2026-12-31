# Raccordo lungo una curva di quota sul fronte

## Ipotesi e prova falsificabile prima del riempimento

La [misura sulla base di 690380](../README.md) attribuisce agli arresti ordinari l'intera popolazione M6 di collegamenti lunghi oltre 4 fra quote non consecutive e la maggioranza su CRM-HL. Per isolare l'effetto sul raccordo, mantenere fermi entrambi gli estremi di ciascun lato del fronte finale. Tener conto degli strati effettivi nei due siti, della crescita e di h₀ locali. La domanda è se un vertice alla quota di ogni strato intermedio basti anche solo sul bordo. Scartare l'ipotesi come soluzione universale se esistono spigoli che richiedono necessariamente altri punti o una diversa traiettoria. La prova non cambia la metrica e non decide l'ammissione dei tetraedri.

Per una colonna i, scrivere Dᵢ per la profondità realizzata e Zᵢ(k) per la somma dei k incrementi della legge locale. Applicare a entrambe le distanze la stessa correzione di mitra della costruzione, incluse la prima quota e la limitazione del fattore dopo il primo passo. Se le colonne A e B terminano agli indici m e n, con n maggiore di m+1, valutare per m < k < n

    u = Z_A(k) − D_A
    v = D_B − Z_B(k)
    t = u / (u + v)

Il punto relativo t sul segmento fra i due terminali annulla l'interpolazione dei due scarti di quota. In questa ipotesi il campo di quota è lineare sul segmento, nel sistema di riferimento delle colonne. Prolungare numericamente la legge in A serve solo a definire la coordinata. La colonna A termina sempre in m. I valori u crescono, i valori v decrescono e le frazioni sono strettamente ordinate. La scelta richiede ancora la verifica delle quote effettive e dei vincoli quando le direzioni differiscono o i punti si sono mossi.

La lunghezza L del riferimento è l'integrale della norma con tensore P1 sul segmento, misurato sull'incidenza BL di lunghezza massima. Per additività, su n−m pezzi almeno uno è lungo L/(n−m) o più. Inoltre un segmento iniziale o finale di frazione f porta almeno f alla potenza 3/2 di L. Il minimo relativo è il limite per norma nulla all'estremo adiacente. Si ottiene integrando la radice della coordinata lineare. Aumentando la norma in quell'estremo aumenta la frazione di lunghezza accumulata. La norma massima di estremità è al più 1,5 volte la media, quindi per una frazione massima F nessun sottosegmento supera 1,5 F L. Il primo e l'ultimo intervallo possono avere frazioni molto diseguali. I limiti servono quando si conosce L senza i due tensori. Con i tensori disponibili il lettore integra ogni pezzo e verifica l'additività.

Usare gli spigoli distinti sulle due basi a sei processi e nei due eventi. Riconoscere il bordo dalla triangolazione terminale e attribuire le colonne solo se ID e stazioni coincidono senza ambiguità. Il ruolo e il massimo sono scelti prima della selezione degli spigoli sul bordo. Separare le terminazioni nominali sui due lati dagli ostacoli. Verificare contro edges.csv i denominatori per L oltre 1,8 e oltre 4, poi calcolare le frazioni e i limiti. Una necessità sul segmento rettilineo in campo P1 congelato non costituisce un limite per una nuova cavità capace di muovere il fronte. Un valore sotto soglia su questa linea non verifica ancora la triangolazione dei fianchi o il raccordo volumetrico.

Riferimenti di codice letti per questa prova su copia indipendente. ColumnStep, calcolo della mitra e ApplyBLTransition in CNativeLocalBL3D, RowMetric e At in CNativeLocalBLRows, MetricLength e NodalShape in CNativeLocalCore3DMeasures. Il sensore sulla pelle può aggiungere un vincolo di transizione che dipende dall'ultimo incremento realmente raggiunto. Il rapporto fra proiezione normale e passo locale da solo non dà L. Conservare il massimo misurato e i due limiti sulla stessa incidenza.

## Prova sui quattro stati di 690380

[Verifica delle firme e dei conteggi](../../../goal_roof8/reader.log). Fra gli spigoli BL con L oltre 4 e salto di almeno due strati, selezionare quelli che appartengono alla triangolazione finale del fronte. Tenere solo i due estremi che coincidono univocamente con colonne primarie in ID e quota. Le due colonne sono nominali se entrambe hanno completato la legge locale. Le due ultime colonne della tabella riguardano il rapporto fra profondità realizzate, alla stazione minore rispetto alla maggiore.

| Caso | Sul bordo | Analizzati | Entrambi nominali | L > 1,8 inevitabile | L ≤ 1,8 garantita sul segmento | L > 4 inevitabile | Rapporto mediano | Sotto 0,5 |
|---|---:|---:|---:|---:|---:|---:|---:|---:|
| [M6 E1](../../../goal_roof8/goal_iges3-1/bounds.csv) | 150 | 136 | 136 | 2 | 76 | 0 | 0,483 | 98 |
| [M6 E2](../../../goal_roof8/goal_iges3-2/bounds.csv) | 70 | 67 | 67 | 0 | 34 | 0 | 0,495 | 44 |
| [CRM-HL E1](../../../goal_roof8/goal_crm3-1/bounds.csv) | 2373 | 2353 | 1815 | 140 | 997 | 6 | 0,362 | 1991 |
| [CRM-HL E2](../../../goal_roof8/goal_crm3-2/bounds.csv) | 2732 | 2726 | 2105 | 84 | 1426 | 0 | 0,345 | 2263 |

Le due disuguaglianze a 1,8 lasciano una zona non risolta dai limiti. L'effetto sui tetraedri non è determinato. Su CRM-HL E1 la sola additività esclude 134 casi, la posizione delle quote ne esclude altri 6, con massimo limite inferiore 5,405 sul lato 2642709–2809085. Il salto è solo due. Entrambi gli estremi sono nominali, in prossimità di X 1211,99 in. Anche limitandosi alle due terminazioni nominali rimangono almeno 68 e 38 lati impossibili negli eventi CRM-HL. In questi sottogruppi i rapporti mediani delle prime altezze sono 1,139 e 1,096, quelli delle profondità 0,356 e 0,348.

Nessun lato fra quelli identificati oltre 4 ha un rapporto di profondità di 0,9 o superiore. Un diverso indice terminale a profondità quasi uguale non spiega il fenomeno osservato. Nel codice intervengono il vincolo di spazio fra superfici, il limite associato al più breve lato tangenziale e la regolarizzazione di pendenza 0,40. Le terminazioni per ingombro o per validità vengono dopo questi limiti. Ridurre globalmente la profondità non è un'opzione. Una nuova triangolazione deve anche consentire più di un intervallo tangenziale e intervenire sui fianchi e sull'esterno.

Riproduzione in directory sorella di goal_relax2. Copiare check.sh, check.sha256, contour.py e sections.py, con bridges.py dalla directory superiore e regions.py da goal_iges3. Eseguire `bash check.sh`. Le firme distinguono i quattro stati prima di iniziare. Per ricostruire il manifesto usare `bash sign.sh "$G"`. Tutti i risultati sono calcoli offline.

## Verifica della cavità di terminazione, piano prima delle misure

Un lato dal terminale A fino a B compare anche nei tetraedri degli strati e nei tetraedri esterni. Spezzarlo nel solo triangolo finale lascia una faccia non conforme. Spezzare tutti i collegamenti interni da A in modo indipendente introduce più punti a quote ravvicinate. Provare la sostituzione congiunta dell'intera stella di A. Sulle colonne più lunghe B e C di un pannello ABC lasciare intatte tutte le quote. Al termine di A, sostituire la sezione ABC con il quadrilatero P, B, C, Q. P e Q avanzano sugli spigoli terminali AB e AC. Partono entrambi da A e si uniscono a B e C alla loro ultima quota. Con C già terminata la sezione diventa P, B, C. Le due facce incidenti allo stesso lato usano gli stessi punti e la stessa diagonale laterale. Le facce della sezione precedenti l'arresto rimangono invariate.

Mantenere la tetraedrizzazione delle facce laterali opposte ad A deducendola dai tetraedri di partenza. Provare le due diagonali del quadrilatero e ordini di avanzamento compatibili con le celle adiacenti. Sul lato esterno partire dal tetraedro avente A e il primo punto di ogni lato uscente, poi avanzare una volta per ogni intervallo successivo. Lo stesso ordine dei punti P e Q fissa le diagonali di raccordo su entrambi i lati. Rifiutare l'intera cavità se manca una cella, se il contorno cambia oppure se una cella si inverte. Non toccare facce fisiche, creste o strisce aperte in questo primo confronto.

Usare la legge di quota precedente, i tensori misurati dopo il vincolo geometrico e l'interpolazione P1 a ciascun livello. Separare le incidenze della stessa coppia di vertici. Distinguere le colonne con un solo arresto anticipato dai dislivelli fra due terminazioni ordinarie. Verificare anche la regione esterna a ogni proposta. La prova è falsificata da un aumento sistematico dei difetti di forma, dal trasferimento delle code al volume esterno o dall'assenza di cavità conformi utili. Un punto per quota resta una prima misura del beneficio possibile. Le disuguaglianze sui quattro stati di 690380 escludono che sia sufficiente per tutti gli spigoli.

Fonti aggiuntive verificate nella candidata 5c8d4ea84b. AdvanceTriangle sposta un vertice alla volta sulla faccia orientata e registra l'apice in posizione 3. La corrispondenza con i vertici del pannello è nei due bit per angolo di BLRowCell. Survey distingue celle normali, strisce, celle riconnesse e celle esterne. La stella completa arriva dal secondo passaggio di measured.inc unendo i sei proprietari. I tensori in un pannello possono differire fra due righe consecutive. Conservare tali differenze. L'esperimento offline richiede una successiva verifica con le primitive di orientamento esatto e di contatto prima di qualunque uso nel solver.

## Prova sulle stelle del ciclo M6 690410

[File di prova](../../../goal_cavity9/README.md). [advance.py](advance.py) collega i pannelli della stella con ordini compatibili lungo tutto l'anello. Per ciascuna sostituzione richiede contorno orientato inalterato, cancellazione a coppie delle facce interne e segno positivo con margine sul determinante. I casi incerti sono esclusi. La prova in virgola mobile non certifica l'intera mesh. [fixture.py](fixture.py) esercita tre stelle con terminazioni differenti e due casi negativi. [trials.py](trials.py) separa i due lati del fronte. Per ciascun lato esclude peggioramenti dei conteggi di forma, lunghezza, unione, casi gravi e L oltre 4 e dei peggiori valori oltre le soglie. Richiede una diminuzione dell'unione complessiva e disgiunzione delle celle sostituite.

| M6 | Candidati | Ricostruibili | Più celle con problemi di forma nel BL / esterno | Stelle selezionate | Tetraedri aggiuntivi | Δ strict | Δ forma | Δ gravi | Δ oltre 4 |
|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|
| E1 tutte le quote, L > 1,8 | 709 | 609 | 482 / 341 | 39 | 393 | −131 | −1 | 0 | 0 |
| E2 tutte le quote, L > 1,8 | 721 | 654 | 376 / 188 | 122 | 1.315 | −375 | 0 | 0 | 0 |
| E1 una quota comune a scelta, L > 4 | 110 | 92 | 29 / 35 | 8 | 75 | −13 | −7 | 0 | −22 |
| E2 una quota comune a scelta, L > 4 | 33 | 25 | 11 / 13 | 3 | 48 | −7 | −6 | 0 | −8 |

Le righe sono prove alternative sulle stesse celle. Colonne con almeno un collegamento lungo contate una volta. I conteggi per lato sono sulle proposte ricostruibili prima della selezione e possono sovrapporsi. Nel primo confronto 77 e 22 candidati con L oltre 4 sono ricostruibili, senza riduzione della coda oltre 4. La procedura con quote selettive riduce parte di quella coda. Non adottare questa strategia isolata. La creazione di nuovi strati sottili nei tratti ormai terminali aumenta troppo spesso il numero di difetti di forma. Bisogna intervenire anche sulla geometria della sezione prima dell'arresto e sull'estensione della cavità.

## Mobilità massima delle stelle 690410

[Misura](bounds.py) su [entrambe le mesh](../../../goal_cavity9/bounds.csv). Dalla cartella di riproduzione delle cavità usare `python3 -B bounds.py goal_iges5 bounds.csv` con i due manifesti event. Per ogni lato fra quote non consecutive usare l'incidenza BL di L massima. Per un estremo di tensore M e qualunque vettore unitario u, la norma di una differenza d è almeno |d·u| / √(uᵀM⁻¹u). Da |d·u| si sottrae prima la somma dei raggi di movimento consentiti in direzione u, con minimo zero. Si massimizza il limite inferiore separatamente per ciascun estremo, poi si combina la coppia con la stessa media monotona del codice. Direzioni di prova date da d, i due M d e gli assi di crescita noti. Test analitico isotropo, diagonale di un prisma con lato 1,6 e 5.000 movimenti su 500 coppie di metriche. Calcolo su un core in 0,78 s e 99.224 KiB.

Lo spostamento è quello di un'ulteriore applicazione di Stars a metrica e celle fisse. Raggio al più pari al minimo dei passi della cella e delle lunghezze fisiche incidenti. Prima fila e contorno immutabili. Consentire movimenti arbitrari nelle sfere è più favorevole al recupero di quanto previsto dall'algoritmo. La seconda misura usa il disco tangente sulle colonne regolari e mantiene la sfera per i punti medi e le creste che potrebbero aver generato raggi. Eventuali incidenze non registrate possono solo ridurre il raggio. I valori sono una stima numerica, senza arrotondamento esterno certificato.

Su 3.308 e 2.396 spigoli distinti fra quote distanti che superano 1,8 ne rimangono almeno 1.777 e 1.043 nel caso sferico, 2.511 e 1.786 nel secondo caso. Dei 390 e 73 oltre 4, tutti superano ancora 1,8 anche nel primo caso. Si tratta di un limite di un singolo spostamento a connettività fissa. Non dimostra l'impossibilità di una ricostruzione delle sezioni. Intervenire sulle connessioni e sull'avanzamento prima del raccordo.
