# Chiusura della superficie e confronto del ciclo con la rilettura

## Controllo delle sorgenti del 30 dicembre, 08:45 CET

Base 917884d1bd, prove registrate fino a 1f67c89eca. M6 690043 non supera la qualità, CRM-HL 690061 manca anche il tempo del secondo evento. Il secondo trasferimento di 690085 usa più tetraedri e uno stato ripristinato dal disco, con un lettore e una diversa esecuzione della fase CAD. Le quattro [pubblicazioni](../publication) devono ancora superare il controllo indipendente su connettività, orientazione e contatti. L'obiettivo successivo richiede i due eventi continui e il secondo isolato nella stessa versione. Confrontare i risultati fisici e l'intera storia dell'estrusione usando [questi strumenti](../twin/README.md).

1. [690081](../rims/README.md) individua un errore di costruzione. Una proiezione distante sulla faccia principale induce altre bisezioni obbligate di una traccia già rappresentata entro tolleranza. Verificati StateSurfaceGeometry, SheetFoot, SampleBound, CADSamples, CADWallDistance, le chiamate nelle cavità e la costruzione dei supporti. Su fallimento della stima principale usare i bordi trimmati adiacenti già ammissibili per la proiezione sulla stessa entità. Il test nuovo usa la corda del problema e la stessa carta con proprietario diverso come controllo negativo. Una stima per il controllo della distanza non fornisce né un vincolo di proiezione né una nuova normale. Controllare nel ciclo anche le suddivisioni evitate e la risoluzione dei 27 supporti. Nessun cambiamento a tolleranze, mobilità o ADAP_ANGLE.
2. [690083](../nearest/README.md), [690085](../resume/README.md) e [690092](../anchors/README.md) circoscrivono il costo determinante delle richieste CAD. Letti la costruzione per celle della griglia, il ciclo di ricerca, la distanza al triangolo, le due chiamate con suggerimento di faccia, il ripiego su ValueOfUV e il controllo continuo. Gli indici dell'albero per ciascuna cella conservano il primo triangolo in ordine di ingresso per i pareggi, compresi quelli fra celle. Usare il riquadro di faccia solo dove si richiede appartenenza al dominio trimmato. Riutilizzare solo coordinate UV finite con identici faccia e punto, nel modello interessato. Se il diametro fra due angoli supera quello della sfera, conservare il debito di prova della cella parametrica. Si richiede sempre il certificato continuo completo. Il controllo con soluzione vincolata al rettangolo 690080 ha alterato le distanze e resta escluso.
3. [Previsione della prima fila](../footprint/README.md) e [base ortonormale](../gram/README.md). Verificati RunLocalBL, il caricamento del secondo campo, entrambe le chiamate pre-BL a RunLocalCore, RunPass, RepairCADWall, CADWallDisk, CADCavityFill, PrepareSurfaceCollapse, il commit delle cavità, il controllo dei contatti fra proprietari e i test CADPatch3D. Nelle prove private l'operatore agisce sulla base salvata. Nel solver può intervenire alla fine dell'ultima passata ordinaria di chiusura, prima di LocateCADDefects. Nel percorso distribuito la prima passata usa Adapt. Solo Close con geometria CAD e parete BL attiva può cambiare. Il supporto originario deve avere un proprietario valido e le curve restano vincolate. Il nuovo costo opera nella fase di miglioramento, con passo normale di riferimento unitario. Richiedere anche i conteggi misurati sui tetraedri dopo la crescita e su H8. Un guadagno previsto non giustifica da solo la scelta. La base di 689969 contiene già cambiamenti privati rispetto a 690043. Il confronto integrato dovrà usare l'IGES originale.
4. [Firme](selection.sha256) del modello, della [variante sulle giunzioni](trim.py) e del test. [Patch di parete](../orthogonal/trial.patch) con controllo di provenienza separato. Per le prove di esecuzione usare gli oggetti del solver di goal_build5 e il suo toolchain. Controllare i gruppi esistenti, i quattro test selezionati su modello misto, le scelte geometriche e le misure di BL a parità di legge. I nuovi osservatori e il caricatore sono privati e non devono modificare la sequenza del ciclo. Nessuna nuova opzione nel solver e nessun intervento sul 2D.

