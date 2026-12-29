# M6, vincoli sui due lati della transizione

[689559](goal_plan1/account.log), prova privata su sei proprietari. [Esecuzione](plan.sge), [ingressi](goal_plan1/inputs.sha256), [programma](goal_plan1/program.sha256) e [firme delle verifiche](goal_plan1/checks.sha256). Ripresa della fascia del primo evento IGES a 0° di 689410, con le quote effettive di 689547. Non si applica la candidata della bisezione. La fascia include le celle esterne con i loro vertici e le celle protette. Per il confronto si mantengono le coordinate, il campo base composto, le quote e la partizione. Le prove storiche sulle sole suddivisioni sono in [README](README.md).

## Prima della transizione esterna

[plan_front.py](plan_front.py) ricostruisce la corrispondenza dei vertici e delle celle con la base anteriore alla crescita. Nel solo ingresso di prova il tensore tangenziale della base resta invariato. Si aggiunge a M il termine positivo semidefinito max(0, 1/h² − 1/(nᵀM⁻¹n)) nnᵀ. La normale unitaria n è prevista dalla superficie alla distanza richiesta, considerate le direzioni di crescita e le correzioni di spigolo. Non dipende dalla qualità dei tetraedri ottenuti. Il limite h della transizione usa il doppio dell'ultimo passo e il minimo 0,5 mm di H8. La propagazione con gradazione 1,6 porta con sé la direzione della sorgente attiva. Cambiano [12.395 punti su 39.884](goal_plan1/front.log), fra cui 8.140 degli 8.181 del fronte. Questa alternativa alla taglia isotropa riguarda il modello di costruzione. Per l'adozione servono un target definito prima della crescita e la verifica completa della mesh su tale target.

[plan_outer.cpp](plan_outer.cpp) riesegue H8 sui due ingressi privati con le stesse opzioni, un passaggio locale e il limite invariato di 4 volte le celle locali più 1.000. [check_plan.py](check_plan.py) riscontra esattamente i contatori di controllo di 689410. [Misure](goal_plan1/check.log) con q almeno 0,2, J almeno 0,05 e lunghezza al massimo 1,8. Le colonne con difetti si sovrappongono.

| Fascia | Celle | q o J | Lunghezza | Almeno uno | q minimo | J minimo | L massima |
|---|---:|---:|---:|---:|---:|---:|---:|
| Storica prima | 215.411 | 4.946 | 114.411 | 114.549 | 0,02095 | 0,002065 | 33,903 |
| Storica dopo | 544.389 | 10.058 | 178.260 | 178.467 | 0,01146 | 0,000872 | 29,576 |
| Direzionale prima | 215.411 | 3.582 | 31.847 | 32.903 | 0,00409 | 0,000243 | 15,982 |
| Direzionale dopo | 217.613 | 560 | 6.013 | 6.150 | 0,00907 | 0,000347 | 9,743 |

Entrambi i rami superano Orientation e Mesh::Check nella fascia. Restano conformi le 16.128 facce. Su tutti gli 8.181 punti del fronte si verificano le coordinate originarie e i tensori di ingresso di ciascun ramo dopo H8. Mancano la verifica globale dei contatti e la chiusura di qualità. Nella variante falliscono ancora 498 celle per q e 456 per J. Entrambi i minimi peggiorano sulla cella 2319064. La lunghezza peggiore è sulla 326854. La differenza fra i due ingressi è già forte prima di H8. Non si può attribuire la caduta del numero di violazioni al solo miglioramento della connettività.

## Dentro le colonne

[plan_layers.py](plan_layers.py) ricostruisce i 39 livelli usando le posizioni effettive, il passo richiesto e la normale prevista a metà livello. Prima di aggiungere il vincolo di transizione riproduce le 147.949 celle fuori soglia di 689550. L'aggiunta sui punti condivisi è inclusa anche dal lato interno. Si confrontano l'ordine per ID, le diagonali coerenti fra facce contigue e il limite inferiore ottenuto scegliendo indipendentemente fra sei suddivisioni per prisma e due per piramide. Quest'ultimo può violare la conformità laterale. Si contabilizza anche la suddivisione in quattro figli per H9. [Conteggi per livello](goal_plan1/layers.log) e [dettaglio delle facce](goal_plan1/demand.csv).

