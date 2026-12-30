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
