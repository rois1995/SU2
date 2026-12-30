# Due eventi con il CAD originale

## R4, integrazione di 917884d1bd

690043 esegue il solver verificato in 690042 con il file M6 del controllo originale 10°. Il secondo adattamento richiede il campo metrico e tutti i campioni della legge di parete, oltre alla soluzione. Su M6 il VTU fornisce y⁺ e il tensore, con i controlli di 689375 da ripetere sul nuovo stato. Su CRM-HL l'uscita voluta è il restart esteso. Il file di 689406 contiene già le sei componenti e Y_Plus. CFlowOutput::LoadSurfaceData sovrascrive il singolo valore del nodo. PopulateBLWallH0Samples in CSinglezoneDriver usa invece un valore per ogni occorrenza sui marker, e quando necessario ricostruisce la quota da viscosità, densità, normale e velocità del vicino. Occorre salvare la sequenza XYZ,h₀ di ogni proprietario prima della raccolta, inclusi i duplicati. La partizione a sei processi e l'ordine dei campioni entrano nella prova da disco.

Per il primo ciclo completo STEP usare una copia strumentata di CNativeRemesher3D e CNativeLocalBL3D. Si riusano il collegamento e le funzioni del controllo H8. Stessi oggetti CFD, driver e trasferimento, stessi parametri di prefix1 tranne il tetto di memoria del job assegnato da CFDHub. In RunWorkers salvare le quote. Conservare autorità, input composto prima di ciascun passaggio di superficie e basi pre-BL. In ApplyBLTransition, RecombineBLRows e RunLocalBL misurare la forma e le lunghezze a entrambe le estremità del trattamento, contando una volta ogni ID. Gli osservatori non devono decidere sulla costruzione. Confrontare con i totali stampati dal solver. Tenere distinti esecuzione, CAD, H9, qualità, trasferimento, continuità e ripetibilità. Una build di misura non sostituisce la ripetizione del solver finale.

Per il controllo da disco di M6 usare gli ingressi del primo evento, tutti e sei i campi e il tensore del VTU, verificando i limiti di applicazione della legge usata per y⁺. La prova in un processo MPI nuovo controlla provenienza della base, coordinate e valori esatti nel solver, confronto dei quattro file finali e corrispondenza delle misure di riga. I conteggi dopo la ricombinazione riguardano il solo BL. L'esterno richiede la verifica su dati completi con i tensori della transizione.

## ONERA M6 IGES, 690043, qualità finale fallita

[Configurazione](../goal_iges1/run.cfg) con ADAP_GEOM_ANGLE 10°, incidenza 3,06°, Mach 0,8395, Re 11,72 milioni e ADAP_ANGLE 60°. [Solver](../goal_build5/runtime.sha256) senza osservatori aggiunti, sei processi su ag1, un thread ciascuno, 12 GiB richiesti per slot. SU2_CFD ritorna 0. [Il controllore](../goal_iges1/check.time) ritorna 1 sulla qualità BL al termine delle 1.020 iterazioni. I dati dei due eventi consentono di provare il percorso CFD anche se le mesh restano provvisorie. Nessun aggiornamento dei riferimenti di accettazione.