| Ordine | Invalide | q o J | Lunghezza | Almeno uno | Suddivisioni H9 | Fuori soglia nella prima fila |
|---|---:|---:|---:|---:|---:|---:|
| ID | 0 | 12.089 | 143.068 | 152.572 | 561 | 5.655 |
| Diagonali condivise | 0 | 10.453 | 125.080 | 133.141 | 171 | 4.064 |
| Minimo indipendente | 0 | 9.703 | 121.841 | 129.206 | 0 | 3.472 |

Nessuna colonna ha un passo assiale troppo lungo in questo modello. In 3.570 triangoli uno spigolo trasversale supera il limite almeno una volta, per 3.410 spigoli distinti. Altri conflitti riguardano le due diagonali di uno stesso lato con corde ammissibili, su 1.705 triangoli e 1.011 lati. Il minimo indipendente coinvolge 4.960 facce di parete, fra cui 3.855 con difetti nelle terminazioni. Già nella prima fila vi sono 3.189 celle troppo lunghe anche nel minimo indipendente. La scelta delle diagonali da sola è scartata. Restano da adeguare la superficie prima dell'estrusione, lo spostamento relativo delle colonne e la compatibilità delle terminazioni. Qualità fallita su entrambi i lati. Nessuna modifica produttiva o accettazione.

## Preparazione del caso originale di 689385 a 10°

[Disegno e limiti](design.md). Candidata della previsione a66c157d14, prova separata aacca0c5bf. [Build](build_coordinate.py), [previsione](coordinate.inc), [launcher](coordinate.sge), [verifica indipendente](check_coordinate.py). Il limite di 90 minuti R3 parte dal 29 dicembre alle 01:08 CET.

- [689562](goal_coordinate1/build.log), 32 s. Il generatore prendeva la prima occorrenza della riga del linker citata come stringa da un caricatore precedente. Mancavano le dichiarazioni dei file del certificatore. Corretta la delimitazione scegliendo l'ultima occorrenza e verificata la presenza dei due osservatori nel testo generato. Nessuna esecuzione CFD.
- [689563](goal_coordinate2/first/run.log), 141 s. Errore del lettore al salvataggio, con somma picchi di 4.460.298.240 byte. La configurazione M6 originale omette il limite RSS opzionale che il lettore HLPW5 supponeva valorizzato. Il controllo produttivo considera zero come assenza del limite opzionale. Il lettore ora richiede sempre al massimo 19.073 MiB, oltre a qualsiasi limite configurato più stretto. Il limite di memoria modellata è 16.384 MiB come da configurazione. Il registro delle uscite parziali gestisce anche i file di crescita assenti. I tre [file CFD](goal_coordinate2/first/outputs.sha256) dopo 20 passi coincidono con la [ricevuta originale](../HLPW5_CAD8/cad9/orig10a/receipt.txt). Non si è raggiunta la convergenza. Salvati ingresso composto su 303.359 celle e 38.800 triangoli di parete e riferimento iniziale. I campioni di quota vengono scritti più avanti, perciò l'ingresso parziale da solo non consente di ripartire dallo stesso campo.

## 689564 a 10° con previsione del fronte prima della crescita, fallito

