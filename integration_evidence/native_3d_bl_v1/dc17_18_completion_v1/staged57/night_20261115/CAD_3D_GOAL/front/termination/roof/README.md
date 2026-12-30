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