| [Controllo](../goal_iges1/check.log) | Primo | Secondo |
|---|---:|---:|
| Base senza strati, punti e tet | 39.446 e 213.930 | 168.763 e 982.038 |
| Provenienza | mesh iniziale | memoria, P1 su 39.446 punti, 0 ripieghi |
| Tracce nella versione 18 | 698 | 709 |
| Superfici IGES coperte, certificato continuo | 8/8 superato | 8/8 superato |
| Massimo mesh → CAD e campionato CAD → mesh, mm | 0,0965485 e 0,0957762 | 0,087861 e 0,0865983 |
| Tasselli della verifica continua | 33.707 | 33.694 |
| Intervallo h₀ da y⁺, µm | 1,5397–9,1713 | 1,5943–50 |
| Facce H9 valide e rapporto altezza/obiettivo | 15.508 su 15.508, 0,914634–1,079987 | 20.887 su 20.887, 0,914634–1,07998 |
| Colonne, livelli min / p10 / mediana / p90 / max | 7.872, 20 / 29 / 36 / 38 / 39 | 10.563, 15 / 22 / 26 / 36 / 39 |
| Frazione di spessore min / p10 / mediana | 0,614118 / 0,971140 / 1 | 0,324133 / 0,966581 / 1 |
| Arresti validità / collisione | 5 / 3 | 123 / 1 |
| Punti aggiunti fra due livelli | 16.481 | 64.112 |
| Tet BL sostituiti → inseriti | 166.284 → 287.636 | 575.688 → 1.024.032 |
| **Tet BL respinti prima → dopo** | **151.510 → 20.314** | **512.203 → 37.211** |
| Totale BL finale, privi di misura | 1.760.538, 0 | 2.222.464, 0 |
| Punti e tet finali con il volume esterno | 337.236 e 1.998.249 | 534.062 e 3.222.489 |
| Minimo volume numerico, m³ | 5,92005e−15 | 4,57913e−15 |
| Densità ed energia interna volumetrica minime al restart | 0,55481 e 114.703 | 0,43043 e 87.011 |
| Iterazioni CFD successive | 500 | 500 |

La soglia è 0,1 mm. Il massimo inverso campionato da solo non certifica la copertura. Il [log](../goal_iges1/run.log) riporta i due verdetti continui e zero fallimenti o zone irrisolte. Lo spessore richiesto è 10 mm con g = 1,2. Il minimo realizzato del secondo evento corrisponde a circa 3,24 mm. La prima altezza soddisfa H9 anche lì. Serve una verifica della terminazione e della transizione. Il numero di punti è rispettivamente −32,55% e +6,81% rispetto alla complessità nominale 500.000. La seconda previsione vale 500.490 con α = 0,43323, contributo BL 333.189 ed esterno stimato 167.301. La ricombinazione introduce 64.112 punti oltre la previsione per colonne. La parte esterna e la discretizzazione delle colonne compensano parte dello scarto.

Il primo scarto dal requisito di qualità del controllo è 20.314 contro zero. La ricombinazione può risolvere le diagonali di coppie complete. Restano vincoli già violati sulle sezioni e celle di terminazione. [La ricostruzione distinta per causa](../panels/README.md) riguarda basi diverse e non attribuisce conteggi a questi due eventi. Mancano ancora prova esterna q/J/L, certificazione indipendente di orientamento esatto, contatti e conformità finale, verifica passo per passo della crescita, ripartenza e ripetibilità di questa coppia.

[Trasferimento](../goal_iges1/transfer.csv) senza stati inammissibili. Scarto relativo finale massimo fra massa, tre componenti della quantità di moto ed energia 5,276e−16 e 1,962e−16. I limiti applicati a 4.623 e 6.943 valori di Nu_Tilde portano a 4,321e−16 e 4,481e−11 sul corrispondente integrale. [Storia](../goal_iges1/history.csv) di 20, 500 e 500 passi con log₁₀ RMS della densità a fine blocco −1,95917, −2,92430 e −4,40318. Non si deduce una differenza aerodinamica da questi residui.

[Scheda risorse](../goal_iges1/resources.csv) ricostruibile dalla radice di questa cartella con `python3 -B resources.py ../goal_iges1`. I tempi per processo di sostituzione includono inizializzazione, geometria e trasferimento. Le somme dei massimi residenti ai confini di fase sono cumulative. Il massimo finale da time sui sei processi vale 17.552,04 MiB. [Firme](../goal_iges1/payloads.sha256) verificate su CFDHub, prebl.bin identico al primo native_bl_base. [Ricevuta](../goal_iges1/receipt.list) verificata anche dopo la copia locale dei registri.

## CRM-HL, avvio di 690061

