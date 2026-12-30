# Verifica dei tetraedri pubblicati

30 dicembre 2026. La [verifica M6](../goal_iges1/m6_check.py) confronta coordinate e volumi in doppia precisione, quella [STEP](../goal_crm1/check.py) procede a blocchi. I log di VerifyPassContact descrivono il lavoro del nucleo locale durante le passate. Occorre controllare anche la mesh che comprende gli strati, le suddivisioni di pannello, la transizione e la rinumerazione finale.

[Verifica indipendente](published.inc) sui file SU2 firmati. Il lettore riconosce il formato ASCII emesso da questi job, con soli tetraedri e triangoli. Impone numerazione in sequenza, assenza di punti inutilizzati e predicato filtrato esatto Orientation di SU2 su ogni cella. Ordina le quaterne di facce conservando il segno e richiede due incidenze per ciascuna terna. O le due celle hanno orientazioni opposte, oppure c'è una cella e un solo elemento di marker. Gli spigoli della superficie indotta devono avere esattamente due occorrenze discordi. Si controllano i marker come insiemi di triangoli. L'orientazione usata nel controllo viene indotta dal volume.

Come in VerifyPassContact, le facce interne accoppiate si cancellano nel conteggio di copertura. Una sovrapposizione di volume si manifesta entrando attraverso una faccia fisica. Un contatto di misura nulla in eccesso rispetto al simplesso comune che coinvolgesse soltanto simplessi interni implicherebbe volume sovrapposto in un intorno. Basta quindi controllare ogni cella contro tutti i tetraedri con facce fisiche potenzialmente a contatto. Si usano direttamente BoundsOf, BuildTree, Query e Meets per le scatole chiuse e ConformingDisjoint per ciascuna coppia candidata diversa da sé stessa. Il controllo riunisce tutte le partizioni della pubblicazione su un solo processo, con connettività contigua.

Riunire questi file e [build_h8.py](../goal_crm1/build_h8.py) verificando pin.sha256. [Compilazione](build.py) con la libreria e i sorgenti di goal_build5, [lancio](publish.sh) con argomento build sul nodo della compilazione, poi [prova](verify.sge) su ag1. [Controlli](selfcheck.py) su una coppia valida, volume nullo, incidenza errata, faccia interna orientata nello stesso verso e compenetrazione. meshes.sha256 deve selezionare solo le righe relative alle mesh dai manifesti dei rispettivi eventi. Il controllo lascia intatti sia i file del solver sia i suoi verdetti.

## 690099, controllo dei quattro file già consegnati

[Ingressi](../goal_tets1/meshes.sha256) firmati, [ricevuta](../goal_tets1/account.log), [programma](../goal_tets1/program.sha256), [controlli](../goal_tets1/controls.log) con un caso regolare, volume negativo, incidenza errata, orientazione incoerente e contatto. Il primo controllo dei processi prima del lancio individuava compilatori di un altro progetto. Dopo verifica delle directory di lavoro e della coda, avviato un solo processo su ag1. Eseguire [publish.sh](continued/publish.sh) con argomento build sul nodo di compilazione e poi col job verify.sge. I quattro controlli leggono il file SU2 scritto, con la numerazione finale.

| Caso | Punti | Tetraedri positivi | Triangoli di bordo | Confronti di contatto | Secondi | Picco KiB |
|---|---:|---:|---:|---:|---:|---:|
| [M6 primo](../goal_tets1/goal_iges1-adapted_mesh_adap_00001.log) | 337.236 | 1.998.249 | 36.472 | 13.960.384 | 30,19 | 340.476 |
| [M6 secondo](../goal_tets1/goal_iges1-adapted_mesh_adap_00002.log) | 534.062 | 3.222.489 | 42.744 | 12.381.342 | 22,60 | 441.544 |
| [CRM-HL primo](../goal_tets1/goal_crm1-adapted_mesh_adap_00001.log) | 3.713.294 | 22.422.750 | 207.950 | 128.436.459 | 310,94 | 2.032.848 |
| [CRM-HL secondo isolato](../goal_tets1/replay-adapted_mesh_adap_00001.log) | 5.140.360 | 31.178.969 | 305.868 | 160.290.206 | 395,55 | 2.755.096 |