Primo evento privato con 1b282ff08a. [Launcher e controlli](goal_coordinate3/cad3d_joint.o689564), [hash](goal_coordinate3/first/outputs.sha256), [analisi](goal_coordinate3/review.log), [stadi](goal_coordinate3/first/stages.log), [rank](goal_coordinate3/first/ranks.log). Confrontati i tre file CFD con 689385 dopo 20 passi, il riferimento e la base composta con 689563. Identità esatta. La configurazione conserva i 10° nella metrica. Il controllo di distanza usa la tolleranza assoluta. Il solver rifiuta l'evento. Nessun trasferimento. SGE 301 s compresi build e lettura, massimo nativo 104,214 s, somma 625,146 s, somma picchi 5.798.154.240 byte. Tempi annidati pre-BL 69,433 s, estrusione 8,016 s, H8 7,232 s, parametri 10,447 s, certificazione 5,818 s.

Da 19.506 campioni si arriva a 9.677 vertici di parete, di cui 2.768 in posizioni nuove. Sette passaggi di gradazione cambiano 3.768 altezze, rapporto massimo 1,14. Previsione continua 387.013,71 nominale e 327.587,84 con il campo, passi realizzati 321.010, da 10 a 39 per colonna. 4.728 passi limitati. H9 su 19.116 facce da 0,914634 a 1,079989. Il rapporto fra avanzamento normale e passo prescritto arriva a 0,250135 e 1,560825 nel [registro della crescita](goal_coordinate3/first/growth.txt). H9 non dimostra la progressione. Il fronte conserva le 19.116 facce, i punti e i tensori comuni nell'osservazione. Dopo H9 si contano 365.226 punti e 2.136.644 tetraedri.

| Verifica | Prima | Dopo | Esito |
|---|---:|---:|---|
| Esterno oltre q/J o lunghezza | 36.662 / 221.483 | 7.226 / 231.080 | 1.042 di forma, 6.986 lunghi, 802 comuni. 6.211 sul fronte. q minimo 0,013325, J minimo 0,000998, L massimo 9,520 |
| Interno nel modello delle righe, stesso ordine | 44.451 | 50.518 / 1.905.564 | Il termine comune ai due lati peggiora il totale interno di 6.067 |
| Interno con ordine comune e con minimo indipendente per prisma | 42.200 | 40.316 | Almeno 1.106 nella prima fila. Restano 4.509 corde lunghe e 102 quadrilateri con entrambe le diagonali lunghe pur con lati ammissibili |

Il nuovo esperimento cambia insieme metrica d'ingresso, angolo e punti rispetto a 689559. Non si può attribuire la differenza a un solo effetto. Rigettata la proposta come soluzione autonoma. Il difetto interno di forma con l'ordine per ID è 22.011 contro 12.089 in 689559. Mancano controllo della forma tangenziale e coordinamento delle terminazioni, 5.286 su 5.689 facce con difetti anche nella stima indipendente interessano una terminazione.

Diagnosi unica R5, 01:17–01:24 CET. Primo errore del solver, 6 triangoli verso il CAD e 19 campioni inversi oltre 0,1 mm. Stessi massimi di 689386, 0,190546 e 0,152752 mm. 8/8 supporti visitati, 0 proiezioni fallite e 0 eccezioni. 19.090 triangoli e 925.296 celle inverse aperte, 758.127 esaurimenti di profondità. Il certificatore non entra nella prova finale. [Near](near.py) con PYTHONPATH nella cartella HLPW5_CAD8 collega ogni punto medio ai due genitori, ai tetraedri, alle colonne e ai campioni inversi degli stessi triangoli. [Risultati](goal_coordinate3/near.log) e [rifiuti effettivi](goal_coordinate3/first/refused.log).

| Supporto e corda | Area mm² | Diedro ° | Errore mm e percentuale della corda | Eccessi inversi e massimo mm | Minima altezza figlio mm | Minimo L radiale | Strati ai quattro vertici |
|---|---:|---:|---|---|---:|---:|---|
| 0, 8184–142312 | 3,484 | 52,15 | 0,19055 e 3,98% | 4 e 0,15275 | 0,2024 | 0,009434 | 29, 29, 29, 29 |
| 2, 23711–70998 | 2,287 | 75,18 | 0,13150 e 2,21% | 15 e 0,11358 | 0,0666 | 0,007350 | 23, 15, 26, 23 |
| 5, 24152–124925 | 1,055 | 74,65 | 0,10799 e 2,11% | 0 | 0,0833 | 0,008367 | 19, 19, 19, 19 |

