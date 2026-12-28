# HLPW5 TC1, primo passaggio dopo le modifiche CAD

## Perché salvare il primo passaggio

Il checkpoint v1 del job 688889 richiede gli ID delle facce originarie della partizione a 20 processi. [Il punto 220760](../README.md) ha già mostrato che l'aggancio alla faccia 42334 su un'altra partizione sbaglia di 1.141,925 pollici. Riconoscere la superficie più vicina per tentativi renderebbe ambiguo il confronto. In più, la dimensione della parete finale e il consumo di memoria su sei processi sono ancora da misurare.

Si riparte dalla mesh TC1, dal file di simmetria e dallo STEP ricevuti. Conservare la configurazione di 688889, con il numero di rank adeguato ai sei consentiti e il limite complessivo di 19.073 MiB attivo. Il target resta quattro milioni. Il processo di misura non avvia il BL e non può scrivere una mesh adattata. La prova copre l'ingresso, il campo composto, le operazioni del primo passaggio e lo scambio di proprietà. I passaggi successivi, compresa la migrazione CAD mirata tra i due cicli di superficie, restano da eseguire.

## Confine dello stato e verifica del sorgente

[Lo strumento privato](hlpw5_prefix.py) compila copie temporanee nella sola cartella di prova e controlla gli hash del sorgente 6f7227ccb6. Prima di pubblicare l'autorità iniziale scrive initial.native_ref tramite WriteReference. Prima di run_pre_bl_surface_adapt salva input.bin con i tensori effettivi dopo scala e vincolo di anisotropia, le coordinate e la proprietà delle celle e il payload del bordo. Scrive after1.bin dopo il primo passaggio. Per ottenere un bordo riutilizzabile chiama InstallLocalSurface con le modifiche scambiate. Questa materializzazione intermedia non fa parte dei tempi ordinari del primo passaggio. Non si possono riprendere i passaggi successivi da questo file fingendo di aver conservato le strutture temporanee della sequenza interna.

Lo script di prova ammette soltanto l'arresto diagnostico esplicito, i due salvataggi riusciti e un primo passaggio per rank. Il codice di uscita del solver deve indicare un rifiuto. Sono richiesti i manifesti dei file. Un risultato sul ritaglio o sul prefisso non convalida la parete completa. Il confronto con la prova storica a venti processi è diagnostico, dato il diverso partizionamento.

## Prova 689406 e controllo dei due salvataggi

Produzione 6f7227ccb6. Usare [hlpw5_prefix.py](hlpw5_prefix.py), [il launcher](hlpw5_prefix.sge) e build_h8.py nella versione 5e17c8947a. [Manifesto di ingresso](prefix1/inputs.sha256), [risultati conservati](prefix1/outputs.sha256), [fine diagnostica prevista](prefix1/hlpw5_prefix.o689406). La prova privata ha interrotto il solver come previsto, con uscita 1. Lo script ha verificato che ciascun rank avesse completato un solo passaggio e ha restituito 0. Durata su sei rank 1.205 s inclusi lettura e campo iniziale. Il rispetto del limite del singolo passaggio non garantisce quello dell'evento intero.

| Stato | Vertici | Tetraedri | Facce di parete | Minimo volume in³ | Somma dei picchi dei rank, MiB |
|---|---:|---:|---:|---:|---:|
| Prima del passaggio | 219.472 | 1.224.216 | 77.264 | 1,50724e-4 | 13.361,76 |
| Dopo passaggio e scambio | 566.094 | 2.896.724 | 318.743 | 5,16215e-9 | 15.681,75 |

Conservare su CFDHub in cad8_review_1a8dc00cc2/cad9/prefix1 i due file input.bin e after1.bin insieme a initial.native_ref. Dopo la verifica degli hash, eseguire [check_prefix.py](check_prefix.py) con [stars.py](../stars.py) accanto ai binari. [Il controllo](prefix1check/check.log) ha letto ciascuna cella, verificato connettività, proprietari, segno dei volumi e fattorizzazione di Cholesky di tutti i tensori. Entrambi i file contengono lo stato dei parametri di superficie. Il secondo stato ha 30.295.080 byte e una ripartizione tra 411.732 e 548.759 celle per rank. Non è stato eseguito un restart dal secondo stato.

