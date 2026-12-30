# Qualità delle sezioni e delle celle

## Stato delle misure

[Conteggi originali per fascia](strata.csv) e [ricostruzione](strata.py) dai due registri per evento firmati con SHA256. A due decimali coincidono tutte le dodici percentuali dell'ordine del 30 dicembre. I denominatori sono le celle BL dopo ricombinazione. La frazione oltre 1,8 nel primo settore di M6 evento 1 è 625 su 498.837. Nel settore 21–39 sale a 17.121 su 761.074. In HLPW5 evento 1 la fascia 21–37 contiene anche 121.445 celle con problemi di forma, contro 27.775 nella fascia 21–41 del secondo evento. Va separata la gravità dall'incidenza.

## Verifica delle fonti e decisione di misura, 30 dicembre

1. Il file per strato di 690113 e 690061 conserva solo le somme prima, ritirate e inserite. Il resoconto esterno contiene gli estremi e un primo caso per rank. Le griglie SU2 pubblicate perdono il tensore usato per giudicare ciascuna cella. Da tali file da soli non si possono attribuire valori a intervalli di L più fini o ricostruire gli spigoli interessati.
2. Ricostruire soltanto crescita, raccordo e ricombinazione sullo stato pre-BL firmato. Usare l'autorità CAD persistente, la partizione originale, i sei flussi ordinati dei campioni di h₀, le dimensioni effettive del donatore per la numerazione e lo stesso codice di crescita. Confrontare con gli originali tutte le righe per strato e tutti gli estremi esterni disponibili, gli identificatori di colonna e i riepiloghi di crescita ove presenti. Distinguere esplicitamente le riproduzioni divergenti. 690085 ha già mostrato che l'identità della base di 690061 evento 2 da sola è insufficiente.
3. Il riferimento strict di CNativeLocalBLRows.inc impone la componente normale al passo prescritto al centro della fascia, con il contributo di ApplyBLTransition ai vertici della pelle. Per i punti medi impiega la media dei tensori di estremità. Per le celle esterne usa il campo dopo H8. Ripetere NodalMeasures e le sei NodalEdgeLength sulle celle finali, ricomponendo i totali per livello a verifica dell'assenza di doppio conteggio. Le singole incidenze dello stesso lato possono avere misure diverse. Unire i lati per coppia ordinata di ID e usare il massimo per il prospetto globale. Preservare anche i prospetti di ciascun lato dell'interfaccia.
4. Distinguere le celle collegate per faccia anche fra partizioni e gli spigoli collegati per vertice. Per q e J contare i lati delle celle coinvolte senza attribuire un difetto di forma a ciascun lato. Conservare posizione, estremi, volume fisico e ampiezza della regione, livello, prossimità a una terminazione, spigolo a quota costante, avanzamento della stessa linea, diagonale, salto di più sezioni e apice H9. All'esterno distinguere il primo anello del raccordo con almeno un vertice della pelle. Un limite interno della colonna per validità o collisione ha significato diverso dall'esaurimento della profondità locale.
5. Le soglie restano q ≥ 0,2, J ≥ 0,05, L ≤ 1,8. Per q e J suddividere il rapporto al rispettivo minimo a 0,25, 0,50, 0,75, 0,90 e 0,95. Per L usare i cinque intervalli richiesti con estremo superiore incluso. Studiare separatamente le diagonali di un passo isolate, con componenti normale e tangenziale compatibili e forma sufficiente. Una sensibilità sui conteggi non costituisce un criterio di accettazione.

Il confronto deve guidare la scelta delle porzioni da ridiscretizzare mentre crescono, distinguendo l'espansione reale, le terminazioni e l'effetto della sola scelta di una diagonale. Il programma di prova è separato dagli eseguibili dei cicli CFD. Non richiede una nuova preparazione CAD né un nuovo ciclo del solver.

