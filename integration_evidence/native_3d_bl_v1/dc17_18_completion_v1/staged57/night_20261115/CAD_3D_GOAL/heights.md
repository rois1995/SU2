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

[Prima lettura](goal_heights1/audit.log). Il primo controllo confrontava direttamente il fronte di H6 con i punti del volume dopo la riassegnazione dei parametri sulla simmetria. Per esempio al vertice 468715 con quota fissa la coordinata y passa da −2,0718797224582525e−13 a −1,0622198492985935e−13 m. NativeRemeshRun ricalcola il punto sugli elementi affini, impone le coordinate aggiornate a ogni incidenza e respinge un'inversione. Il nuovo lettore è stato progettato per verificare connettività, ID e coincidenza esatta fuori dal bordo libero, misurare ogni spostamento del bordo e usare il volume effettivo per H9.

Confronto storico non identico. Rispetto a 689410, con lo stesso ingresso del primo evento, coincidono growth.txt e tutte le sei tabelle di taglia al fronte dopo normalizzazione dei separatori. Il primo esempio di cella lontana dal fronte sul rank 0, ID 984, ha q 0,86393719523831203 nel controllo e 0,86393719523831214 prima di H8 nella nuova misura. Gli scambi H8 passano da 134 a 130. Le violazioni esterne da 178.467 a 178.486. Su disco al secondo evento il numero di vertici di parete passa da 9.943 a 9.937 rispetto a 689375, con 19.639 facce anziché 19.651. Sono binari diversi, con osservatori diversi e aggiornamenti intermedi del solver compresa la misura del trimming. Si conserva il fallimento di identità senza attribuirlo a una singola modifica in assenza di isolamento. Il confronto fisso con campioni equivalenti usa invece lo stesso binario.

## Verifica indipendente delle quattro uscite, 689550

Il [lettore corretto](audit_heights.py) ripercorre i quattro casi senza rilanciare il solver. I [risultati](goal_review1/heights.log) verificano ID, connettività, spostamenti solo sul bordo aperto, volumi effettivi per H9 e somme dei sei picchi. Spostamento massimo 1,410e−12 m su 232 punti al primo evento e 1,364e−12 su 233 al secondo. I controlli delle altezze terminano. L'asserzione finale di identità storica fallisce come sopra. Il secondo ingresso da disco coincide nei sei campi e nelle coordinate dei 381.068 punti posseduti.

Per i due campi variabili la ricostruzione esaustiva usa il campione più vicino, la mediana superiore sul vertice e i suoi vicini, i limiti da 1 a 50 µm, 0,2 volte il minimo spigolo e 0,35 volte l'altitudine minima incidente. Coincidono le altezze anche dopo la gradazione. L'altitudine non cambia la previsione su queste basi.

| Evento | Campioni | Posizioni nuove | Passaggi di gradazione | Valori modificati | Massimo rapporto su spigolo | Massima pendenza | Min e max H9 locale |
|---|---:|---:|---:|---:|---:|---:|---|
| 1 | 19.506 | 2.116 | 6 | 3.126 | 1,14 | 0,005929 | 0,914634–1,079982 |
| 2 | 8.181 | 2.492 | 12 | 5.620 | 1,14 | 0,014919 | 0,914634–1,080000 |

## Qualità sui volumi salvati

[volume.py](volume.py) ritrova i conteggi della metrica nodale e delle lunghezze P1 sulle 215.411 celle esterne prima di H8 di 689410, di cui 114.549 fuori soglia. Su HLPW5 prima del BL di 689469 [falliscono](goal_review1/volume.log) 35.055 su 2.731.218 celle, 27.679 su 643.436 incidenti alla parete e 1.451 su 3.471 incidenti ai vertici dei 243 triangoli implicati. La lunghezza massima è 11,04891 nella cella 16074.

Per discriminare le strategie sul lato protetto, [layer_metric.py](layer_metric.py) usa le 1.645.164 celle di 689410, ricostruisce le colonne e confronta due ipotesi fisiche stabilite dalla parete. In entrambe la metrica composta M conserva la componente tangenziale e riceve il contributo positivo max(0, 1/hₖ² − 1/(nᵀM⁻¹n)) nnᵀ per la quota teorica hₖ = h₀ g^(k−1). La normale è quella di parete o quella prevista a metà fila dalla crescita libera. La quota non viene adattata all'arresto della colonna. Per i baricentri si interpola la metrica dei genitori. È un confronto diagnostico, non una certificazione del target finale.

Con la normale di parete [falliscono](goal_review1/layer.log) 348.851 celle. Con la normale prevista falliscono ancora 147.949 celle, di cui 3.946 su 47.823 nella prima fila ordinaria, 129.341 su 1.567.971 nei prismi completi successivi, 12.953 su 27.126 con vicini arrestati e 1.709 su 2.244 figli delle 561 suddivisioni baricentriche H9. La parete, le diagonali di strato e la transizione esterna richiedono un progetto comune prima di fissare il fronte.

[Pulizia verificata](goal_review1/retired.log). Ritirati i tre binari riproducibili di 689548 e deduplicato il volume equivalente dopo verifica di hash e contenuto. Risparmiati 273.128.200 byte.

## Candidata a66c157d14, da verificare

[Controllo dei sorgenti e condizioni di prova](design.md). Si raccoglie il campo sui proprietari CFD prima che il gruppo di lavoratori venga ristretto. Si usa la stessa legge locale per la bisezione sulla base salvata e la successiva estrusione sulla nuova parete. C2 continua a calcolare le due stime sullo stesso tensore. Per le prove si conserva [la versione del lettore usata dal 689550](goal_review1/audit_heights.py). Il [lettore riutilizzabile](audit_heights.py) applica le stesse verifiche anche a un singolo evento. Il [confronto della nuova proiezione](review_projection.py) riporta i cambiamenti di mesh rispetto a 689547 e verifica la coerenza di C2, i sei ingressi, la quota imposta, H9 e il certificato.

[Impronte](candidate.sha256) dei quattro sorgenti candidati. La [compilazione](build_projection.py) usa le copie separate sullo stesso albero e gli stessi oggetti di 689547. Il [lancio](projection.sge) prevede le prove sintetiche su uno, due e quattro processi, poi il secondo evento su sei processi con il controllo M6 a 0° fino al certificato. Il caso originale a 10° e la riproducibilità integrata richiedono le prove successive.
