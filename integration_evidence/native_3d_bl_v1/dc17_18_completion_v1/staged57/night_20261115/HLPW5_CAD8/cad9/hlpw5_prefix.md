# HLPW5 TC1, primo passaggio dopo le modifiche CAD

## Perché salvare il primo passaggio

Il checkpoint v1 del job 688889 richiede gli ID delle facce originarie della partizione a 20 processi. [Il punto 220760](../README.md) ha già mostrato che l'aggancio alla faccia 42334 su un'altra partizione sbaglia di 1.141,925 pollici. Riconoscere la superficie più vicina per tentativi renderebbe ambiguo il confronto. In più, la dimensione della parete finale e il consumo di memoria su sei processi sono ancora da misurare.

Si riparte dalla mesh TC1, dal file di simmetria e dallo STEP ricevuti. Conservare la configurazione di 688889, con il numero di rank adeguato ai sei consentiti e il limite complessivo di 19.073 MiB attivo. Il target resta quattro milioni. Il processo di misura non avvia il BL e non può scrivere una mesh adattata. La prova copre l'ingresso, il campo composto, le operazioni del primo passaggio e lo scambio di proprietà. I passaggi successivi, compresa la migrazione CAD mirata tra i due cicli di superficie, restano da eseguire.

## Confine dello stato e verifica del sorgente

[Lo strumento privato](hlpw5_prefix.py) compila copie temporanee nella sola cartella di prova e controlla gli hash del sorgente 6f7227ccb6. Prima di pubblicare l'autorità iniziale scrive initial.native_ref tramite WriteReference. Prima di run_pre_bl_surface_adapt salva input.bin con i tensori effettivi dopo scala e vincolo di anisotropia, le coordinate e la proprietà delle celle e il payload del bordo. Scrive after1.bin dopo il primo passaggio. Per ottenere un bordo riutilizzabile chiama InstallLocalSurface con le modifiche scambiate. Questa materializzazione intermedia non fa parte dei tempi ordinari del primo passaggio. Non si possono riprendere i passaggi successivi da questo file fingendo di aver conservato le strutture temporanee della sequenza interna.

Lo script di prova ammette soltanto l'arresto diagnostico esplicito, i due salvataggi riusciti e un primo passaggio per rank. Il codice di uscita del solver deve indicare un rifiuto. Sono richiesti i manifesti dei file. Un risultato sul ritaglio o sul prefisso non convalida la parete completa. Il confronto con la prova storica a venti processi è diagnostico, dato il diverso partizionamento.