Il [programma di ricostruzione](replay/assemble.py) prende le basi con le firme della singola prova. Per la copertura [wall_depth.py](replay/wall_depth.py) ricostruisce ciascun passo prescritto fino all'arresto e verifica che la profondità ottenuta corrisponda a quella salvata. Distingue l'area totale dei triangoli di parete che toccano almeno un vertice della classe dalla quota di area attribuita ai vertici della classe, un terzo per vertice. L'area totale delle classi può sovrapporsi e ciascuna cucitura compare nei marker adiacenti. Il totale globale usa ogni vertice una sola volta. Il limite locale comprende le riduzioni per curvatura, spigoli e distanza dai corpi. Una colonna conclusa per spessore può avere una frazione minore di uno quando il residuo non consente il passo terminale. Le altre cause restano esplicite anche se la frazione ottenuta è elevata.

## Conteggi aggiunti da 690127

Verificata l'identità delle dodici righe precedenti di [strata.csv](strata.csv), poi aggiunte le sei righe della costruzione a0d124da37. Frazioni in percentuale dei tetraedri BL con L superiore a 1,8. Le percentuali nelle due righe si riferiscono a popolazioni diverse.

| Evento | Strati 1–10 | 11–20 | 21+ | Forma insufficiente negli strati 1–10 | Forma insufficiente negli strati 21+ |
|---|---:|---:|---:|---:|---:|
| 1 | 0,11750 | 0,83902 | 3,67805 | 22.118 | 72.346 |
| 2 | 0,23529 | 0,80024 | 2,64903 | 9.445 | 17.143 |

I conteggi di forma diminuiscono in tutte le fasce rispetto al riferimento 690061. Nel primo evento la frazione di celle lunghe dopo lo strato 20 è quasi invariata. Il massimo di L all'esterno aumenta da 117,68 a 122,14. Nel secondo scende da 155,38 a 42,25. Rimangono difetti severi. Il [confronto per evento](../paired/current.csv) usa celle uniche per il totale dei rifiuti. La classificazione per spigoli e regioni richiede il ripristino degli stati.

## Ricostruzione dalla base senza BL, 690197

[Controllo dei campi](states.py) e [registri delle sezioni](../goal_sections1/). Le colonne e gli spigoli di parete sono in ordine globale. Le firme di ciascuna base sono quelle dell'evento continuo. I manifesti verified.sha256 documentano i file completi su CFDHub, compresi quelli del singolo evento già concluso mentre si elabora la base successiva. Le tabelle piccole sono riportate qui. Il primo evento M6 ha firma di verifica `06f7d39b…`, il secondo `cac6e0ae…`, il primo CRM-HL `f20d6017…`.

**Identità fallita nel ripristino del solo pre-BL**. La prima discordanza in growth, secondo record del rango 0, riguarda le normali prima della crescita. Nell'evento 1 M6 la firma cambia da 16663753260600823539 a 14493517774535115351. Al vertice 4184 la componente z della direzione passa da 0,0043079969471831476 a 0,0043079969471831511. Cambiano 2.923 righe su 7.870 e poi 3.914 su 10.506 nei due eventi. Le sole colonne modificate sono direzione, fattore dello spigolo e punto terminale. Le differenze assolute massime sono rispettivamente 3,34×10⁻¹⁶, 6,67×10⁻¹⁶ e 2,23×10⁻¹⁶ m. Su CRM-HL E1 la firma passa da 11124213214126634209 a 3109823272347285243. Cambiano 33.433 righe su 83.303, inclusi 56 limiti di spessore (massimo 8,89×10⁻¹⁶ in). I punti terminali differiscono al massimo di 2,28×10⁻¹³ in. Restano identici h₀, numero di livelli, arresti e conteggi di qualità BL delle tre ricostruzioni rispetto ai corrispondenti eventi. La prima differenza in outer-before sul rango 0 di M6 E1 è nella cella 449, J da 0,03754789231168533 a 0,037547892374520803.