Tutti e tre i rifiuti effettivi sono Near, stelle locali con 1, 1 e 2 tetraedri. Le distanze dei figli sono ricostruite dal piede del certificatore. Il log della costruzione identifica anche il blocco metrico su 66979 e 124757. Sul supporto 2 il piede indipendente viola sia 0,07 mm sia 0,01 metrico, l'ordine dei due rifiuti reali non è osservato. SurfaceDistance esclude Near dal successivo recupero. Nessuna autorizzazione a inserire punti irrisolti. La seconda regione ha forte variazione di spessore. La terza da sola sarebbe marginale. I dati non misurano effetti aerodinamici. Nessun codice di produzione da ritirare.

## 689568, normalizzazione iniziale a 10° scartata

Esperimento fbdc60464e, [generatore](build_budget.py), [esecuzione](goal_budget1/cad3d_budget.o689568), [stadi](goal_budget1/first/stages.log), [tempi](goal_budget1/first/ranks.log), [verifica](goal_budget1/review.log). I tre file CFD, l'autorità CAD e il campo di quote coincidono con 689564. [control.bin](goal_budget1/first/outputs.sha256) coincide con il precedente input.bin. Conservato raw.bin prima della riserva. Tutti i 61.330 punti usano l'interpolazione P1. Nessun recupero di prossimità. La bisezione in 13 passi trova alpha 0,286117 e stima 499.861,1 unità sul target di 500.000. La componente BL conta 400.690,1 contro 499.298,1 con la quota nominale a parità di tensore.

Dopo il pre-BL la previsione su 17.737 punti arriva a 527.036,93 passi, se ne realizzano 525.426 con 2.061 arresti di validità e 2 collisioni. H9 superato su 35.237 triangoli, da 0,914634 a 1,079994. 11.505 passi limitati e avanzamento relativo da 0,25013 a 1,74052. La stima di complessità sulla superficie iniziale sottovaluta il costo sul fronte costruito. Le 35.237 facce generano 544.756 punti di strato inclusi i 1.593 interni di H9. Con i 119.180 esterni sono 663.936 punti per 3.906.828 tetraedri, circa il 33% di punti in più del target nominale. L'eccesso riguarda soprattutto gli strati, anche l'esterno supera la previsione di 99.171.

Il solver rifiuta l'evento su 4 triangoli e 15 campioni inversi. Diagnosi unica dalle 01:36 alle 01:40 CET. [Rifiuti](goal_budget1/first/refused.log) e [ricostruzione delle stelle](goal_budget1/near.log). Il supporto 2 mantiene la stessa corda fisica e lo stesso piede nonostante gli ID nuovi. Da soli spiegano i 15 campioni inversi, fino a 0,113583 mm. Partono 22–25 strati. Sul supporto 0 il massimo peggiora a 0,195472 mm su 4224–274366, il 4,54% di una corda di 4,304 mm. Diedro 111,37°, area 1,0245 mm², quattro colonne da 16 strati. I due spigoli radiali ricostruiti hanno lunghezza 0,009018 e 0,007480. Il rifiuto metrico con 274360 è confermato. Nessuna eccezione o proiezione fallita. Copertura aperta su 35.219 triangoli e 995.413 celle inverse.

[Confronto delle corde](goal_budget1/chords.log) con [chords.py](chords.py), usando stars.py di HLPW5_CAD8 e le due cartelle first. Le misure usano le coppie di ID dei triangoli comuni.

| Caso | Base | Mossa senza transizione | Con transizione | Celle esterne fuori soglia prima e dopo H8 | Interne fuori soglia col modello delle righe |
|---|---:|---:|---:|---|---:|
| 689564 | 5 | 112 | 1.441 | 36.662 → 7.226 | 50.518 |
| 689568 | 3.365 | 3.665 | 5.254 | 89.422 → 20.560 | 302.314 |