[Configurazione](../goal_crm1/run.cfg) del caso locale a 6° e Re 5,9 milioni. Unica differenza da [689406](../../HLPW5_CAD8/cad9/prefix1/run.cfg) per la memoria complessiva dello studio su cluster, portata a 196.608 MiB. Conservati FGMRES 20, ILU, i criteri per marker e la crescita 1,20 su 4 in, h₀ da 0,0005 a 0,02 in da y⁺. [Osservatore](../goal_crm1/observe.py) sulle copie di due unità di compilazione verificate di 917884d1bd, [binario e vincoli](../goal_crm1/inputs.sha256), [prova del lettore](../goal_crm1/fixture.log). La verifica dei risultati richiede i conteggi finali separati per forma e lunghezza sulle due parti del volume. Il numero di iterazioni configurato è utile per verificare la catena operativa. Non costituisce una prova di convergenza aerodinamica.

### Primo confronto prima della crescita, R5

Il [controllo stretto](first_inputs.py) ha dato [esito negativo](../goal_crm1/input-verified.log) sul secondo file. Al nodo 0 la prima componente del primo tensore passa da 0,32764693234979925 a 0,32764693234979930. [Confronto dei singoli campi](../goal_crm1/compare-inputs.log) tramite [compare_inputs.py](compare_inputs.py). Sono identici i 50.918.481 byte del restart CFD contenente la metrica di flusso, i 72.962.389 byte dell'autorità CAD e tutti i 41.594 vettori XYZ e h₀ nello stesso ordine per proprietario. Restano identici anche ID, coordinate, riferimenti, flag, adiacenze e partizione dei 219.472 punti e 1.224.216 tetraedri del file input-1.bin. Cambiano 407.985 componenti su 196.768 punti, scarto massimo assoluto 1,422e−14, scarto relativo massimo in norma di Frobenius 2,352e−16 al nodo 189140.

L'ingresso salvato segue la riserva per gli strati, la decomposizione spettrale e la ricomposizione dei tensori di RunLocalBL. Queste operazioni sono state compilate con GCC 10 e -march=native sul nodo ag1 per 689905 e sul nodo di login per 690061. Lo scarto è compatibile con l'arrotondamento della ricomposizione. Non identifica da solo una specifica istruzione macchina. Sui sei rank le prime 165, 127, 155, 116, 130 e 94 righe intere dei passaggi coincidono. La [prima differenza](../goal_crm1/sweep-pass1.log) su tutti e sei arriva al primo passaggio di qualità. Ad esempio il numero di spigoli rimossi sul rank 0 è 6.394 contro 6.393. Sono cambiati sia il binario sia parti del calcolo della qualità. Rifiutare il riuso delle successive decisioni, senza alterare la metrica. Il controllo di ripetibilità riguarda due esecuzioni del medesimo binario.

R3. [sweeps.py](sweeps.py) confronta le righe per processo, escludendo il tempo. La prima lettura del log parziale [si fermava ai soli record con refused_near](../goal_crm1/sweep-first.log). Il formato di volume termina a seconds. La versione estesa comprende entrambe le forme. [Prima verifica](../goal_crm1/sweep-rows.log) durante il primo passaggio e [dopo il passaggio](../goal_crm1/sweep-pass1.log) con tutti e sei i processi.

Il [secondo confronto](../goal_crm1/prebl-verified.log) include la base formata su ag1 prima della prima estrusione. La prima passata produce 178.088 triangoli con 69.915 split e 23.423 rimozioni. Nella seconda si contano 484 split e 853 rimozioni. Le 4.386 tracce coincidono nel numero con 689905. La triangolazione ha 177.350 facce e 88.677 punti, di cui 168.653 e 84.547 sulla parete. L'intestazione SU2BLBAS versione 2 conserva sei proprietari, 475.608 punti, 2.651.838 celle e 15.826.120 byte per il riferimento. Erano 475.666, 2.652.241 e 168.649 facce di parete. Sono identici i 41.594 campioni di h₀ e il riferimento iniziale. Il confronto integrale fallisce su entrambi i file di volume. La prova verifica separatamente [incidenze e positività](../publication/README.md) della pubblicazione finale.

### Primo evento, fase di qualità 690061