La prova ricostruisce da capo i dati CAD e i vincoli di simmetria. Nel solver il calcolo di queste normali in NativeRemeshRun.inc appartiene a CNativeRemesher3D.cpp, compilato con `-ffast-math -fno-finite-math-only`. Nella prova privata lo stesso calcolo appartiene a grow.cpp, compilato con le opzioni di CNativeLocalBL3D.cpp, che in coda annullano fast math e la contrazione delle operazioni. Sono due condizioni diverse prima ancora di H8. Manca una misura che attribuisca alla sola compilazione la differenza. Per l'effetto sul raccordo confrontare le varianti con la stessa ricostruzione e la stessa partizione. Per l'identità di due eventi CFD valgono le prove continue e da disco con lo stesso solver, 690113 con 690123 e 690127 con 690177.

| Base ricostruita | Celle strict su tutte | Forma | Forma sotto ¼ della soglia | Forma entro 5% | Celle con L > 1,8 | Spigoli lunghi | Gruppi per vertice | Gruppi strict per faccia |
|---|---:|---:|---:|---:|---:|---:|---:|---:|
| [M6 E1](../goal_sections1/goal_iges2-1/histogram.csv) | 27.559 / 1.998.038 | 3.624 | 345 | 406 | 25.850 | 11.116 | 1.005 | 1.170 |
| [M6 E2](../goal_sections1/goal_iges2-2/histogram.csv) | 50.175 / 3.229.929 | 2.675 | 70 | 473 | 48.088 | 17.320 | 3.403 | 3.753 |
| [CRM-HL E1](../goal_sections1/goal_crm2-1/histogram.csv) | 536.425 / 22.241.647 | 154.134 | 31.855 | 9.435 | 465.018 | 228.090 | 8.939 | 14.440 |

La gravità di forma usa il minore dei due rapporti q/0,2 e J/0,05. I file histogram.csv sono riferiti alle sole celle respinte per almeno una ragione. I file population.csv riportano le popolazioni totali. Le coordinate e le altezze di witness.csv e physical.csv sono in metri per M6 e in pollici per CRM-HL. Il massimo per spigolo distinto evita di contare fino a 39 volte lo stesso spigolo di CRM-HL. Il confronto di sensibilità sulle diagonali BL isolate con L fino a 1,9 rimuoverebbe solo 61, 139 e 1.143 rifiuti nelle tre righe. Tutte le prove resterebbero negative.

La cella 4047271 dell'evento 1 CRM-HL al raccordo esterno realizza contemporaneamente q minimo 0,0002012, J minimo 1,525×10⁻⁶ e L massimo 122,137. La sua altezza minima è 0,04853 in per un lato massimo di 11,892 in, q euclideo 0,02567 e J euclideo 0,002378. È un elemento problematico anche fisicamente. Su M6 E1 la forma peggiore è esterna con altezza di 16,56 µm e J euclideo 0,000477, mentre L massimo 10,014 è tangenziale alla sezione al livello 30. Su M6 E2 il minimo di forma è nel primo strato. Le disuguaglianze di lunghezza sulle sole diagonali marginali spiegano una quota piccola delle difficoltà.

### Secondo evento CRM-HL di 690197