Fra le 3.365 corde lunghe sulla base, 3.047 darebbero almeno un figlio con altezza inferiore a 0,07 mm già al punto medio piano. Il calcolo piano è un controllo indipendente. [Su rank 1](goal_budget1/first/length.log) la prima scansione finale di lunghezza trova 3.003 candidati, 867 rifiuti Near, 2.096 bloccati, solo 30 tagli. I conteggi dopo H8 includono 18.166 difetti adiacenti al fronte. q minimo 0,011447, J minimo 0,000616 e L massimo 9,611729. La transizione aggiunge 7.985 difetti interni a parità di punti. Anche ottimizzando ogni prisma separatamente ne restano almeno 286.868. Fallimento dell'ipotesi, nessuna modifica produttiva da ritirare. Serve correggere la discretizzazione delle strisce sottili e l'accoppiamento fra taglia, distribuzione dei punti e avanzamento.

SGE 533 s, lettura 109,06 s. Massimo nativo 269,565 s, somma 1.616,848 s, picchi complessivi 7.122,38 MiB. Copertura temporale minima 99,862%. Normalizzazione 17,128 s inclusi 13,848 s di bisezione, pre-BL 144,367 s, estrusione 24,617 s, H8 52,771 s, parametri 10,416 s, CAD 12,396 s. Liberati [269.423.648 byte di duplicati verificati](goal_budget1/deduplicated.log) e [27.236.352 di binario](goal_budget1/retired.log). I riferimenti in orig10a e goal_coordinate3 sono ora dipendenze dei collegamenti.

## Posizione del taglio M6 e diagonale alternativa

[Calcolo](near.py) sulle basi salvate [689564](goal_coordinate3/arc.log) e [689568](goal_budget1/arc.log). Per ciascuna delle cinque corde con testimone centrale, stima su 999 ascisse da 0,001 a 0,999. Si interpola la corda con lo spostamento del punto medio verso il piede IGES moltiplicato per 4t(1−t). Il controllo valuta le quattro altezze minime, normali relative ai due genitori, distanza metrica minima dai vertici dell'intera stella, segno dei determinanti e stima quadratica del residuo di corda. È uno studio di fattibilità, con tet in doppia precisione e arco approssimato. Non è un verdetto geometrico.

Nel 689564 nessun punto che rispetta la risoluzione su 8184–142312 lascia positivi tutti i figli. Su 23711–70998 la migliore altezza minima è 0,067002 mm contro 0,07 mm necessari, anche nel 689568 con l'estremo 81444. Su 24152–124925 restano gli intervalli da 0,381 a 0,489 e da 0,506 a 0,596. Su 4224–274366 del 689568 restano da 0,402 a 0,497 e da 0,510 a 0,598. Scartata la strategia di spostare il taglio. Con la diagonale fra i vertici opposti, per tutte e cinque le coppie si stimano altezze di almeno 0,2679 mm e prodotto scalare fra le normali unitarie di almeno 0,9836. Restano da verificare la topologia volumetrica e il comportamento sulla superficie esatta.

## 689573, controllo fisico delle due basi M6 su un processo

[Programma](m6_wall.inc), [lancio](m6_wall.sge), [hash](goal_m6skin1/archive.sha256), [SGE](goal_m6skin1/account.log). Candidato privato 3335e19dc0. Un solo processo con la partizione riunita. Verificati i manifesti delle basi, l'IGES di 689385 e la libreria di 689570. Superati i 14 casi seriali con 1.013 asserzioni. Lo stesso controllo iniziale ritrova i conteggi e i massimi nei due versi. Cambia l'ordine dei triangoli, con 925.297 e 995.417 celle parametriche aperte contro 925.296 e 995.413 in MPI. Non si presume l'identità delle ricerche.

