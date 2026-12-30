# Origine di h₀ e direzioni di estrusione sulla seconda parete STEP

## R4 del 30 dicembre, ae181d4918

Nel [riavvio](../resume/README.md) la base con 255.987 triangoli è identica al file prebl-2.bin del ciclo continuo fino all'ultimo byte. Il primo conteggio diverso riguarda la crescita. In RunWorkers i campioni originali viaggiano nell'ordine dei processi senza eliminare le occorrenze multiple. Il file di base contiene riferimenti, coordinate, geometria parametrica, metrica e partizione. Le derivate OCCT e il piano delle colonne si ricalcolano. Il calcolo elastico successivo dipende dalle coordinate e dagli spostamenti prescritti.

Verificati PromoteCADReference, AttachCADToExistingReference e AssociateReference, ReadBLFreeBase con BoundaryParameterState::Restore, BuildSurfaceState, IndexVertex, i due usi delle derivate in RunLocalBL ed ExtractWallSurfaceFromOwned, la raccolta dei campioni, WallVertexAltitudes, BuildBLWallFrame e gli ingressi di ExtrudeAndStitchBLMultiLayer. Nei [tre atlanti salvati](../resume/bindings.log) tutti i 28.975 riferimenti originali ancora presenti fra i punti che non usano direttamente una faccia hanno la stessa chiave. Nessun punto in questo insieme era direttamente legato a una faccia all'ingresso del secondo evento. Questo esclude una perdita del riferimento diretto in quel gruppo. Non garantisce l'identità delle derivate.

Scopo della prova è decidere se la differenza già si osserva quando si rigenera il piano dal CAD. A parità di base, variando il modo di collegamento, confrontare le normali, le curvature, le direzioni di crescita, le quote e i conteggi analitici di strati prima di ogni spostamento. L'originale riproduce la ripartizione delle associazioni fra sei processi sulla geometria di initial.native_ref. L'esperimento usa poi il ricollegamento seriale della geometria di adattamento come sul disco, prima con il codice originale e poi con la copia accelerata. L'esperimento riparte sempre da una nuova istanza OCCT. Una corrispondenza esclude differenze in questa ricostruzione delle direzioni, ma non dimostra lo stato interno storico della libreria. La crescita completa sul volume rimane distinta.

In ognuna delle tre ricostruzioni controllare l'uguaglianza del piano analitico fra quota nominale prescritta e gli 88.126 campioni portati alla nominale. Usare quindi i campioni originali con e senza il vincolo di altitudine. Verificare anche la distribuzione del campo prima della limitazione per validità del volume. La prova non cambia la modalità METRIC e non usa ADAP_BL_H0_RAMP.

Con i [dati firmati](bases.sha256) nello studio dei job 690030, 690042 e 690061, verificare pin.sha256 e lanciare `bash trial.sh build` su nodevg-a-1, poi anchor.sge su ag1. La [preparazione](prepare.py) ricava il driver da quello della prova 690030. Tutto il calcolo delle colonne usa il binario di libreria di 690042. Confrontare i risultati anche come parole da 64 bit, con le differenze di zero con segno conteggiate a parte da quelle numeriche.

## 690092, confronto riuscito. R5 di 690085 chiusa con identità del volume fallita

Il 30 dicembre il [job](../goal_anchor1/account.log) ha impiegato 1.021 s SGE, uscita 0. Le tre ricostruzioni registrano 30 valori per punto, in tutto 30.792.240 byte per file, stessa firma SHA256 `1b88a70e057eb9bade96b7279af26afac749813393b160a51978ddb4204b4eae`. I [due confronti](../goal_anchor1/check.log) contano zero vertici diversi anche a livello di bit. I sei processi concordano sul riferimento, impronta 8989041101993739932. Le derivate dirette sono disponibili in 123.710 punti.

| Associazione e proiezioni | Secondi del calcolo fino al piano | Somma dei picchi KiB |
|---|---:|---:|
| [Geometria iniziale distribuita](../goal_anchor1/memory.log) | 158,613 | 11.446.744 |
| [Da disco](../goal_anchor1/disk.log) | 443,818 | 12.183.552 |
| [Da disco con riuso](../goal_anchor1/repeat.log) | 402,217 | 12.142.684 |

In tutti e tre i casi le 14 grandezze del [confronto interno](frames.inc) coincidono esattamente tra h₀ prescritto e campioni equivalenti sui 128.301 vertici. Con il campo variabile originale la media di strati analitici scende da 39,070608 a 29,888505 (−23,50 %), percentili 10, 50 e 90 di 22,479, 31,034 e 35,300. h₀ fra 0,0005 e 0,02 in, mediana 0,0022282 in. Il vincolo sull'altitudine incide su 3.241 quote. T mediano 4 in, decimo percentile 1,59994 in. La previsione precede gli arrotondamenti e gli arresti dell'estrusione. In 690061 e 690085 i percentili realizzati sono 23, 31 e 36. Usare il solo valore nominale per la previsione su questa parete sovrastimerebbe il numero medio di strati continui di circa il 30,72 % rispetto al campo locale.

La prima differenza osservabile nel [riavvio](../resume/README.md) resta la frazione minima di spessore 0,0680091 contro 0,0113298. Le tre ricostruzioni a freddo escludono una differenza sistematica nel ricollegamento esaminato. I dati dei due processi storici non permettono di risalire al primo vertice che ha cambiato moto o arresto. Né l'ordine delle riduzioni MPI né lo stato interno di OCCT possono essere indicati come causa dimostrata. Nessuna modifica produttiva da ritirare. Al prossimo confronto completo conservare anche l'identità delle decisioni per strato prima della comunicazione e dopo la propagazione degli arresti.