[Contatori](prefix1/stages.log). I 923,55 s di costruzione fino al secondo salvataggio includono il primo passaggio di 857,20 s e il nuovo stato di superficie. Sul rank 2 il controllo di distanza costa 228,51 s di cui 180,36 s nei campioni. I collapse di superficie richiedono 327,55 s di cui 154,65 nei campioni, 69,23 nel bound e 60,72 per il contatto. Solo il campionamento delle due fasi vale 335,01 s su quel rank. I contatori di tutti i rank mostrano 70.539 campioni non convergenti su 3.746.732 nella fase di distanza, 98.488 collapse superficiali e 1.590 riconnessioni multi-apice accettate su 7.177 tentativi. Nessuna delle 438 prove di ricostruzione allargata è stata accettata. I 26.463 residui interni della fase distanza sono precedenti alle riparazioni. Non misurano il numero di violazioni finali dello STEP.

[I giri volumetrici](prefix1/sweeps.log) contano 1.192.133 split nel primo giro e 888.230 collapse nel secondo. Sul rank 2 il numero di tetraedri sale da 198.516 a 1.338.060 e si assesta a 544.185 prima della migrazione. I contatori non permettono di dire quali singoli split vengano annullati. La verifica successiva sul CAD deve isolare i costi della valutazione sugli stessi punti e preservare la classificazione esatta, l'ordine e gli esiti delle modifiche.

## Profilo STEP su stato immutabile

Riprendere after1.bin insieme alla sua initial.native_ref e riagganciare lo STEP in pollici. [Il programma](cost_probe.inc) riesegue solo Samples su tutti i 318.743 triangoli di parete dello stato salvato in ordine canonico. È una popolazione diversa da quella visitata in corso di adattamento. I tempi e i conteggi della prova vanno interpretati separatamente. [La copia di misura](build_cost.py) aggiunge [un contatore](specific_cost.inc) a ProjectOnSpecificFace con la chiave completa di faccia, coordinate, richiesta della normale e della curvatura. Conta anche i risultati discordi a parità di chiave e il tempo inclusivo delle chiamate che ricorrono a ValueOfUV. Nessun risultato è riutilizzato. Dopo la misura, per i soli campioni senza una proiezione valida, cercare un testimone su una curva incidente alla faccia di partenza e valutarne la distanza con la tolleranza del marker. Un testimone vicino dimostra una distanza puntuale entro tolleranza. Non prova orientazione, ammissibilità di uno split o copertura dell'intera superficie.

### 689413, misura a superficie fissa

[Registro](cost1/projection.log) su un processo, 851 s inclusi ricaricamento e associazione. Sulle 318.743 facce dopo il passaggio, 18.930 su 1.274.972 campioni senza proiezione. In 18.911 casi esiste un punto su una curva della faccia assegnata entro la tolleranza del marker. Restano 18 casi sulla faccia 24 e uno sulla 7. La faccia 17 da sola impiega 107,10 s per 66.483 triangoli e ha 10.095 campioni mancanti, tutti vicino al bordo. Le 94.995 chiamate specifiche costano 87,11 s. 25.901 sono ripetizioni, 32,44 s con risultati uguali. Le 18.339 con ValueOfUV richiedono 25,45 s inclusivi, in parte sovrapposti. I 70.539 insuccessi durante la costruzione 689406 riguardano mesh successive diverse.

### Verifica delle sorgenti prima della correzione della distanza

