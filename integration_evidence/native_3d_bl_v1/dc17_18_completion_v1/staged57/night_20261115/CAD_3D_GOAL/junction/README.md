# Giunzione della fusoliera

Ordine del 29 dicembre 2026 alle 11.40 CET in [order.txt](order.txt), firma in [order.sha256](order.sha256).

## R4 e prova discriminante

In CNativeCADReference3D.cpp (617–696) si stimano le normali riproiettando la curva 3D con ValueOfUV e limitando i parametri al rettangolo del supporto. Per classificare la curva basta almeno uno dei tre campioni validi e nessun prodotto scalare assoluto sotto cos(15°). Una sola curva liscia rende liscia la coppia di facce. Questo non prova la regolarità in tutti i tratti. L'esito influenza anche la mobilità delle proiezioni in CNativeGeometryBackend3D e ProjectLocal, la ricerca di spigoli fisici, la promozione dei vertici e le catene di curve. Classificare rigida un'intera coppia per una piega locale può bloccare la parte regolare.

In CNativeAffineReference.cpp (1377, 2074, 2131, 2249) sia la decisione distribuita sia quella seriale delimitano gli angoli dei riferimenti piani o cubici sugli spigoli esistenti. Non interrogano lo STEP. In CNativeLocalSurfaceGeometry3D.cpp (490, 513, 1116, 1268) Feature dipende da una traccia persistente oppure aggiunta localmente. La sola associazione di un vertice alla curva non recupera uno spigolo assente. CNativeBoundaryParameters3D.cpp verifica gli estremi e risolve intervalli su tracce già presenti. Nessuna contraddizione con il valore configurato ADAP_ANGLE di 60°. ADAP_GEOM_ANGLE è 0° su questo caso.

Verifico sullo stesso STEP se la discontinuità è sulla curva topologica oppure all'interno di un supporto. Confronto normali riproiettate e curve parametriche di entrambi i lati, incidenza e distanze sulle superfici originale, 689651 e successiva. Le coordinate e gli ID sono selettori della sola prova. Il verdetto bidirezionale resta indipendente. Se la triangolazione è già allineata o la curva è lontana dai difetti, la sola protezione non spiega il problema. Se la attraversa, valutare un recupero vincolato con cavità conformi e tracce persistenti, controllando anche BL e transizione. Nessun nuovo ciclo CFD per misurare la giunzione.

## 689689, dati e interpretazione

Un processo ha letto lo STEP in pollici, le superfici originale e preparata, result.bin di 689651 e prebl.bin di 689657. [Manifesto dei checkpoint](checkpoint.sha256), [programma](mesh.inc), [sonda senza effetti sulle decisioni](profile.inc), [log](../goal_seam1/run.log). Il passo di osservazione si inserisce dopo la classificazione di ciascuna curva. I confronti delle superfici con i rispettivi CSV verificano posizioni e insiemi di triangoli, senza confrontare gli ID attraverso rimagliamenti. Identità byte per byte fra i due elenchi iniziali di vertici e fra i due elenchi di facce.

Sulla sola curva comune (70) i tre angoli sono 12,9685°, 4,5452° e 4,9124°. Il [profilo misurato](../goal_seam1/compare.log) ha 4.097 coppie di normali valide. Le due curve parametriche dello STEP e la riproiezione corrente concordano sugli angoli entro 0,00361°. Il massimo scarto fra punti a pari parametro è 0,01428 in. Non è una misura della distanza minima fra superfici. Mantenere distinti il parametro, le posizioni trimmate e la curva 3D. Su [144 spigoli](../goal_seam1/changes.csv) questo è l'unico classificato liscio con campioni diretti oltre 15°. Gli spigoli 47 e 48 hanno un campione singolare a testa. La classificazione originaria di entrambi è già fisica.

| Intervallo campionato del parametro normalizzato | Lunghezza della poligonale in | Picco delle normali | X al picco in |
|---|---:|---:|---:|
| 0,056885–0,239502 | 181,44 | 26,646° | 1630,42 |
| 0,953125–1 | 42,63 | 17,733° | 876,22 |

Sui 942 campioni dei tratti discontinui 359 superano 0,05 in sulla parete iniziale, 3 in 689651 e 4 in 689657. Massimi 0,13880, 0,05278 e 0,06345 in rispettivamente. Questo campione della curva 3D è separato dai controlli ufficiali e dai picchi sulle superfici trimmate.

[Incidenza](../goal_seam1/incidence.csv). Confermati 31 spigoli unici per i 13 pannelli di 689651, nessuna traccia e nessun vincolo di giunzione fra tolleranze. Sette picchi sono a meno di 0,00035 in dalla poligonale di 6–17 e presentano angoli 24,12–24,96°. Quattro sono a meno di 0,00016 in dalla parte con angoli 7,22–9,21°, presso X 859. Due sono a 4,25 in da questa curva verso la faccia 16. Il test di 15° da solo non spiega questi sei picchi. Il campione fallito in 689657 si trova a 0,435 in dalla curva e a soli 0,00079 in dalla vecchia mesh di 689651. Spostare un taglio senza ricostruire la piega ha cambiato l'errore nel pannello vicino.

[Recupero sperimentale](route.py) e [risultato](../goal_seam1/route.log). Nella triangolazione iniziale la catena esiste già, con 6 e 17 sulle due facce incidenti agli spigoli da 673 a 684. Nessuna protezione anche in origine. Sui due intervalli il percorso monotono fra gli estremi liberi più vicini minimizza il massimo rapporto fra spostamento e altezza locale. Spostando i 16 e 4 punti sulle proiezioni esatte della curva la prova sui 169 tetraedri coinvolti non trova inversioni. Gli stessi spigoli richiedono comunque suddivisioni per la lunghezza e per la curvatura. Dopo il raffinamento non vincolato il percorso di 44 e 9 punti richiederebbe fino a 5,48 in di spostamento e inverte 9 celle su 456, confermate in aritmetica esatta sul segno. Scarto la riproiezione tardiva. È una prova di fattibilità delle posizioni, senza contatti o autorizzazione di installazione sul volume.

Per riprodurre usare profile.sge con build_h8.py e authority.py verificati, poi compare.py e route.py dalla directory di 689689 con le tre directory sorelle dei checkpoint, PYTHONPATH comprendente CAD_3D_GOAL e HLPW5_CAD8. I due programmi usano i punti originali e i triangoli letti dal file di ogni caso. La colonna dei vertici vicini nel primo log considera l'inviluppo dei parametri dal primo all'ultimo campione discontinuo e include la parte centrale regolare. Le misure di distanza sulla curva e i percorsi usano soltanto i due tratti.