| Base e momento | Tetraedri | Triangoli di parete | Violazioni nei due versi | Massimi campionati in mm | Supporti | Tessere continue |
|---|---:|---:|---:|---:|---:|---:|
| 689564 ingresso | 221.483 | 19.116 | 6 / 19 | 0,190546 / 0,152752 | 8/8 | 0 |
| 689564 ricostruita | 221.499 | 19.126 | 0 / 0 | 0,099275 / 0,099163 | 8/8 | 237.664 |
| 689568 ingresso | 607.381 | 35.237 | 4 / 15 | 0,195472 / 0,113583 | 8/8 | 0 |
| 689568 uscita | — | — | non valutate | — | — | — |

[Primo replay](goal_m6skin1/goal_coordinate3/run.log). 26 riparazioni di cui 25 multiapice, tre dischi, cinque split nella rivalutazione. Le corde 8184–142312 e 23711–70998 sono state riconnesse. La certificazione continua supera la soglia richiesta in entrambi i versi senza zone aperte, proiezioni mancanti o eccezioni. Verificati Mesh::Check, giunzioni, ricostruzione e salvataggio dei parametri. [Checkpoint](goal_m6skin1/goal_coordinate3/results.sha256) in goal_m6skin1/goal_coordinate3/rebuilt.bin. Nessun BL o trasferimento in questa prova.

[Secondo replay](goal_m6skin1/goal_budget1/run.log) FALLITO. Prima differenza, Native local surface overlay exceeds its working-storage ceiling. Diagnosi unica R5 fra le 01:54 e le 01:59. L'ammissione iniziale di 11.993.466.916 byte entra in 16.384 MiB, limite 876.678 celle. BeginQuery aggiunge le riserve di contatto, del chiamante e di LiveBytes nello scope della patch. Quest'ultimo usa la capacità del vettore di celle, che inizia da 607.381 e al primo aumento può raddoppiare a 1.214.762. Il dettaglio della singola allocazione non è nel registro. Il fallimento è della memoria modellata, anche se il picco RSS è di soli 1.159.336 KiB. Non aumentare il limite, non ripetere su un processo questa base già scartata. Nessuna modifica produttiva da ritirare. Conservare il primo risultato indipendente e il [primo errore](goal_m6skin1/goal_budget1/failure.sha256). SGE 220 s, codice 1. [Ritirati](goal_m6skin1/retired.log) 36.546.240 byte dopo verifica.

## 689583, M6 IGES a 10° su sei rank, candidata 751510fc30

[Esito SGE](goal_stage1/account.log) 1. [Il solver](goal_stage1/first/stages.log) respinge la sostituzione per l'arresto richiesto dopo il primo certificato. **Confronto degli ingressi CFD FALLITO** al primo dei tre file prodotti dopo le 20 iterazioni iniziali. Dati di ingresso, sei rank, nodo di esecuzione e configurazione coincidono con 689564. I tre file differiscono prima dell'ingresso nel remesher, primo byte diverso del restart 350 (0x6f contro 0x72), della base 81 (0x82 contro 0xce). Il primo rms[RhoU] è -8,687994343 contro -8,687613881 alla prima iterazione. Il primo campione di altezza è 2,4546338094954388e-6 contro 2,4546338094954456e-6 m. La geometria iniziale persistente è identica.

Causa di confronto R3. La copia isolata ha ricompilato 470 passi, incluse le librerie CFD, con -march=native su un nodo di calcolo. Gli oggetti della build precedente erano stati compilati in un altro ambiente. GCC PoliMi 10.2.0 in entrambi i casi, startup GCC 8.5.0 invece di 4.8.5. SHA256 di libSU2core.a 37f8b786… contro 030b2e92…, di libSU2BLMetric.a d5c52ada… contro 3a12bef3…. [Ripetizione con le librerie CFD originarie](observe_matched.py) e gli oggetti di adattamento candidati, con controllo separato di source.csv. Il [lanciatore](matched.sge) controlla i sei picchi del solver e la loro somma. Il lanciatore precedente leggeva i file di time anche in caso di MPI_Abort, che lascia vuoti quattro file e aggiunge messaggi di errore negli altri. Restano tutti disponibili.