La [firma](../goal_sections1/goal_crm2-2/verified.sha256) del singolo evento è `7d980eede646d82879e5f849e5259ff144f18f36ece47898325022a45476c16d`. La [verifica delle colonne](../goal_sections1/goal_crm2-2/field_changes.csv) usa la stessa base di 690127. Il secondo checksum del primo rango, normale, cambia da 8984546881522891617 a 2349365359430171222. Le direzioni cambiano al massimo di 4,45×10⁻¹⁶ e 43 limiti di spessore di 8,89×10⁻¹⁶ in. A livello 18 cambia il primo checksum degli incrementi, al 20 nella ripetizione 1 il primo voto collettivo di arresto. Il rango 1 include anche 7318 e 7704. Risultano 685 voti distinti contro 679, 840 arresti per validità contro 834, 27 per collisione in entrambi. Cambia il numero di livelli in 80 colonne su 125.691, fino a 12 livelli. Primo caso 3705543 da 31 a 32. Il diverso ordine di assegnazione degli ID coinvolge 117.981 estremi. La componente y del punto finale cambia fino a 2,515 in. La frazione minima di spessore scende da 0,107161 a 0,088823. Le altezze iniziali sono identiche, H9 passa su 250.775 facce. Su tutte e quattro le ricostruzioni controllate i campioni costanti e la legge fissa coincidono nel controllo del riferimento locale. La copertura resta un problema distinto da H9. 340 colonne su 83.303 in E1 e 283 su 125.691 in E2 non arrivano a metà dello spessore locale. Su M6 nessuna.

La qualità BL passa da 346.413 rifiuti su 27.026.846 a 346.371 su 27.026.770. I rifiuti esterni passano da 73.540 a 73.885. Insieme sono 420.256 su 30.701.717, con 49.078 di forma (5.646 sotto un quarto della soglia e 5.446 entro il 5%) e 406.611 per lunghezza. Si contano 172.423 spigoli lunghi in 22.252 gruppi per vertice, 23.210 gruppi di celle strict per faccia. Sensibilità sulle diagonali marginali isolate di 2.715 celle. Le differenze di copertura precludono di interpretare i dati come identici a quelli del solver. Per il successivo confronto con un eseguibile integrato conservare direttamente gli ingressi della costruzione del riferimento di parete, comprese le normali e i vincoli di simmetria.

