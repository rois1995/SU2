# Apertura dello strato sulle creste convesse

## R4 e prova discriminante

Il [limite sui raggi](../opening/README.md) e le due prove di [suddivisione](../refine/README.md) e [riconnessione](../slabs/README.md) escludono una corona a un solo vertice per colonna con le facce esterne già bloccate. Studiati BuildBLWallFrame, ColumnStep, FirstAdvanceOrder, AdvanceTriangle, la costruzione con elasticità, ApplyBLTransition, RowMetric, NodalMeasures, VerifyBLFirstHeights e le letture indipendenti di columns.py e volume.py. La nuova libertà si deve creare prima del raccordo. Non cambiare spessore, angolo, prima altezza, progressione o tensore per correggere uno scarto.

Ripartire da 690030 e 690032, incluse tutte le fermate effettive. Una cresta con due lati convessi e due settori di facce separabili può aprirsi dopo il primo strato. Togliendo i due lati dal collegamento fra facce incidenti, determinare le normali dei due settori e suddividere l'angolo tra esse. Mantenere il vertice comune finché la distanza metrica fra i due raggi normali, prolungati virtualmente dalla parete, raggiunge un passo tangenziale. Usare il vertice dello strato precedente come centro della crescita radiale. Ogni direzione percorre la stessa sequenza delle altezze originali. Ripartire l'arco fra gli estremi in intervalli di lunghezza metrica prevista al più unitaria. Tutti gli altri vertici conservano i raggi originali.

Fra i due settori si apre una striscia di volume per lato di cresta. La sua sezione iniziale segue la stessa diagonale dell'estrusione in base all'ordine di avanzamento. Far avanzare i quattro vertici della sezione lungo i loro archi nell'ordine degli angoli medi normalizzati. Invertire anche i pareggi sulla sezione percorsa in senso opposto. Verificare orientamenti, facce esposte e stesse triangolazioni sulle sezioni adiacenti. Controllare sulle facce originarie sia il caso di controllo sia il caso aperto. Separare le violazioni introdotte nel settore da quelle eliminate sulla superficie originaria. Contare i lati obbligati di 690041 conservati alle stesse profondità. La prova privata precede ogni valutazione di adeguatezza al volume esterno e non sostituisce i controlli di contatto, H9 e di qualità integrati.

Un solo volume negativo nella fascia ricostruita esclude l'adozione diretta. La disuguaglianza di Cauchy nella metrica di parete M dà anche una condizione necessaria indipendente dai raggi proposti. Per uno spostamento d di quota normale h rispetto a n, la lunghezza metrica minima è h diviso la radice di nᵀM⁻¹n. Se supera 1,8 occorre distinguere la suddivisione del volume dal mantenimento delle quote. Aggiungere solo raggi alla stessa quota non può correggere quello spigolo assiale.

## Esito privato del 30 dicembre, 3d6d10da6c

Riunire i file di [trial.sha256](trial.sha256) in una cartella temporanea. columns.py e volume.py sono nella cartella superiore, stars.py in goal_crm1, forced-initial.csv in goal_opening1/hlp. Controllare anche inputs.sha256 da checkpoints. Su un core eseguire `python3 -Bu fan.py PERCORSO_CHECKPOINTS` e `python3 -Bu diagnose.py PERCORSO_CHECKPOINTS`. Tempi reali 8,50 e 2,95 s, picchi 377.672 e 392.656 KiB. I 16 controlli artificiali di orientamento e collegamento passano. Le posizioni di controllo coincidono entro 2e-10 nelle unità del caso. Primo strato e altezze invariati. Sono le colonne prima della ricombinazione, con il vincolo normale di metà passo e l'incremento direzionale di transizione agli estremi. Restano da ricalcolare il fronte esterno, le collisioni e la chiusura.

| Caso e zona | Tetraedri | Invertiti | Forma q o J | L | Unione sui positivi | L massima sui positivi |
|---|---:|---:|---:|---:|---:|---:|
| M6, stazioni modificate prima | 23.364 | 0 | 504 | 6.627 | 6.645 | 8,233 |
| M6, stesse stazioni aperte | 23.364 | 1.059 | 871 | 3.537 | 3.835 | 6,543 |
| M6, settori aggiunti | 12.694 | 0 | 879 | 2.345 | 2.529 | 6,944 |
| CRM-HL, stazioni modificate prima | 247.501 | 0 | 37.842 | 193.607 | 193.613 | 22,223 |
| CRM-HL, stesse stazioni aperte | 247.501 | 36.848 | 2.980 | 114.821 | 117.071 | 6,980 |
| CRM-HL, settori aggiunti | 544.821 | 0 | 1.566 | 12.316 | 12.828 | 5,864 |

[Conteggi](trial.log) per strato su [M6](layer-1.csv) e [HLPW5](layer-2.csv). Si aprono 377 e 2.308 vertici, con al più 4 e 18 divisioni angolari e 2.567 e 100.549 punti supplementari. Il limite inferiore assiale rimane sotto 1,8 su tutte le 18.532 e 143.746 posizioni verificate, massimi 0,43028 e 1,67788. Questo test non dimostra l'incompatibilità della soglia. Tra i [602 lati obbligati](forced.csv) 601 sono toccati e 476 restano lunghi. Da 21,723 a 2,691 sulla coppia 9662 e 25547. Massimo del gruppo 6,009.

**R5, prova esclusa.** I settori sono positivi ma cedono i pannelli adiacenti con uno o due vertici aperti. [Prima inversione](diagnose.log) di M6 al livello 19 sul pannello 19219. La proiezione dell'incremento sul verso iniziale è +9,4494e-5 m e sul verso della faccia corrente è −1,9317e-5 m. Su CRM-HL al livello 16 sul pannello 78207 si passa da +0,016218 a −0,003310 in. Tutte le inversioni avanzano nel verso iniziale, 1.047 e 36.828 lasciano già la faccia capovolta rispetto alla base. Si concentrano su 239 e 2.659 pannelli. Solo 464 e 2.278 seguono almeno una terminazione, tutti gli angoli apribili di quella stazione sono già aperti. Separare le direzioni sulla sola cresta perde la compatibilità con il campo dei vicini. Occorre coordinare i moti sulle due superfici fin dall'interno delle falde prima di costruire i settori. Nessun cambiamento produttivo o modifica dei criteri.