Sul campo ottenuto da questa ricompilazione, H9 verifica 16.298 facce, rapporti 0,914634–1,079927, da 5 a 39 strati, mediana 36. 8.266 colonne e 1.654.124 tetraedri protetti. Entrambi i versi CAD passano, 8/8 supporti, 237.637 tessere. Massimi campionati 0,093332 e 0,093241 mm, zero violazioni, zero incognite residue. Il limite grossolano campione più deflessione 0,118686 mm non basta da solo. Si applica la prova continua senza variare 0,1 mm. Nessuna attribuzione per differenza con 689564, né accettazione di qualità, trasferimento o ripartenza. [Picchi e tempi](goal_stage1/first/ranks.log) e [firme](goal_stage1/first/outputs.sha256) verificate anche sugli stati locali.

## 689585, confronto controllato a 10° e sei proprietari

Candidata 751510fc30, [script di confronto](matched.sge), [oggetti](goal_matched1/objects.sha256), [programma](goal_matched1/program.sha256). [SGE](goal_matched1/account.log) 0 in 305 s dopo il solo arresto previsto del solver. La diagnosi di 689583 è confermata. Ripristinare gli oggetti CFD, mantenendo la libreria di adattamento candidata, ripristina i tre file CFD originali. [Base, autorità e campioni](goal_matched1/first/outputs.sha256) coincidono esattamente con 689564. Differenze rispetto a quella prova privata includono anche il ritorno alla previsione standard del fronte. Non è un confronto a fattore singolo con la previsione sperimentale.

[H9 e certificazione continua superati](goal_matched1/first/stages.log). 16.306 facce a 10°, zero fuori tolleranza nei due versi, 2.238.770 campioni inversi, 8/8 supporti, 237.637 tessere. Massimi campionati 0,093332 e 0,093241 mm. Il limite grossolano di 0,118686 mm resta distinto dal certificato continuo. Si chiudono 16.305 triangoli e 883.132 celle inizialmente incerti. I 19.506 campioni di quota forniscono il campo per 8.270 colonne, 2.169 in posizioni nuove. Tutte le quote e la gradazione sono riprodotte, massimo rapporto di bordo 1,14. Previsione 286.081,66 passi, realizzati 278.975, 3.902 limitati, da 5 a 39 strati, mediana 35. H9 tra 0,914634 e 1,079927. I due lati hanno esattamente lo stesso fronte e gli stessi tensori di interfaccia. Dopo H9 si contano 384.003 punti, 2.205.624 celle, 1.653.302 protette e 552.322 esterne.

[Qualità ancora insufficiente](goal_matched1/review.log). Il primo esempio esterno dopo H8 sul rank 0 è la cella 6.169 con L 1,82603. Su 217.002 tetraedri prima di H8 ne falliscono 114.497, dopo 184.153 su 552.322, di cui 110.624 incidenti al fronte. q minimo 0,005357, J minimo 0,000394, L massima 42,548. Rispetto a 689400 a 0° aumentano sia il conteggio assoluto sia la frazione di celle esterne difettose. Il modello di strato indipendente mostra 150.907 errori prima di aggiungere il termine di transizione, 201.877 includendolo e almeno 172.718 anche con diagonali scelte indipendentemente. [Debito per faccia](goal_matched1/demand.csv). La chiusura produttiva è verificata fino al primo certificato, senza validazione di qualità finale, contatti finali, trasferimento, ripetibilità o secondo evento. Nessun criterio modificato. [Eliminati](goal_matched1/retired.log) i due eseguibili strumentati riproducibili, 54.412.928 byte.

[Condivisione per hash](goal_matched1/shared.log) dei dati di ingresso immutabili e rimozione delle copie dei tre eseguibili storici di test nella build isolata. Liberati altri 206.346.361 byte, verificati nuovamente tutti gli output di entrambi gli stadi.
