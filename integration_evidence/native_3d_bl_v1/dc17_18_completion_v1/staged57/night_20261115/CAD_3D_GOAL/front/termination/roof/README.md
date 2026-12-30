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
