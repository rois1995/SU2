# Giunzione della fusoliera

Ordine del 29 dicembre 2026 alle 11.40 CET in [order.txt](order.txt), firma in [order.sha256](order.sha256).

## R4 e prova discriminante

In CNativeCADReference3D.cpp (617–696) si stimano le normali riproiettando la curva 3D con ValueOfUV e limitando i parametri al rettangolo del supporto. Per classificare la curva basta almeno uno dei tre campioni validi e nessun prodotto scalare assoluto sotto cos(15°). Una sola curva liscia rende liscia la coppia di facce. Questo non prova la regolarità in tutti i tratti. L'esito influenza anche la mobilità delle proiezioni in CNativeGeometryBackend3D e ProjectLocal, la ricerca di spigoli fisici, la promozione dei vertici e le catene di curve. Classificare rigida un'intera coppia per una piega locale può bloccare la parte regolare.

In CNativeAffineReference.cpp (1377, 2074, 2131, 2249) sia la decisione distribuita sia quella seriale delimitano gli angoli dei riferimenti piani o cubici sugli spigoli esistenti. Non interrogano lo STEP. In CNativeLocalSurfaceGeometry3D.cpp (490, 513, 1116, 1268) Feature dipende da una traccia persistente oppure aggiunta localmente. La sola associazione di un vertice alla curva non recupera uno spigolo assente. CNativeBoundaryParameters3D.cpp verifica gli estremi e risolve intervalli su tracce già presenti. Nessuna contraddizione con il valore configurato ADAP_ANGLE di 60°. ADAP_GEOM_ANGLE è 0° su questo caso.

Verifico sullo stesso STEP se la discontinuità è sulla curva topologica oppure all'interno di un supporto. Confronto normali riproiettate e curve parametriche di entrambi i lati, incidenza e distanze sulle superfici originale, 689651 e successiva. Le coordinate e gli ID sono selettori della sola prova. Il verdetto bidirezionale resta indipendente. Se la triangolazione è già allineata o la curva è lontana dai difetti, la sola protezione non spiega il problema. Se la attraversa, valutare un recupero vincolato con cavità conformi e tracce persistenti, controllando anche BL e transizione. Nessun nuovo ciclo CFD per misurare la giunzione.