Lettura adottata. Un tempo inferiore in un riavvio con un'altra estrusione non certifica l'equivalenza del calcolo. L'uguaglianza dei tre piani iniziali in 690092 si ferma prima del moto elastico. La nuova prova richiede anche il confronto delle decisioni per strato, delle mesh, dei riferimenti, del riavvio e delle storie. Mantenere separati esito del solver, conformità dei file e qualità di tutta la mesh. Il limite complessivo del PC resta locale. Per la coppia CRM-HL si richiedono 32 GiB per ciascuno dei sei processi in base al picco aggregato di 176.566 MiB di 690085. Rimangono fermi i 5.400 s per evento.

## Riproduzione delle prove G1

Il gruppo nuovo in GeometryBackend3D_tests sposta i numeri di riga delle prove che lo seguono. La selezione G1 include lo stesso file con firma bd41430d08d5. Lasciare intatto il manifest storico. La [preparazione](pinned.sh) controlla i 111 file della prova con la stessa lista. Mantiene una copia del solo sorgente di test originale, con il percorso delle intestazioni che porta alla candidata e la stessa rimappatura di __FILE__. Il resto dei dati viene letto direttamente dalla candidata. Compilare il test aggiuntivo nel gruppo misto della build e usare il test storico con le librerie ricostruite per G1. Nessuna modifica ai numeri di riferimento.

R3. La prima verifica in locale ha usato una cartella contenente solo i sorgenti del driver privato, senza gli altri 110 file di test. Ripetuta sul checkout con il singolo file di test estratto da 917884d1bd. Verificate le 111 firme e tutte le inclusioni relative del sorgente isolato. Confronto delle esecuzioni da fare su CFDHub.

## Integrazione dopo 22c9752c63

Il job 690099 è terminato con esito positivo sulle quattro pubblicazioni precedenti. Applicate le modifiche già verificate sulle due basi e il collegamento in NativeRemeshRun.inc. Aggiunto un controllo con una stella di raggio 10 e due vertici di un pannello alla stessa altezza, distanti circa 10⁻⁹. Il determinante della matrice di Gram nella base dei due lati si arrotonda a zero mentre il pannello resta orientato. Un lato protetto deve restare intatto senza perdere la stella. La prova del chiamante integrato, le prove di regressione e la qualità complessiva restano aperte.

## Candidata a0d124da37

[Dodici file](../goal_build6/delta.sha256) applicati alla copia congelata di goal_build5. [Ricevuta della compilazione](../goal_build6/compile.log), [collegamento](../goal_build6/build.log), [firme](../goal_build6/runtime.sha256). I due file parent.sha256 e links.sha256 coincidono con quelli della candidata precedente. Il percorso usa lo stesso nodo di compilazione e gli stessi oggetti per CEulerSolver e CSinglezoneDriver.

[690108](../goal_build6/account.log) supera [21 gruppi e 39 processi](../goal_build6/suite.csv). L'unica variazione nelle righe di esito di 690042 riguarda i due gruppi ampliati. Il gruppo misto passa da due casi e 95 asserzioni a quattro e 144. Il gruppo delle cavità passa da 16 casi e 1.051 asserzioni a 17 e 1.151. Le prove a due e quattro processi restano positive. La compilazione di riferimento produce il solver con firma 159005a5f084. La coppia continua e isolata è una prova separata con osservatori di fase e lettore privato inseriti in questa build.

## 690113, M6 IGES dalla mesh originale