[Classificazione dell'esterno](rings.py) e [risultato](../goal_sections1/goal_crm2-2/rings.csv). Ogni spigolo esterno sopra soglia è presente in tutti i tetraedri esterni incidenti, per unicità dei tensori nodali. La prova ricontrolla l'identità delle lunghezze e i gradi dei vertici opposti nella corona oltre ai totali. Le facce della sezione finale sono riconosciute per terne di vertici. Nelle corone chiuse, i processi vengono dal file di origine. Ogni cella con un lato lungo è attribuita una volta sola al suo lato peggiore.

| Corona | Spigoli | Spigoli oltre 4 | Celle attribuite | Fra queste con q o J sotto ¼ della soglia | L massimo |
|---|---:|---:|---:|---:|---:|
| Sul fronte BL | 15.933 | 1.511 | 27.469 | 733 | 22,752 |
| Aperta fuori fronte | 961 | 25 | 1.098 | 1 | 4,682 |
| Chiusa tra processi | 2.953 | 23 | 11.536 | 35 | 11,574 |
| Chiusa locale | 15.767 | 1.520 | 32.508 | 1.968 | 42,252 |

Delle 2.818 celle esterne con i difetti di forma più gravi solo 81 rispettano L. Lo spigolo 1792–8223307 di lunghezza 42,252 ha una corona chiusa di sei celle già sullo stesso processo. Lo scambio di proprietà da solo non raggiunge la maggioranza delle celle gravi. Questo conferma il limite osservato nella [prova 690084](../outer/README.md). La prova locale sulle prime tre basi si è conclusa in 1,34 s, con picco 205.472 KiB.

| Base | Spigoli esterni lunghi | Sul fronte | Aperti fuori fronte | Chiusi fra processi | Chiusi locali | Fra i locali oltre 4 |
|---|---:|---:|---:|---:|---:|---:|
| [M6 E1](../goal_sections1/goal_iges2-1/rings.csv) | 3.121 | 1.290 | 190 | 744 | 897 | 9 |
| [M6 E2](../goal_sections1/goal_iges2-2/rings.csv) | 4.670 | 1.678 | 268 | 1.918 | 806 | 6 |
| [CRM-HL E1](../goal_sections1/goal_crm2-1/rings.csv) | 62.801 | 22.779 | 722 | 2.450 | 36.850 | 7.740 |
| [CRM-HL E2](../goal_sections1/goal_crm2-2/rings.csv) | 35.614 | 15.933 | 961 | 2.953 | 15.767 | 1.520 |

Sul primo evento CRM-HL, fra le 11.179 celle esterne con q o J inferiore a un quarto del minimo, 270 rispettano L. Per le altre, il lato più lungo appartiene a una corona chiusa locale in 7.681 casi e alla sezione finale in 3.112. Il lato 731447–3119880 lungo 122,137 ha cinque celle incidenti, tutte sullo stesso processo. Nel secondo evento M6 ci sono 1.918 lati lunghi distribuiti fra i processi, ma solo due superano 4. Trattare la severità e la distribuzione separatamente. La [prova locale](../goal_sections1/contraction/rings.log) conta spigoli distinti, inclusi quelli condivisi fra più processi.

## Sei ricostruzioni concluse, 690197

[Esito SGE](../goal_sections1/account.log) 2 in 3.327 s, per confronto negativo con i file del solver. [Tutte e sei le basi](../goal_sections1/receipt.list) sono state elaborate. Il [controllo](overview.py) verifica le firme dei dati usati e confronta separatamente BL ed esterno con i totali originali per numero di celle, q, J, L, forma e unione. Riprodurre dalla cartella CAD_3D_GOAL con `sha256sum --quiet -c goal_sections1/checked.sha256`, poi `python3 -B engineering/overview.py goal_sections1`. I [delta](../goal_sections1/overview.log) sono ricostruzione meno solver. Nessuna base è identica in tutti i registri confrontati. La [tabella completa](../goal_sections1/severity.csv) indica il job di provenienza della base e riporta matched=0. I dati seguenti descrivono i sei replay, non i valori esatti dei rispettivi cicli CFD. Nessun criterio modificato.

| Base, evento | Celle | Strict | Forma | L > 1,8 | 1,8–1,9 | 1,9–2 | 2–2,5 | 2,5–4 | Oltre 4 |
|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|
| M6 690113 E1 | 1.998.038 | 27.559 | 3.624 | 25.850 | 5.084 | 3.370 | 7.627 | 8.314 | 1.455 |
| M6 690113 E2 | 3.229.929 | 50.175 | 2.675 | 48.088 | 17.655 | 10.129 | 13.199 | 6.520 | 585 |
| CRM-HL 690061 E1 | 22.420.753 | 688.688 | 302.919 | 473.924 | 69.424 | 50.092 | 129.513 | 132.817 | 92.078 |
| CRM-HL 690061 E2 | 31.162.219 | 557.328 | 157.037 | 462.268 | 125.618 | 79.330 | 115.541 | 98.676 | 43.103 |
| CRM-HL 690127 E1 | 22.241.647 | 536.425 | 154.134 | 465.018 | 68.583 | 49.457 | 127.325 | 129.710 | 89.943 |
| CRM-HL 690127 E2 | 30.701.717 | 420.256 | 49.078 | 406.611 | 116.558 | 72.853 | 103.416 | 86.491 | 27.293 |

| Base, evento | Incidenze oltre soglia | Spigoli distinti | 1,8–1,9 | 1,9–2 | 2–2,5 | 2,5–4 | Oltre 4 | Gruppi per vertice | Regioni con L > 4 per faccia |
|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|
| M6 690113 E1 | 51.651 | 11.116 | 1.909 | 1.286 | 3.419 | 3.912 | 590 | 1.005 | 119 |
| M6 690113 E2 | 77.268 | 17.320 | 5.893 | 3.393 | 4.894 | 2.920 | 220 | 3.403 | 81 |
| CRM-HL 690061 E1 | 1.114.982 | 232.954 | 28.586 | 21.321 | 62.956 | 69.084 | 51.007 | 9.007 | 755 |
| CRM-HL 690061 E2 | 876.280 | 198.757 | 44.451 | 27.668 | 52.825 | 53.790 | 20.023 | 24.095 | 1.228 |
| CRM-HL 690127 E1 | 1.093.510 | 228.090 | 28.195 | 20.939 | 61.722 | 67.284 | 49.950 | 8.939 | 705 |
| CRM-HL 690127 E2 | 747.659 | 172.423 | 41.559 | 25.382 | 46.759 | 46.444 | 12.279 | 22.252 | 1.104 |

| Base, evento | q sotto ¼ della soglia | 25–50% | 50–75% | 75–90% | 90–95% | 95–100% |
|---|---:|---:|---:|---:|---:|---:|
| M6 690113 E1 | 68 | 486 | 622 | 819 | 314 | 353 |
| M6 690113 E2 | 35 | 113 | 407 | 557 | 297 | 407 |
| CRM-HL 690061 E1 | 26.537 | 75.259 | 81.078 | 48.114 | 17.581 | 18.464 |
| CRM-HL 690061 E2 | 44.092 | 25.547 | 30.133 | 24.413 | 9.984 | 10.985 |
| CRM-HL 690127 E1 | 11.445 | 38.396 | 41.386 | 26.433 | 8.868 | 10.247 |
| CRM-HL 690127 E2 | 3.125 | 6.450 | 12.466 | 10.832 | 4.624 | 5.523 |

| Base, evento | J sotto ¼ della soglia | 25–50% | 50–75% | 75–90% | 90–95% | 95–100% |
|---|---:|---:|---:|---:|---:|---:|
| M6 690113 E1 | 342 | 372 | 492 | 787 | 224 | 205 |
| M6 690113 E2 | 64 | 262 | 394 | 468 | 256 | 204 |
| CRM-HL 690061 E1 | 59.370 | 69.727 | 57.647 | 30.066 | 11.023 | 12.052 |
| CRM-HL 690061 E2 | 50.489 | 22.988 | 22.177 | 15.281 | 5.597 | 6.150 |
| CRM-HL 690127 E1 | 30.054 | 33.648 | 29.936 | 15.924 | 5.584 | 6.211 |
| CRM-HL 690127 E2 | 5.190 | 6.240 | 9.133 | 6.701 | 2.677 | 2.967 |

Ogni tetraedro ha una sola classe di L massima. Per gli spigoli il massimo riguarda le incidenze della zona selezionata. Per q e J l'estremo inferiore della classe è incluso. Le soglie esatte appartengono alla classe conforme. Le zone transfer ed exterior nel prospetto indicano rispettivamente le celle esterne incidenti alla sezione e le altre esterne. La zona outer include entrambe. Il trasferimento dei campi CFD è una fase indipendente. Per separare diagonali, normali, antenati comuni, terminazioni, pareti e pieghe usare i file by_role, edges, regions e physical di ciascun evento.

Gli eventi 1 e 2 della base storica 690061 hanno rispettivamente 1/18 e 2/18 riepiloghi identici. Le differenze strict complessive sono −503 e +2.760 celle. H9 copre tutte le 168.653 e 255.987 facce, ma [398 su 84.547 colonne](../goal_sections1/goal_crm1-1/coverage.csv) e [613 su 128.301](../goal_sections1/goal_crm1-2/coverage.csv) raggiungono meno di metà dello spessore locale. La forma è sotto un quarto del minimo per almeno una misura in 65.244 e 57.394 celle, entro il 5% in 16.652 e 10.748. Lo scenario delle sole diagonali marginali isolate toglierebbe 1.143 e 3.174 rifiuti. In E2 il solo esterno ha 46.115 spigoli lunghi, di cui 17.290 sul fronte, 988 aperti fuori fronte, 3.045 chiusi fra processi e 24.792 chiusi locali. Il peggiore misura 155,462 su sei celle dello stesso processo. Come nelle basi recenti occorre intervenire sulla topologia e le interruzioni. Questi dati non motivano una nuova soglia universale.
