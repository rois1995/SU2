# M6 con METRIC, quota prescritta e quota locale

[Prova privata 689547](goal_heights1/cad3d_heights.o689547), su sei rank. [Ingressi](goal_heights1/inputs.sha256), [binari](goal_heights1/program.sha256), [contabilità](goal_heights1/account.log) e [verifica delle impronte](goal_heights1/failure.sha256). Ciascun solver è arrivato all'arresto richiesto dopo H9 con codice 1. Lo script ha restituito 1 durante la verifica offline del primo caso. Si conservano i quattro stati. Restano da verificare la ricostruzione indipendente delle quote e l'identità storica. Nessuno dei quattro arresti vale come accettazione del solver.

Il primo evento ricarica la stessa base v2 di 689410 con angolo 0°, crescita 1,2 e spessore richiesto 0,01 m. Si carica dopo la preparazione CAD, quindi si osserva l'indipendenza dell'estrusione e della transizione dalla provenienza di h₀. Questo controllo non misura ancora l'indipendenza dei passaggi che hanno preparato la parete. La [copia compilata](build_heights.py) ripete l'ingresso con altezza di 1 µm, poi con tutti i campioni impostati alla stessa quota subito prima della costruzione del campo effettivo, poi con i valori originali dal solver. L'ultima esecuzione riparte dai file del primo evento di 689364 mediante il driver di 689375. Sono verificati in ingresso tutti i 381.068 punti, coordinate e campi, senza iterazione aggiuntiva.

| Caso | Vertici | File nominali medie | File medie previste con h₀ locale¹ | File reali medie | Punti BL inclusa parete | Arresti per validità | H9 superate |
|---|---:|---:|---:|---:|---:|---:|---:|
| [Fissa](goal_heights1/fixed/stages.log) | 8.181 | 40,525 | 40,525 | 40,107 | 336.297 | 1.974 | 16.128 |
| [Campioni equivalenti](goal_heights1/equivalent/stages.log) | 8.181 | 40,525 | 40,525 | 40,107 | 336.297 | 1.974 | 16.128 |
| [Campo, evento 1](goal_heights1/field/stages.log) | 8.181 | 40,525 | 34,581 | 33,936 | 285.809 | 2.442 | 16.128 |
| [Campo, evento 2 da disco](goal_heights1/second/stages.log) | 9.937 | 40,715 | 29,091 | 28,382 | 291.968 | 3.332 | 19.639 |

¹ Media aritmetica sui vertici delle previsioni con campo locale, dopo l'adattamento della base. Il limite di altitudine non cambia la previsione su nessuno dei 18.118 vertici dei due campi variabili. Si distinguono i passi tagliati all'ultimo incremento e le colonne che si fermano per non invertire il volume. Nel primo evento variabile resta un minimo di spessore realizzato del 6,96% rispetto a quello locale. Al secondo è il 5,92%. H9 misura solo l'altezza sul primo tetraedro per faccia.

Con la stessa altezza effettiva coincidono byte per byte after_h9.bin, crescita e connettività di parete. Anche i dati delle colonne coincidono escludendo la disponibilità diagnostica dell'altitudine. Il campo variabile fra 1,54 e 9,58 µm produce 50.488 incrementi in meno rispetto alla quota fissa. I rapporti H9 stampati sono fra 0,914634 e 1,079982 sul primo evento variabile.

Sul secondo evento, **prima** dell'adattamento della base, BL15C_C2 confronta due stime sullo stesso tensore tangenziale graduato con α = 0,27944. La media pesata per area passa da 41,5963 a 27,9196 file e la complessità di strato stimata da 423.777 a 301.321. La differenza di 122.456 unità supera il 24% della complessità nominale totale. A parità di metrica, sommando 76.438,1 per la parte esterna del modello si ottiene circa 377.759 contro 500.215. La correzione della previsione è motivata. Ricalibrare α può anche aumentare i costi della risoluzione tangenziale. L'ordine di grandezza di 500.000 è una complessità, senza requisito di raggiungere esattamente quel numero di nodi.

| Caso | Tetraedri di strato | Esterni | Esterni q o J bassi | Esterni L > 1,8 | Unione delle violazioni | Massimo parziale s | Somma picchi MiB |
|---|---:|---:|---:|---:|---:|---:|---:|
| Fissa | 1.941.526 | 532.204 | 9.474 | 170.364 | 170.596 | 52,651 | 5.267,80 |
| Equivalente | 1.941.526 | 532.204 | 9.474 | 170.364 | 170.596 | 50,759 | 5.273,73 |
| Campo E1 | 1.645.164 | 544.387 | 10.057 | 178.281 | 178.486 | 50,735 | 5.039,35 |
| Campo E2 | 1.678.551 | 790.381 | 12.083 | 203.156 | 203.417 | 154,980 | 9.739,81 |

Sono picchi RSS delle sei righe native finali, ricontati sui singoli processi. I wrapper esterni all'aborto MPI conservano rispettivamente 1, 1, 4 e 1 misure su 6. La fase CAD finale, il trasferimento e la prosecuzione CFD non sono stati eseguiti. La qualità esterna fallisce in tutti i casi. La tabella esclude le celle protette che richiedono anche la metrica fisica normale della fila.

## Diagnosi R3 e confronto fra versioni

[Prima lettura](goal_heights1/audit.log). Il controllo confrontava direttamente il fronte di H6 con i punti del volume dopo la riassegnazione dei parametri sulla simmetria. Per esempio al vertice 468715 con quota fissa la coordinata y passa da −2,0718797224582525e−13 a −1,0622198492985935e−13 m. NativeRemeshRun ricalcola il punto sugli elementi affini, impone le coordinate aggiornate a ogni incidenza e respinge un'inversione. Il nuovo lettore deve verificare connettività, ID e coincidenza esatta fuori dal bordo libero, misurare ogni spostamento del bordo e usare il volume effettivo per H9.

Confronto storico non identico. Rispetto a 689410, con lo stesso ingresso del primo evento, coincidono growth.txt e tutte le sei tabelle di taglia al fronte dopo normalizzazione dei separatori. Il primo esempio di cella lontana dal fronte sul rank 0, ID 984, ha q 0,86393719523831203 nel controllo e 0,86393719523831214 prima di H8 nella nuova misura. Gli scambi H8 passano da 134 a 130. Le violazioni esterne da 178.467 a 178.486. Su disco al secondo evento il numero di vertici di parete passa da 9.943 a 9.937 rispetto a 689375, con 19.639 facce anziché 19.651. Sono binari diversi, con osservatori diversi e aggiornamenti intermedi del solver compresa la misura del trimming. Si conserva il fallimento di identità senza attribuirlo a una singola modifica in assenza di isolamento. Il confronto fisso con campioni equivalenti usa invece lo stesso binario.