CADSamples e BoundaryParameterState::EntityFaceError sondano i tre punti medi e il baricentro. Entrambi possono restituire infinito se la proiezione di superficie esce dal dominio. Il certificatore considera anche le curve del bordo. L'uso di una curva globale qui sarebbe ambiguo fra corpi diversi. Si usa solo un punto effettivo su una curva finita della faccia assegnata entro il minore tra raggio di ricerca e limite corrente. L'unico risultato è un limite superiore alla distanza puntuale. Restano invariati proiezioni riuscite, associazioni, orientazione, piazzamento, budget, piano di simmetria, verifica continua e percorso NativeMapped. Nessuna contraddizione sulle soglie.

Verificare il caso esterno al trimming, i rifiuti su domini estranei, il limite di lavoro e la riproduzione di 689413 con le tolleranze di produzione. Controllare le conseguenze per costruzione e collassi su HLPW5 e la regressione M6 prima di accettare una nuova mesh.

### Controllo della misura al bordo

La build trim1 ha usato i [cinque file verificati](trim1/pins.sha256) e lo [STEP reale](trim1/runtime.sha256). [Prova seriale](trim1/pairs.log) con [CADTrimOrientation],[CAD9IGES],[CAD-9],[CAD-5],[CAD-6],[CAD-7D], 16 casi, 1.122 asserzioni superate in 19,83 s. Il punto oltre la curva ammette una distanza finita alla faccia. Restano negativi i controlli sulla normale esterna, sulla faccia estranea, su identificativi invalidi e sulla soglia insufficiente. L'esaurimento del lavoro interrompe la ricerca.

Il confronto privato cost2 sul file di 689406 abilita la tabella completa dei marker di prefix1/run.cfg e confronta ogni distanza di bordo con una seconda scansione delle curve incidenti senza filtro spaziale. I risultati attesi provengono da 689413. Accettazione dell'intera mesh ancora aperta.

### Stato dopo la preparazione con scambio di proprietà

Il controllo successivo mantiene i sei rank, il tetto di 19.073 MiB, i 5.400 s per evento e la configurazione di prefix1. Passare `--prebl` alla compilazione privata e allo script SGE. La copia del solutore conserva la stessa sequenza di RunLocalCore. Controlla la scadenza e la somma dei massimi RSS dei rank dopo ogni passaggio, al salvataggio della base e al certificato. Il limite esterno di 5.340 s sull'intero avvio resta quello della prova breve. Il controllo si arresta intenzionalmente dopo PREBL_HAUSDORFF_CERT. Un arresto anticipato è da diagnosticare.

Registrare initial.native_ref, input.bin e le due basi prima e dopo lo scambio CAD. L'autorità completa è disponibile al ritorno di RunLocalCore. Le copie intermedie a metà di RunLocalCore mancherebbero degli aggiornamenti della superficie. I percorsi di produzione scrivono prebl.bin e prebl.csv. Verificare la partizione, gli identificativi, la positività e i tensori con `check_prefix.py --prebl`. Ai due lati dello scambio devono coincidere geometria, metrica, connettività e parametri. Confrontare anche il primo passaggio con 689406 e mantenere distinti il verdetto del certificato e la riuscita della raccolta.

### Esito a superficie fissa, 689428

L'eseguibile privato corrisponde a 6bd2a6e8b9 con la sola misura e il confronto contro la scansione senza filtro. [Risultato](cost2/projection.log) con [input verificati](cost2/inputs.sha256), 607 s di job su un processo, inclusi compilazione e riaggancio. Tutti i 18.930 risultati del percorso di bordo coincidono con la scansione di tutte le curve incidenti. Con 1.274.972 interrogazioni locali e 94.995 su singola faccia, come in 689413, gli insuccessi passano da 18.930 a 19. Restano 18 punti medi su WingUpper, faccia 24, e uno sulla fusoliera, faccia 7. Sono tutti oltre la distanza ammessa dalle rispettive curve. Nessun aggiornamento dello stato.

Il valore work=0 stampato dall'osservatore riguarda la copia del budget passata al costruttore per valore. Non misura il lavoro interno. Il test di esaurimento si trova nella suite seriale trim1. I tempi delle due prove includono ricaricamento e associazione e, nella seconda, la verifica indipendente. Non si può attribuire la differenza di wall time alla correzione.
