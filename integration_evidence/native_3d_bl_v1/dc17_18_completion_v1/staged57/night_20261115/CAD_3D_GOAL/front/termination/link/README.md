# Riconnessione tra livelli non consecutivi

## Verifica delle sorgenti e scelta da discriminare

Su [690410](../roof/README.md) un altro spostamento limitato alle stelle attuali lascia tutti i 463 collegamenti fra quote non consecutive con L sopra 4 oltre il limite 1,8. L'inserimento su segmenti della superficie terminale aumenta spesso le violazioni di forma interne ed esterne. Prima di considerare una ricostruzione delle sezioni misurare quanti di questi spigoli si potrebbero eliminare a estremi fissi, conservando tutti i vertici delle colonne e agendo anche su entrambi i lati del fronte.

Verificati Mesh::RemoveEdgePlan, OrderedRim, MergeBLEnds, l'ordine di AdvanceTriangle, la ricostruzione in Sections, il limite di spostamento in Stars, Survey, gli osservatori di incidenza, la proposta di raccordo terminale e le prove delle stelle. RemoveEdgePlan triangola mediante programmazione dinamica il poligono opposto allo spigolo. Esclude le celle protette e i poligoni di più di sette vertici. Nella verifica privata ricordare la proprietà BL di ciascuna cella, ricostruire gli anelli completi fra processi e mantenere il contorno fisico. Eliminare l'obbligo dello stesso spigolo sulla sezione, senza cambiare la parete. Per ogni triangolo del poligono occorrono due tetraedri di segno positivo, uno per estremo. Per uno spigolo di interfaccia fra BL ed esterno, il nuovo lato comune deve collegare i due punti di separazione sull'anello. Confrontare con il limite senza questa condizione per misurarne l'effetto. Testare per ogni nuova diagonale la lunghezza migliore e la peggiore fra i tensori incidenti sullo stesso lato del fronte, senza mediarsi fra pannelli diversi.

La prova è un limite di fattibilità a punti fissi. Sono ancora da verificare la qualità di tutti i tetraedri, la compatibilità con il resto della mesh e le interazioni fra anelli. Escludere questo solo operatore come strategia se già la geometria dei poligoni o la condizione sulla diagonale impediscono di agire sulla parte prevalente dei difetti gravi. In questo caso valutare la modifica di un'intera zona di sezione prima di depositare le celle, con gli stessi ingressi salvati.

## 690410, prova sugli anelli completi

Dal pacchetto della [prova sulle stelle](../../../goal_cavity9/README.md) aggiungere [link.py](link.py) e [obstructions.py](../../equilibrium/obstructions.py), quindi eseguire `python3 -B link.py goal_iges5 link.csv`. Tempo 2,86 s, RSS 99.640 KiB su un core. Controlli su un ottaedro con orientazione invertita e con tre assegnazioni di campo, più una porzione non triangolabile. [Ricostruzione delle incidenze e delle decisioni originali](../../../goal_cavity9/link.log). Denominatori come in bounds.csv. La classe joint richiede tetraedri su entrambi i lati. Non coincide necessariamente con la presenza di due estremi sulla pelle.

| Evento | L oltre | Lati | Anello libero positivo | Positivo con interfaccia | + L con scelta migliore | + L per tutti i campi |
|---|---:|---:|---:|---:|---:|---:|
| M6 E1 | 1,8 | 3.308 | 2.163 | 1.579 | 330 | 253 |
| M6 E2 | 1,8 | 2.396 | 1.757 | 1.251 | 195 | 170 |
| M6 E1 | 4 | 390 | 257 | 178 | 36 | 27 |
| M6 E2 | 4 | 73 | 54 | 29 | 4 | 3 |

[Dettaglio](../../../goal_cavity9/link.csv). Dei 220 lati oltre 4 con almeno una cella di ciascun lato della sezione, solo 3 consentono la nuova diagonale entro 1,8. Sull'intero gruppo oltre 4 la scelta ottimistica di tensori ammette 40 su 463 spigoli distinti, senza verificare q e J. Il segno è esatto sui valori binari delle coordinate, il criterio metrico usa doppia precisione. Resta essenziale distribuire la transizione su più pannelli. Non estendere il solo scambio di diagonale alle celle protette.