[Impronte delle diciotto tabelle](../goal_crm1/ledger-1.sha256), acquisite a fase chiusa. La [raccolta](../goal_crm1/observe.py) contabilizza ogni cella del BL prima della riconnessione, le rimosse e le inserite. Il valore finale è il primo meno le rimosse più le inserite. Le colonne di [ciascun processo](../goal_crm1/layers-1-0.csv) sono livello e tre sestuple con numero di tetraedri, fallimenti di q, J, lunghezza, unione di forma, unione di tutti e tre. La colonna L conta celle con almeno un lato lungo. Ciascun lato può appartenere a più celle. L'intersezione si ricava per inclusione ed esclusione. Nessun dato di 690032 viene abbinato per identificatore.

| Livello | Tetraedri prima | Con L alta | Fuori forma | Fuori almeno una soglia | Tetraedri dopo | Con L alta | Fuori forma | Fuori almeno una soglia |
|---|---:|---:|---:|---:|---:|---:|---:|---:|
| 1 | 505.974 | 75.472 | 8.998 | 84.436 | 576.600 | 395 | 8.997 | 9.359 |
| 2–10 | 4.539.139 | 716.596 | 67.128 | 781.452 | 5.174.203 | 8.626 | 67.105 | 73.482 |
| 11–20 | 4.986.615 | 834.948 | 68.052 | 897.677 | 5.708.311 | 48.443 | 68.009 | 111.174 |
| 21–30 | 4.835.488 | 894.010 | 88.196 | 949.206 | 5.526.406 | 174.052 | 88.194 | 229.248 |
| 31–37 | 2.267.556 | 406.914 | 33.283 | 425.619 | 2.556.902 | 123.400 | 33.251 | 142.105 |
| Tutti | 17.134.772 | 2.927.940 | 265.657 | 3.138.390 | 19.542.422 | 354.916 | 265.556 | 565.368 |

[H9 e riepilogo di crescita](../goal_crm1/growth1.log). 168.653 facce verificate, zero escluse, rapporto fra 0,91463414630 e 1,07997971588. h₀ locale da 0,000676103 a 0,00394496 in, entro i limiti impostati. Lo spostamento massimo di 5,40290 in comprende il contributo obliquo presso gli spigoli. Le colonne contano 3.282.500 punti compresi quelli di parete e i 335.279 nuovi della riconnessione, che sostituisce 3.199.602 celle con 5.607.252. Nessuna cella priva di misura nel riepilogo delle righe.

La crescita dà 1 / 31 / 35 / 36 / 37 strati ai quantili 0 / 10 / 50 / 90 / 100%. La frazione realizzata rispetto a T locale va da 0,03628 a 1, con decimo percentile 0,96662. Tra gli arresti si distinguono 83.386 per spessore, 1.040 per validità e 121 per collisione. La copertura con almeno uno strato è completa. La frazione minima segnala che l'estensione delle colonne resta un problema locale.

**Qualità fallita.** La prima differenza rispetto allo zero richiesto è già presente nella prima fila dopo la riconnessione. Su 9.359 respinti, 8.964 falliscono solo la forma, 362 solo la lunghezza, 33 entrambe. In tutto il BL si passa da 231.244 a 231.172 fuori q e da 206.481 a 206.404 fuori J. Il 14,05% in più di tetraedri riduce dell'87,88% il numero di celle con L alta, dello 0,038% quello con forma insufficiente. Restano 299.812 respinti solo per lunghezza, 210.452 solo per forma e 55.104 per entrambe. Gli strati dal 21 in poi contengono 297.452 delle 354.916 celle con L alta. Una suddivisione delle sole diagonali iniziali ha quindi un effetto limitato sui residui.

| Esterno | Celle | q | J | Forma | Lunghezza | Unione |
|---|---:|---:|---:|---:|---:|---:|
| Prima di H8 | 2.651.838 | 71.226 | 60.739 | 82.572 | 672.583 | 679.337 |
| Dopo H8 | 2.880.328 | 36.318 | 34.002 | 37.879 | 119.329 | 123.823 |