[SGE](../goal_iges2/account.log), [configurazione](../goal_iges2/run.cfg), [sorgenti della prova](../goal_iges2/pin.sha256), [ingressi](../goal_iges2/inputs.sha256), [risultati](../goal_iges2/results.sha256), [storia CFD](../goal_iges2/history.csv), [risorse](../goal_iges2/resources.csv), [trasferimento](../goal_iges2/transfer.csv), [lettore fisico](../goal_iges2/check.log) e [bilancio per strato](../goal_iges2/ledger.log). Ripetere con [events.sge](../goal_iges2/events.sge), prima con argomento build sul nodo dei compilatori poi con sei processi su ag1, 12 GiB richiesti per slot. Riprodurre le tabelle di tempi e integrali con [resources.py](../cycles/resources.py) sulla directory dei risultati. Le copie di prebl, columns e triangles stanno anche in checkpoints/goal_iges2 sul disco locale. Lo stesso eseguibile privato 9d6e444c37ba è predisposto per il secondo evento su disco.

Eseguita la configurazione originale a 10° di vincolo geometrico e incidenza 3,06°. Gli ingressi CFD corrispondono al controllo 690043. Le decisioni sul nuovo ventaglio rimuovono due e quattro centri. Job da 1.449 s, uscita CFD 0, uscita SGE 1 per entrambi i [controlli](../goal_iges2/ledger.time) di [qualità](../goal_iges2/check.time). Nessuna cella priva di misura. I due cicli non sono ancora accettabili.

| Misura | Primo | Secondo |
|---|---:|---:|
| Iterazioni CFD dopo la sostituzione, 20 iniziali | 500 | 500 |
| Punti e tetraedri | 337.201 e 1.998.030 | 535.215 e 3.229.944 |
| M→S massimo e S→M campionato, mm | 0,0965485 e 0,0957762 | 0,087861 e 0,0865983 |
| Supporti, tessere certificate in continuo | 8/8 e 33.707 | 8/8 e 33.694 |
| H9, rapporto con la quota locale | 15.504/15.504, 0,914634–1,079987 | 20.773/20.773, 0,914634–1,07996 |
| Colonne, strati min/p10/p50/p90/max | 7.870, 20/29/36/38/39 | 10.506, 14/23/27/36/39 |
| Frazione di spessore min/p10 | 0,614118 / 0,970980 | 0,639151 / 0,969470 |
| Fermate per validità e contatto | 5 e 3 | 3 e 2 |
| Tempo nativo massimo e copertura minima | 136,371 s e 99,84% | 214,192 s e 99,85% |
| Somma dei picchi al ritorno nativo e dopo la sostituzione, MiB | 7.583 e 8.805 | 12.726 e 16.999 |
| Sostituzione, di cui trasferimento | 34,879 s, 29,179 s | 78,972 s, 69,872 s |
| Massimo scarto relativo degli integrali del flusso | 5,276×10⁻¹⁶ | 0 alla precisione stampata |
| ν̃ limitata, scarto relativo residuo | 4.623 e 4,321×10⁻¹⁶ | 6.970 e 1,014×10⁻¹⁰ |

La somma del limite per campionamento e deflessione supera 0,1 mm. Per il verdetto fanno fede le suddivisioni continue, senza insuccessi né pannelli indeterminati. Basi osservate identiche ai due native_bl_base. Alla seconda proiezione 39.444 nodi P1, nessun ripiego. Previsione della complessità alla stessa scala 478.301 contro 331.962 punti BL usando quota costante e locale, rispettivamente. La previsione con 168.485 esterni è 500.447 a fronte di 535.215 punti. I contributi effettivi sono 373.088 e 162.127. La ricombinazione introduce 63.634 punti nella fascia. Questa è una parte dello scarto, insieme al diverso numero effettivo di colonne e strati. I 500.000 punti sono un obiettivo di complessità. I due trasferimenti hanno zero stati inammissibili, densità minime 0,55069 e 0,42767, energia interna per volume minima 114.339 e 86.935. Lo scarto ν̃ dopo i limiti al secondo evento peggiora da 4,481×10⁻¹¹. Il valore finale log RMS della densità è −4,57518. Questi risultati non attestano convergenza aerodinamica.

### R5 e scelta della costruzione

