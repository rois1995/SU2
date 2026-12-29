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