Il [primo rifiuto esterno su processo 0](../goal_crm1/outer-after-1-0.csv) è 44133 con q 0,115259 e L 19,9407. L'osservatore tronca alla soglia il lato ammissibile di ciascun estremo, quindi J qui indica solo il superamento del minimo. q minimo 0,000167721, J minimo 0,00000134692 e L massimo 117,679. H8 elimina l'81,77% dei rifiuti esterni e lascia invariato il massimo di lunghezza. La riconnessione interna lascia invariata l'interfaccia. I 689.191 scarti complessivi impediscono di accettare il volume.

### Certificazione continua del primo evento

[Registro CAD e sei processi](../goal_crm1/native1.log). Il verificatore copre 27/27 facce STEP, 168.653 triangoli di parete, 13.219.365 campioni inversi e 865.253 tessere continue. Zero fallimenti, domini irrisolti, eccezioni OCCT, esaurimenti di profondità e proiezioni fallite alla fine. Il massimo mesh verso CAD è 0,04872766 in con percentile 99 di 0,03357921 in. Il massimo campionato inverso è 0,04827672 in con percentile 99 di 0,02765639 in. Usare le tolleranze di ciascun marker. La somma 0,09818947 in del massimo campionato e della freccia massima globale costituisce una maggiorazione grossolana. La prova continua usa i limiti locali validi nel dominio trimmato. Il verdetto positivo riguarda la geometria, senza alcuna deroga alla qualità.

I sei processi riportano lo stesso numero finale di celle, 22.422.750, somma delle 19.542.422 interne e delle 2.880.328 esterne. Il massimo nativo è 3.047,867 s, la somma è 18.286,705 s e il tempo del certificato è 925,701 s incluso. Copertura minima 99,94465% e fixedstorage pari a 4120 per tutti. La somma dei sei picchi cumulati è 54.209.024.000 byte, 51.697,75 MiB. La somma di tracked_bytes è 21.712,34 MiB e copre solo i dati attribuiti dal modello contabile del remesher. R3 della raccolta intermedia, nel filtro del log il campo successivo a NATIVE3D_TIMER_SUMMARY è root. Selezionando esplicitamente root=remesh boundary=final si aggiungono i sei record dei timer, invariate le sette righe di esito.

### Trasferimento e ingresso al secondo evento

[Prima sostituzione](../goal_crm1/transfer1.log) su 3.713.294 punti distinti, contro i 219.472 di ingresso. Il target 4.000.000 è di complessità nominale. Lo scarto del conteggio dei punti è −7,17%. Trasferimento conservativo distribuito a sei processi con 2.994.757 importazioni di elementi donatori e nessuno stato inammissibile. Il massimo scarto su massa, quantità di moto ed energia è 3,963e−16. 48.304 valori turbolenti limitati, variazione di Nu_Tilde pari a 1,490e−15 nel limitatore e 1,304e−15 complessiva. La [cronologia](../goal_crm1/until-cycle1.csv) ha una iterazione successiva al trasferimento. Il logaritmo del residuo di densità è −0,871564. Questo mostra il passaggio da CFD a CFD sulla mesh rigenerata. La misura non dimostra convergenza di forze e momenti.

[Tempi e consumi](../goal_crm1/cost1.log). Sostituzione in 192,272 s, di cui 126,309 s per il trasferimento, 115,2 s sul supermesh entro questi ultimi. Il massimo per la costruzione geometrica è 61,129 s, la verifica geometrica e distanza di parete richiede 3,261 s e l'inizializzazione solver 1,545 s. I picchi cumulati sommati arrivano a 62.839,2 MiB al ritorno della geometria, 75.345,2 MiB dopo il trasferimento e 75.864,4 MiB al salvataggio della mesh. I massimi sono cumulativi. Il primo conteggio provvisorio con awk riutilizzava una variabile sia come vettore sia come indice scalare. La lettura corretta li distingue e usa Adap_Cycle dall'intestazione. Il file di questo caso ripete Inner_Iter e alcune colonne di residuo.

