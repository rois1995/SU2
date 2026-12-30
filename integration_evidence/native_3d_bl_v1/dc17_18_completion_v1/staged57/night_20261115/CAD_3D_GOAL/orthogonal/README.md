# Previsione prismatica in una base ortonormale

[Verifica preliminare](../footprint/README.md), [motivazione e prova riproducibile](../gram/README.md). Sostituzione nella copia privata del solo sistema di coordinate nel calcolo di PrismCost, impronta del file 95ac54758226cba745461871b53ff55c250723e70f34082f7b4a23047c747b85. Controllo nella [prova](probe.inc) con la terna numerica ricostruita. Vincoli, ordine, operazioni di volume, marker, prove e due stati di partenza identici alla prima esecuzione. Ricalcolare l'esito delle due pareti inclusi i registri completi di prima fila, BL e H8.

## 690095, confronto con il primo evento salvato

[Assemblaggio](build.py) e [lancio](try.sh) sulle [due basi](../goal_ortho1/bases.sha256) del controllo. La prova applica la [patch](trial.patch) alla copia privata per eseguire il miglioramento sulle pareti già preparate. Il nuovo chiamante in NativeRemeshRun.inc deve ancora essere compilato ed eseguito nel percorso integrato. Il confronto con 690036 usa [lo stesso conteggio per strato](../paired/layers.py). Le prime due colonne indicano gli estremi inclusi della banda, seguiti dai conteggi iniziali, finali e dalla differenza nelle sei quantità N, q, J, q oppure J, L, almeno un difetto. La classificazione per singolo indice riguarda frequenze, perché cambiare il numero di vertici modifica l'identità delle colonne e la composizione degli strati.

La previsione sul piano tangente del pannello non tiene conto delle direzioni di estrusione effettive né degli arresti. Un costo superiore a 1 indica il superamento di un criterio nel modello di prisma retto, non una dimostrazione di impossibilità. I due pannelli peggiori restano nella triangolazione. I massimi inversi indicati come s2m_max dal lettore sono la somma del massimo campionato e della massima deflessione della rappresentazione. Il certificato continuo verifica indipendentemente i limiti di ogni marker.

[Esito SGE](../goal_ortho1/account.log) 0 in 1.884 s. I [17 test](../goal_ortho1/tests.log) superano 1.131 verifiche. La previsione della terna quasi allineata è finita su entrambi i modelli. Il lettore dei [risultati M6](../goal_ortho1/m6/results.sha256) trova le stesse firme di 690093 per la base salvata, i triangoli, le colonne e la distribuzione per strato. La [prova STEP](../goal_ortho1/hlp/run.log) arriva al termine con 4.386 tracce e 2.450.548 verifiche di contatto, copertura continua 27/27. M6 ha 723 tracce, 325.764 controlli e copertura 8/8. Zero superamenti e zero aree senza prova in entrambe le direzioni su entrambi i casi. Verso il CAD massimi di 0,0992752 mm e 0,0487277 in. Nel senso inverso i percentili 99 campionati sono 0,0604429 mm e 0,0276630 in.

| Grandezza | M6 controllo | M6 690095 | CRM-HL controllo | CRM-HL 690095 |
|---|---:|---:|---:|---:|
| Triangoli di parete | 20.420 | 20.252 | 168.649 | 167.277 |
| Difetti previsti sul prisma retto | 240 | 141 | 3.210 | 1.862 |
| Di cui con tre punti vincolati | 3 | 3 | 23 | 23 |
| Colonne | 10.329 | 10.245 | 84.545 | 83.859 |
| Minimo e mediana degli strati | 18 e 36 | 19 e 36 | 1 e 35 | 1 e 35 |
| Arresti per validità e contatto | 4 e 1 | 6 e 1 | 991 e 122 | 999 e 57 |
| Frazione minima di spessore | 0,28675 | 0,32690 | 0,03628 | 0,03433 |
| Tetraedri BL dopo le riconnessioni | 2.086.013 | 2.075.179 | 19.542.408 | 19.408.219 |
| q sotto soglia | 8.195 | 6.178 | 231.577 | 123.920 |
| J sotto soglia | 6.420 | 4.607 | 206.818 | 108.860 |
| Forma fuori soglia | 9.830 | 7.079 | 266.111 | 141.219 |
| L oltre 1,8 | 15.024 | 14.609 | 354.629 | 352.741 |
| Difetti BL distinti, prima fila | 698 | 469 | 9.379 | 5.485 |
| Difetti BL distinti, tutti | 23.412 | 20.406 | 565.817 | 440.512 |
| Esterno, forma | 656 | 666 | 44.256 | 35.284 |
| Esterno, L | 6.570 | 6.671 | 124.744 | 116.308 |
| Esterno, almeno un difetto | 6.769 | 6.862 | 131.120 | 120.060 |
| Respinti BL ed esterno | 30.181 | 27.268 | 696.937 | 560.572 |

Controlli [M6 690030](../goal_integral1/run.log), [CRM-HL 690032](../goal_integral2/run.log) con ricomposizione 690036. Confronto delle [bande](../paired/layers.log) per q, J e L. La maggior parte del miglioramento di forma non deriva da una semplice riduzione del numero di celle. Su CRM-HL la frazione di forme respinte scende da 1,362% a 0,728%. Nella prima fila la riduzione è di 3.894 su 9.017 e i 395 superamenti di lunghezza restano invariati. In totale restano 87.771 difetti di sola forma, 299.293 di sola lunghezza e 53.448 in entrambe le classi. Dalla fila 21 alla 37 si concentrano 295.659 su 352.741 superamenti di lunghezza. Su M6 la punta dei difetti rimane alla fila 25 e su CRM-HL alla 31. Il rischio vicino alle uscite delle colonne rimane elevato. In particolare i percentili 10 della frazione di spessore restano sopra 0,966 ma il minimo su CRM-HL peggiora. Queste misure non consentono di attribuire effetti sui coefficienti aerodinamici.

Le due previsioni peggiori rimangono 29,01436 e 201,61450 sulle stesse terne, con rispettivamente zero e un punto bloccato. Il problema non può quindi essere attribuito interamente ai lati protetti. Nessun tet non misurato. Campioni 19.506 e 41.594, piano a quota costante identico con campioni equivalenti e senza. H9 con il campo variabile supera tutte le 20.252 e 167.277 prove, rapporti minimi 0,914634 e massimi 1,079963 e 1,079980. La prova è sufficiente per valutare l'operatore a monte della chiusura nel ciclo completo. La qualità di entrambe le mesh rimane respinta. Integrazione e certificazione delle uscite da verificare.
