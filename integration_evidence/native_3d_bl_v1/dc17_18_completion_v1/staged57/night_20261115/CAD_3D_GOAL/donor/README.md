# Prima soluzione HLPW5 con i due schemi di allocazione

R4 del 29 dicembre su 93a7b5c08b. La [prova ILU](../lifetime/README.md) non copre il Jacobiano effettivo di Navier–Stokes o la produzione della metrica e dei campioni di quota. NativeMapped usa LU–SGS. Per autorizzare il passaggio al solver reale con ILU si richiede che gli ingressi del remesher siano identici fra goal_build3 e la variante privata goal_life1. Il confronto usa il caso STEP alla prima iterazione configurata, sei rank sullo stesso host, senza rigenerazione della superficie. I dati dei due solver sono quelli dei rispettivi driver al confine tra flusso e remesher. Confrontare anche il controllo in ingresso a 689905 per distinguere una diversa compilazione dal cambiamento di allocazione.

Letti RunAdaptationLoop, PopulateBLWallH0Samples, i metodi di CSolver, il riavvio privato in replay_m6.py e i parametri della prova prefix1. Fermarsi volontariamente prima della chiamata a Remesh, una volta verificate la soluzione, la metrica e le altezze. Registrare separatamente picchi di processo, memoria residente attorno alla liberazione e iterazioni lineari impiegate. Confrontare componenti e coordinate per rank. Il confronto non vale come accettazione di una mesh, né come convergenza aerodinamica.

## 690014 su ag1, esito positivo del solo confronto

[Log](../goal_donor1/compare.log), [firme](../goal_donor1/receipt.list) e [contabilità](../goal_donor1/account.log). Stato 0, durata complessiva 660 s comprese le due compilazioni parziali. Preparare una cartella accanto a goal_build3 e goal_life1 con gli script, i manifesti e run.cfg di prefix1, controllare pin.sha256 e bases.sha256 e lanciare pair.sge. I due programmi si fermano dopo il completamento del donatore prima del primo remeshing.

| Caso | Flusso e SA, passi | Costruzione metrica rank 0, s | Picchi sommati, MiB | RSS subito prima e dopo la consegna, MiB |
|---|---:|---:|---:|---:|
| goal_build3 | 3 e 2 | 121,397 | 9131,484 | 8745,551 e 8745,551 |
| goal_life1 | 3 e 2 | 121,833 | 8693,969 | 8693,965 e 8014,871 |

Uguaglianza binaria dei campi di flusso e SA, delle posizioni e dei sei coefficienti metrici per 219472 globali e repliche. Stessa storia, stessi residui finali 0,00083385463079754753 e 0,00013105847804860198. Identici tutti i 41594 campioni, estremi 0,0007981086220683205 e 0,02 in. Rispetto a 689905, coordinate uguali, differiscono 1684 quote con massimo scarto 6,939·10⁻¹⁸ in già presente nel controllo. Nessuna sostituzione dei campioni nel checkpoint storico. La diminuzione di memoria residente nella seconda riga al momento della liberazione è 679,094 MiB. La differenza fra i casi al confine è 730,680 MiB, diversa dai 437,516 MiB di differenza fra i picchi.

Per la [nuova priorità dell'utente](../ORDER_20261229.md), conservare la modifica di memoria fra le prove private. Il confronto non copre GPU o aggiunto, né ripartenza o accettazione di una mesh. La versione produttiva del solver lineare resta invariata.