| Dominio | Tetraedri | q | J | Forma | L | Entrambi | Almeno uno |
|---|---:|---:|---:|---:|---:|---:|---:|
| BL 1 | 1.760.313 | 2.112 | 1.949 | 3.023 | 18.537 | 1.401 | 20.159 |
| Esterno 1 | 237.717 | 553 | 477 | 604 | 7.317 | 513 | 7.408 |
| BL 2 | 2.222.196 | 1.582 | 1.461 | 2.423 | 34.594 | 386 | 36.631 |
| Esterno 2 | 1.007.748 | 234 | 187 | 252 | 13.495 | 202 | 13.545 |

La prima violazione è già nella [prima fila](../goal_iges2/distribution-1.csv), 85 difetti di forma e 73 di lunghezza, 156 distinti. [Evento 2](../goal_iges2/distribution-2.csv), 279 e 302, 552 distinti. Le celle BL fuori specifica scendono rispetto a 690043 da 20.314 a 20.159 e da 37.211 a 36.631. Le terminazioni per validità del secondo evento scendono da 123 a 3, quelle per contatto aumentano da 1 a 2. Il minimo di strati diminuisce da 15 a 14. Non è isolabile il contributo di un singolo operatore al secondo evento dopo il cambiamento della prima soluzione.

Restano 27.567 e 50.176 difetti nell'intero volume. Tra i tetraedri BL con L eccessiva, 17.121 e 23.762 sono oltre lo strato 20. Invece 1.623 dei 2.423 difetti di forma del secondo BL stanno nei primi dieci strati. I [limiti analitici](../limits/README.md) isolano anche i triangoli su cui il solo spostamento dell'apice è insufficiente. La correzione del ventaglio è utile prima del BL ma non risolve la connettività tra colonne. Nessuna modifica delle soglie. Verifica esatta indipendente di orientazione e contatti da ripetere su queste due pubblicazioni. Restano aperte le regressioni sulla stessa candidata.

## Secondo evento M6 da disco, 690123

[Controllo](../goal_iges2/replay/check.log) su sei processi, stesso eseguibile strumentato 9d6e444c37ba del 690113. La prova privata rilegge la prima mesh, le due basi persistenti e il restart CFD, ripristina il target e i campioni locali ordinati del secondo evento, salta il primo ciclo CFD e ricalcola l'adattamento. Sono identici xyz e sei campi su 337.201 punti. Coincidono gli ingressi della costruzione, la base prima dell'estrusione e le 443 osservazioni di crescita per processo. Il conteggio delle differenze di arresto dopo l'unione MPI è zero, limitatamente ai voti registrati. I 15.482 punti di bordo hanno la stessa dimensione e lo stesso legame CAD.

[File pubblicati](../goal_iges2/replay/results.sha256) contro [continuo](../goal_iges2/results.sha256), identici mesh, native_ref, native_bl_base e restart. [Confronto](../goal_iges2/replay/ledger.log) su 500 passi di 18 valori CFD, zero differenze. H9 su 20.773 triangoli, CAD 8/8. [Trasferimento](../goal_iges2/replay/transfer.csv) con variazioni di flusso nulle alla precisione stampata, Nu_Tilde limitato in 6.970 punti, variazione relativa 1,014e−10. Minimi di densità e densità di energia interna 0,42767 e 86.934,54 su 535.215 punti. [Tempi e memoria](../goal_iges2/replay/resources.csv) con massimo nativo 216,315 s, copertura minima 99,85%, sostituzione 80,563 s di cui 70,990 di trasferimento. Somma dei picchi 11.913,81 MiB al ritorno del remesher, 15.998,32 MiB a fine processo.

R5, SGE 1 dopo 901 s con CFD_RC=0. L'unico rifiuto del controllo finale è q/J/L. Si riproducono esattamente i 36.631 difetti BL e i 13.545 esterni, nessuna cella BL senza misura. La prova stabilisce la ripartenza con il medesimo target. Restano aperte qualità e ammissione dell'intero ciclo.