Facce accoppiate e orientate, nessun bordo aperto, nessuna cella non positiva, nessuna sovrapposizione rilevata. Il filtro del predicato di orientazione basta in tutti i casi. [Controllo aggiuntivo di 690085](../goal_tets1/actual.log) sul secondo file di soluzione in 33,66 s con 2.488.152 KiB di picco. Tutte le coordinate coincidono, volume minimo 1,4838877732e−9 in³, densità minima 0,00510386635 e densità di energia interna minima 1.041,52915 nelle unità del solver. Il passo CFD verifica il collegamento. Rimangono i 463.902 scarti BL e la differenza di 25.084 celle rispetto al ciclo 690061, che non ha scritto la seconda mesh. Nessuna equivalenza implicita con la nuova build.

## Controllo indipendente della versione a0d124da37

[690261](../goal_tets2/account.log) verifica le [quattro mesh](../goal_tets2/meshes.sha256) pubblicate da 690113 e 690127, prima dell'introduzione del fronte adattivo. Il programma usa lo stesso metodo descritto sopra. I [controlli](../goal_tets2/controls.log) accettano la coppia valida e riconoscono i quattro difetti introdotti separatamente. Sorgenti e firme per riprodurre la prova in una cartella accanto a goal_build6, goal_iges2 e goal_crm2.

```bash
cp publication/{build.py,verify.sge,published.inc,selfcheck.py} publication/paired/{publish.sh,pin.sha256,state.py} ../HLPW5_CAD8/cad9/build_h8.py goal_tets2/meshes.sha256 "$dest/"
cd "$dest"
sha256sum --quiet -c pin.sha256 -c meshes.sha256
nice -n19 bash publish.sh build
qsub verify.sge
```

| Caso e evento | Punti | Tetraedri positivi | Facce fisiche | Coppie candidate | Secondi | Picco KiB |
|---|---:|---:|---:|---:|---:|---:|
| [M6 1](../goal_tets2/goal_iges2-adapted_mesh_adap_00001.log) | 337.201 | 1.998.030 | 36.468 | 13.959.425 | 36,01 | 340.852 |
| [M6 2](../goal_tets2/goal_iges2-adapted_mesh_adap_00002.log) | 535.215 | 3.229.944 | 42.716 | 12.393.947 | 31,78 | 441.904 |
| [CRM-HL 1](../goal_tets2/goal_crm2-adapted_mesh_adap_00001.log) | 3.682.487 | 22.241.741 | 205.484 | 126.607.097 | 335,15 | 2.019.228 |
| [CRM-HL 2](../goal_tets2/goal_crm2-adapted_mesh_adap_00002.log) | 5.059.099 | 30.700.960 | 300.452 | 156.277.006 | 451,49 | 2.716.096 |

Tutte le 58.170.675 celle hanno segno positivo. Nessun errore di incidenza, orientazione o chiusura e nessun contatto illegittimo su 309.237.475 controlli. Le coppie riguardano il test di contatto, senza deduplicare due visite reciproche. Le firme di programma, ingressi e [risultati](../goal_tets2/receipt.list) sono state ricontrollate a fine job. I quattro file riprodotti dai restart isolati di ciascun caso coincidono con quelli del secondo evento, compresa la mesh.

Il [controllo degli stati](paired/state.py) verifica separatamente le [due soluzioni CRM-HL](../goal_tets2/state.log) anche in presenza della singola anomalia nota della storia. Le coordinate corrispondono esattamente. Le densità minime sono 0,0049872053 e 0,0051047849 e le densità di energia interna minime 1.010,68 e 1.041,73. I tempi coperti sono almeno il 99,879% per processo. Rimangono il fallimento di Buffet al passo iniziale e i rifiuti strict in tutti gli eventi. Il controllo fisico del fronte adattivo deve essere rifatto sulle sue pubblicazioni.
