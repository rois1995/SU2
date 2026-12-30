# Ordine delle diagonali nelle sezioni adiacenti

## R4, 5df0a55d28, 30 dicembre 2026

Nelle ricostruzioni private di 690380 il controllo esatto di [slab.py](../equilibrium/slab.py) trova sequenze locali positive per 5 avanzamenti su 5 e 1 su 3 su M6, e 123 su 185 su CRM-HL E2. L'analisi non include la successiva soluzione del problema elastico e riparte per ciascun pannello dallo stato del controllo. La disponibilità geometrica è locale e non necessariamente simultanea.

Riletti FirstAdvanceOrder, AdvanceTriangle, i tre siti di chiamata in ExtrudeAndStitchBLMultiLayer, l'elenco di incidenti, l'eliminazione delle colonne, le correzioni tangenziali, i connettori di Sections e le ricombinazioni in Prism. Nel codice iniziale il singolo primo tetraedro invertito fa ritirare tutte le colonne attive della faccia. La scelta delle diagonali dipende dall'ordine totale delle quote a metà incremento, con la priorità della prima cella per gli ex aequo. I connettori sulle due falde ricostruiscono questo stesso ordine. La ricombinazione legge dai tetraedri l'ordine effettivamente realizzato. Cambiare soltanto una delle tre operazioni sulla faccia o una sola delle due falde produrrebbe sezioni non conformi.

Mantenere la prima riga e gli avanzamenti ordinari. Solo a un rifiuto di orientazione, dopo la prima riga, considerare le colonne attive della faccia e tutti i pannelli che le contengono. Conservare l'ordine relativo degli altri vertici attivi. Uno stato è il prefisso già avanzato di questi vicini e la maschera dei vertici già avanzati della faccia. Un passo richiede il segno esatto positivo su ciascuna faccia coinvolta. Scegliere la soluzione che completa più colonne della faccia, preservando tutti i vicini e minimizzando le inversioni dell'ordine iniziale. Inserire la soluzione in una sola permutazione per livello. Conservarla durante la correzione, l'emissione e la successiva apertura dei settori. Non cambiare le posizioni, le quote o il numero delle iterazioni del controllo di validità.

Confrontare con enumerazione indipendente, casi di segno nullo e invertito, e pannelli interessati delle prove salvate. Nelle prove con volume completo valutare i rifiuti degli strati e del volume, la distribuzione degli arresti, H9, progressione, contatto, segno esatto, forma e lunghezze finali. La validità del solo avanzamento non comporta l'ammissione del volume esterno.

## Controllo esatto dei pannelli

[Esito](../../goal_order2/run.log) del [confronto in C++](check.cpp) con [la sequenza proposta](sequence.inc) e le funzioni del solver collegate da [verify.py](verify.py). La prima generazione privata ha rilevato due occorrenze del ciclo sulle colonne. Il collegamento ora identifica la chiamata precisa ad AdvanceTriangle. Eseguire wire_order.py dalla directory dei sorgenti di prova con la radice sorgente originale e una radice di destinazione distinta. L'esecuzione di verifica usa le librerie firmate di goal_build7 e i file slabs.csv e schedules.csv firmati di goal_relax2. Costo 20,05 s compresa compilazione, picco 338.960 KiB.

| Caso | Gruppi | Colonne arrestate | Massimo locale recuperabile |
|---|---:|---:|---:|
| M6 E1 | 2 | 5 | 5 |
| M6 E2 | 1 | 3 | 1 |
| CRM-HL E1 | 18 | 41 | 26 |
| CRM-HL E2 | 70 | 185 | 123 |

Accordo con il massimo trovato indipendentemente da slab.py sui 91 gruppi. Dove esiste un ordine di avanzamento, verifica della positività esatta dei tetraedri emessi su tutti i triangoli incidenti alle colonne attive della faccia. Verificate anche la conservazione del primo livello, la ripresa della priorità originale al livello successivo, due operazioni disgiunte consecutive nello stesso strato e la stabilità del risultato sui due lati di un collegamento. I 155 avanzamenti su 234 sono alternative locali su dati bloccati, da ricontrollare nel processo completo.
