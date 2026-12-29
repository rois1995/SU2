# Qualità congiunta delle colonne M6 e del volume su 689653

## R4, obiettivo e collegamenti del 29 dicembre alle 13:59

Su 689653 nemmeno il miglior ordine locale salva 5.386 pile. La metrica di superficie ha area 4.137,71 e 20.902 facce, contro 9.556 triangoli equilateri a lato unitario nella stessa metrica. Il pilotaggio di 689743 giudica il primo prisma e la taglia tangenziale dello spigolo al termine. Migliora il primo strato ma aumenta di 1.006 i difetti esterni. Le divisioni con tutti i figli subito in qualità lasciano 70.207 celle fuori soglia. La scelta da verificare è se si possano rimuovere colonne complete con i due volumi, preservando tutti i terminali delle colonne superstiti. Nessun nuovo passo CFD.

Lettura di PrepareSurfaceCollapse e CollapseSurface in CNativeLocalCore3DCollapse.cpp, SurfaceCollapseWork, CADWallDisk e FillCADWall. Le contrazioni di superficie lavorano sulla sola base. Le cavità CAD a più apici del controllo precedente hanno il limite di 80 tentativi e non sono usate qui. La crescita di BuildLayerTriangleTets e l'ordinamento in collar.inc determinano una triangolazione coerente delle pareti laterali dalle sole due colonne. H7 le protegge e H8 tratta soltanto l'esterno. Il controllo usa il volume valido dopo H9, dopo il riaggancio delle posizioni in simmetria. Il vincolo di primo strato e la metrica analitica al mezzo passo si ricalcolano applicando la medesima legge prescritta ai nuovi pannelli. Nessun movimento, variazione delle quote o degli arresti, modifica dei tensori di base o di interfaccia. Non cambia la metrica di alcun tetraedro conservato.

Prova sulla fase di qualità. Costruire le alternative orientate di contrazione di un intero ventaglio di pile e della stella esterna in una scelta congiunta. Conservare tracce, angoli, bordo, segni, link e orientamenti. Richiedere le stesse diagonali sul perimetro di ciascuna pila e verificare sul controllo le singole celle e i conteggi della prima fila, degli interni e dell'esterno. Non consumare miglioramenti interni per creare violazioni all'esterno o viceversa. Ricostruire la parete e le connettività di entrambi i lati. Un risultato su connettività e proxy di superficie senza nuova certificazione CAD e di contatto resta un limite sulle proposte, non una mesh ammissibile. Se le proposte non avvicinano la chiusura, rivedere il vincolo di corrispondenza delle colonne attraverso tutto lo spessore. Non ripetere una prova di crescita per osservarlo.

## 689871, contrazione scartata

[Controllo](../goal_shell1/run.log) sul checkpoint di 689653 con [firme](../goal_shell1/results.sha256). Riprodotti i 2.048.219 tetraedri protetti e i 270.194 esterni. Su 56.598 orientamenti con link valido, la stella esterna ne esclude 27.701 per segno o quasi degenerazione e 19.184 per aumento del numero di violazioni. La parete ne esclude 191 per piega e 592 per la distanza inferiore dai piani. Su 8.930, le quote e i segni escludono 1.743 alternative e i conteggi altre 2.671. Il filtro conserva 4.516 proposte e sceglie [720 stelle disgiunte](../goal_shell1/decisions.csv). I controlli della frontiera orientata concordano, 1.440 facce di parete in meno. Non sono stati verificati il contatto e la distanza CAD sulla parete modificata.

| Regione | Ingresso | Dopo la contrazione |
|---|---:|---:|
| Prima fila, celle fuori soglia | 2.846 | 2.042 |
| BL compresa la prima fila | 64.588 / 2.048.219 | 48.328 / 1.905.537 |
| Esterno | 11.540 / 270.194 | 11.193 / 267.973 |
| Totale fuori soglia | 76.128 | 59.521 |
| Minimo q esterno | 0,005664 | 1,58·10⁻¹⁰ |
| Minimo J esterno | 0,0002061 | 1,18·10⁻¹⁵ |
| Massimo lato metrico esterno | 12,604 | 12,604 |

R5, il numero di celle difettose nella stella non controlla la gravità del singolo difetto. Il volume 265202 nella numerazione ricostruita è quasi degenere. Questo è un limite della trasformazione con estremi di colonna immobili e della selezione per conteggi della prova privata. Non usarla nel remesher. Anche la stima ottimistica lascia oltre 48 mila celle difettose all'interno. Serve cambiare congiuntamente le posizioni e la connettività del fronte durante la crescita. Nessun aggiornamento del riferimento. Il file joint.npz rimane in archivio locale per controlli puntuali.