[File dell'evento](../goal_crm1/start2.log). Stessa impronta per prebl-1.bin e la base emessa dalla procedura. Il restart non compatto ha 29 campi doppi per punto, compresi i sei campi di soluzione, le sei componenti della metrica e Y_Plus. 88.126 campioni di h₀ del driver salvati per il secondo evento su sei processi. [Confronto](../goal_crm1/compare-base2.log) con `python3 -Bu - --second <compare_inputs.py` eseguito nella directory di 690061. La base letta in memoria conserva esattamente intestazione, autorità, coordinate e identificatori sui 475.608 punti, oltre a tutti i campi topologici e la proprietà per ciascuna delle 2.651.838 celle. Cambiano 2.853.317 coefficienti della metrica su tutti i punti, mediana della variazione relativa di Frobenius 0,84441. La normalizzazione impiega 13 passi in 58,046 s e ricava α = 0,227475, contributo BL 3.432.550, esterno pesato 568.278, stima totale arrotondata 4.000.830. Somma dei picchi al salvataggio dell'ingresso al secondo evento 102.523,30 MiB.

### Scala fisica

La [configurazione locale](../goal_crm1/run.cfg) specifica coordinate in pollici, riferimento 275,8 in e area 297.360 in². Il CAD usa la stessa scala. La scritta in metri del solver accompagna i valori numerici di griglia e di riferimento senza conversione. In particolare l'esclusione dalla normalizzazione entro 2,4 unità dipende da 0,6 × T in CSolver.cpp, ossia 60,96 mm nel modello fisico. Il riferimento dimensionale è 7,00532 m e 191,84478 m². I valori numerici di freestream riportati dal solver (ρ = 0,00562409, V = 68,0594 e μ = 1,7893e−5) danno ρ V 275,8 / μ ≈ 5.899.993, coerente con Re imposto entro le cifre stampate. La densità e la pressione stampate dipendono da questa convenzione di scala. Non usarle come dati dimensionali del workshop. La prima altezza locale del primo evento equivale a 17,17–100,20 µm. Il massimo diretto e il massimo inverso campionato valgono rispettivamente 1,2377 e 1,2262 mm, distinti dall'incertezza STEP di 5 µm e dalla risoluzione di parete.

### Prova prevista da disco

Riunire i [file della prova](crm-disk) e [replay_m6.py](../../HLPW5_CAD8/replay_m6.py) nella directory completa. Verificare disk.sha256. [isolate.sh](crm-disk/isolate.sh) conserva solo il secondo elemento delle quattro liste di pianificazione a valori costanti, attiva RESTART_SOL e verifica il trasferimento nella directory isolata. La [copia del driver](crm-disk/restore.py) riprende dalla fine del primo blocco dopo l'adattamento, reinserendo nelle strutture di SU2 i sei campi del tensore e tutti i campioni registrati. I campi fisici sono letti dal solver stesso. [Il confronto](crm-disk/disk_check.py) richiede uguaglianza di coordinate e soluzione in memoria prima del remeshing, base riaperta dal disco, CAD, H9, tempi e risorse, poi i quattro file del secondo adattamento byte per byte e le colonne fisiche della cronologia. Identità e qualità restano verifiche diverse. Nessuna prova del secondo adattamento finché il primo e il secondo non sono effettivamente disponibili.

### Secondo strato limite di 690061

[Crescita](../goal_crm1/growth2.log) e [firme delle tabelle per processo](../goal_crm1/ledger-2.sha256). H9 risulta superato su tutte le 255.987 facce, zero esclusioni. Il log riporta gli estremi 0,914634 e 1,08 arrotondati a sei cifre. Il campo locale tocca entrambi i limiti impostati 0,0005 e 0,02 in. La base in memoria passa da 168.653 a 255.987 facce. La proiezione P1 ha servito tutti i 475.608 punti, senza sostituzioni. La base salvata ha 606.582 punti e 3.294.311 tetraedri prima della crescita. L'estrusione copre tutte le 128.301 colonne con 1, 23, 31, 36 e 41 strati ai quantili 0, 10, 50, 90 e 100%. Per T locale la frazione realizzata è 0,068009 al minimo, 0,968131 al decimo percentile e 1 alla mediana. Si registrano 126.875 arresti per spessore, 1.322 per validità e 104 per collisione.

| Livello | Celle prima | L prima | q o J prima | Unione prima | Celle dopo | L dopo | q o J dopo | Unione dopo |
|---|---:|---:|---:|---:|---:|---:|---:|---:|
| 1 | 767.967 | 158.850 | 8.431 | 166.959 | 914.760 | 1.624 | 8.409 | 9.747 |
| 2–10 | 6.891.993 | 1.509.872 | 62.387 | 1.564.706 | 8.212.138 | 29.672 | 62.191 | 84.608 |
| 11–20 | 7.545.477 | 1.720.687 | 32.327 | 1.740.844 | 9.028.829 | 82.103 | 32.227 | 102.348 |
| 21–30 | 6.229.737 | 1.424.602 | 19.213 | 1.430.118 | 7.362.769 | 175.476 | 19.106 | 181.053 |
| 31–40 | 1.684.385 | 311.289 | 8.717 | 312.871 | 1.894.667 | 81.536 | 8.668 | 83.125 |
| 41 | 104 | 0 | 1 | 1 | 104 | 0 | 1 | 1 |
| Tutti | 23.119.663 | 5.125.300 | 131.076 | 5.215.499 | 27.413.267 | 370.411 | 130.602 | 460.882 |

**Qualità fallita.** Riconnessi 5.758.452 tetraedri in 10.052.056 con 593.530 punti aggiunti e zero celle senza misura. Gli scarti di lunghezza calano del 92,77% con il 18,57% di celle in più. Fra gli scarti residui 330.280 superano la sola lunghezza, 90.471 la sola forma e 40.131 entrambe. Il primo livello ne presenta rispettivamente 1.338, 8.123 e 286. I tetraedri sopra il livello 20 raccolgono 257.012 superamenti di L su 370.411. Nuovi scarti tra le celle inserite includono 56.919 lunghezze e 331 forme. Totali BL dopo la riconnessione per singolo criterio di forma, 119.952 sotto q e 99.692 sotto J. Questi numeri motivano un intervento sulla base dei prismi per q e J e sul raccordo fra sezioni per L.

| Esterno | Celle | q | J | Forma | Lunghezza | Unione |
|---|---:|---:|---:|---:|---:|---:|
| Prima di H8 | 3.294.311 | 31.076 | 27.893 | 36.108 | 647.207 | 652.968 |
| Dopo H8 | 3.740.618 | 23.407 | 21.248 | 24.553 | 89.331 | 93.686 |

Il [primo rifiuto esterno su processo 0](../goal_crm1/outer-after-2-0.csv) è 1285116 con L 2,168084. Il [processo 2](../goal_crm1/outer-after-2-2.csv) riporta i tre estremi peggiori q 0,000195748, J 9,6830 × 10⁻⁷ e L 155,382, invariati rispetto all'ingresso di H8. In totale 554.568 tetraedri respinti su 31.153.885, prima di ogni decisione di pubblicazione.

### Spazio di studio

Dopo la verifica degli esiti e delle dipendenze sono state archiviate sul disco di studio locale le coppie prima e dopo lo scambio di proprietà di 689640 e 689823 e la copia riletta in 689881. Questa coincide byte per byte con result.bin, conservato sul cluster. Ripristinare gli intermedi se occorre verificare per intero i vecchi results.sha256. I percorsi di [retired.sha256](retired.sha256) sono relativi a CAD_3D_GOAL/checkpoints in locale e a cad9 su CFDHub. [Ricevuta](released.log) per 1.336.662.696 byte liberati. Nessun cambiamento ai pre-BL, al job in esecuzione o agli ingressi di ripartenza.

### Seconda certificazione e rifiuto del ciclo STEP

**Il job 690061 è fallito al secondo evento per tempo.** [Log del rifiuto](../goal_crm1/refusal.log), [registri nativi](../goal_crm1/native2.log), [contabilità](../goal_crm1/account.log), [log completo](../goal_crm1/run.log). Il primo controllo che blocca la pubblicazione è RemainingTime dopo la preparazione del ritorno a CFD. Sul processo 0 il tempo misurato alla fine vale 5.828,497120649 s, 428,497120649 s oltre i 5.400 s. Tutti e sei i processi hanno complete=0, final=0. L'indicazione generica del driver sulla qualità segue quel rifiuto. Il controllo separato di q, J e L aveva già dato esito negativo su entrambe le mesh. CFD_RC e SGE valgono 1. Nessuna seconda sostituzione, nessun secondo trasferimento, nessuna terza fase CFD, nessun riferimento da confrontare con l'uscita di un secondo evento isolato.

**Certificazione geometrica superata.** Tutte le 27 facce, 255.987 pannelli, 15.216.144 campioni inversi, 865.537 tessere. Massimi campionati 0,0433295 in verso STEP e 0,0455824 in verso mesh, rispettivamente circa 1,101 e 1,158 mm. Si applicano i limiti di ogni singolo marker. Il massimo inverso più la deflessione di riferimento vale 0,0954952 in. È una stima preliminare globale. La prova continua porta da 254.511 e 6.159.805 a zero i sottodomini irrisolti nelle due direzioni, senza superamenti, proiezioni mancanti o eccezioni.

**R5.** Nella seconda chiamata, 3.932,71 s di preparazione, 4.556,57 s cumulati fino al rinnovo delle associazioni e 1.181,73 s ulteriori per il certificato. Già queste due ultime fasi sommano 5.738,30 s. Il ritorno sul processo 0 costa altri 77,51 s. Sulla prima mesh la corrispondente somma prima del ritorno valeva 2.988,90 s. L'aumento prevalente è in preparazione. Il costo dei [tentativi locali](../goal_crm1/patch2.log) è incluso. Le nove righe del processo 2 riportano 191 tentativi e zero accettazioni, 973,85 s complessivi, dei quali 828,84 s per le proposte senza cambiamento. Le righe di questi contatori sono disponibili solo sui processi 0, 1 e 2. La ricerca globale dei difetti in preparazione vale 615,80 s. Il [confronto appaiato](../bounds/README.md) distingue l'effetto delle proiezioni locali da quello della ricerca inversa. La decisione del solver è corretta in base ai tempi registrati. Nessun errore di cablaggio, nessuna modifica produttiva per questa verifica strumentata, nessuna ripetizione del job fallito.

[Tempi e picchi](../goal_crm1/resources.csv). Totale nativo sommato 34.968,017 s, copertura minima 99,9259%, spazio tracciato 31.208,49 MiB, somma dei picchi al rifiuto 112.609,08 MiB. Dopo MPI_Abort solo il processo 1 ha scritto il picco di uscita. Il valore RSS KiB della shell è parziale. Il massimo di memoria virtuale SGE è 106,843 GB, metrica distinta dai picchi residenti. Il job è durato 9.464 s di orologio. [Unico trasferimento](../goal_crm1/transfer.csv) e [due righe CFD](../goal_crm1/history.csv).

R3. [resources.py](resources.py) in precedenza si fermava prima di scrivere il consumo di un evento incompleto. Ora conserva le sei misure e scrive remesh_incomplete, omette il totale finale se mancano picchi dopo un'interruzione MPI e segnala comunque errore. Ricontrollati byte per byte i due rendiconti di M6 690043. Su 690061 si arresta come previsto dopo avere scritto l'evento 2 incompleto. Il controllo indipendente [check.py](../goal_crm1/check.py) resta invariato, genera le distribuzioni [1](../goal_crm1/distribution-1.csv) e [2](../goal_crm1/distribution-2.csv) prima di rilevare l'uscita non riuscita.

Su CFDHub i dati completi si trovano in cad9/goal_crm1. In questa directory verificare con `sha256sum -c receipt.list -c results.sha256 -c checks.sha256`. Per i file portabili usare `sha256sum -c short.list` in goal_crm1 del checkout. I due CSV di campo di superficie restano fuori da Git. Verificate tutte le undici impronte degli ingressi del secondo evento elencate in start2.log. La [firma](../goal_crm1/results.sha256) della seconda base è c2b9d9b9940ce706eb5448106bdc7d210549df5c07c820328543ec95a0b1102e. Usare questo stato per gli esperimenti di proiezione e la prima uscita per la ripresa del ciclo.
