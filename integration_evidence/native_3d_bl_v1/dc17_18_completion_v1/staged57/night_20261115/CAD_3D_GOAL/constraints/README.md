# M6 a 10°, trattamento della prima fila prima del congelamento

## Verifica delle sorgenti e scelta della prova

La permutazione delle diagonali in 689653 non risolve 1.060 casi già nei primi tre avanzamenti. La modifica di 80 stelle in 689743 aiuta la prima fila ma lascia 70.294 difetti nel totale stimato. Prima di imporre una politica di contrazione sulla parete occorre distinguere una base troppo corta nella metrica da un apice mal posto. L'analisi si esegue su entrambe le triangolazioni complete. Il limite di 80 tentativi di PatchRepair non cambia.

Il calcolo riprende la legge delle colonne e il tensore direzionale di [columns.py](../columns.py), con q, J e lunghezza P1 di [volume.py](../volume.py). I parametri sono in prebl.bin. Il sistema di coordinate della prima fila è quello dei punti medi analitici a metà del passo nominale. L'apice riceve il tensore di uno dei tre vertici, oppure la media nel caso di una stella interna. Il tensore all'interfaccia interessa la prima fila solo se la colonna termina alla prima quota. Rifiutare l'ipotesi sui dati letti se questo accade. L'audit H9 in CNativeLocalBL3D usa il campo di quota locale medio della faccia con rapporto [0,90, 1,10]. La costruzione anticipa una suddivisione a 1,08. Per provare l'impossibilità uso l'intero intervallo H9.

Dato il tensore medio M di una delle quattro scelte, chiamo S la somma delle lunghezze al quadrato degli spigoli di base nella metrica e D la forma quadratica della normale fisica unitaria rispetto a M inversa. All'altezza fisica z l'apice con q massimo è il baricentro spostato di z M⁻¹n / D. La somma quadratica minima dei sei lati è 4 S / 3 + 3 z² / D. Il numeratore di q è proporzionale a z^(2/3). La quota ottima al quadrato è 2 S D / 9, limitata all'intervallo. Il Jacobiano normalizzato ad ogni angolo di base non supera √2 volte il seno dell'angolo nella metrica. Si controllano indipendentemente i tre lati P1 della parete. Un esito negativo su tutte le scelte richiede di cambiare la base o il modello prescritto prima della crescita. Nessun parametro viene modificato qui.

La prova costruisce anche alternative di triangolazione per le basi bloccate. Solo coppie con vincolo di foglio, diagonale libera, vertici invariati, orientamento, compatibilità a quota iniziale e verifica dei due fronti. Il passaggio al volume richiede l'operatore CADWallDisk e FillCADWall con verifica dei contatti, nuovo calcolo della crescita, controlli H9 e CAD completi e tutte le celle. Un guadagno locale che trasferisce il difetto alla sommità non basta. Nessuna decisione del solver legge questi dati. Le misure del modello di riga non sono una certificazione del volume accettato.

HLPW5 è un secondo campo con terminazioni anche alla prima fila. La [legge salvata](../goal_rim1/storage.log) su 689651 fornisce 2.853.401 passi. Il controllo aggiunge ai soli nodi terminali della prima fila il contributo di interfaccia già prescritto prima dell'estrusione. Si usa il vettore limitato dallo spessore per il movimento e h₀ per il tensore e H9. Il fronte HLPW5 è una previsione, quello M6 è il fronte realizzato. La stima del numero di facce integra l'area nella metrica media. La densità per triangoli equilateri a lato 1, a lato compatibile con una diagonale di prisma a passo normale unitario e a lato 1,8 serve per decidere se la sola ridistribuzione di parete può contenere la memoria. Esclude il bordo e le variazioni di curvatura. Non è un minimo certificato, né un obiettivo alternativo di complessità.

## 689817, limiti geometrici a quota fissata

[Contabilità](../goal_bases1/account.log), [ingressi](../goal_bases1/inputs.sha256), [risultati](../goal_bases1/run.log). Un processo, 45 s SGE. I conteggi dopo la proposta misurano il modello geometrico alle stesse quote. Non è stato prodotto un volume rimagliato.

| Parete | Fallimenti della prima fila prima e dopo | Basi impossibili nel modello prima e dopo | Pannelli con spigoli lunghi sul fronte prima e dopo | Scambi indipendenti |
|---|---|---|---|---|
| 689653, 20.902 facce | 1060 → 986 | 117 → 111 | 1935 → 1929 | 71 |
| 689743, 20.742 facce | 927 → 862 | 93 → 88 | 1938 → 1932 | 62 |
| 689651, 168.040 facce | 34.851 → 30.484 | 1936 → 1884 | 28.129 → 27.829 | 2247 |

Per 689743 la previsione su colonne precedenti dava 926 contro le 927 basi bloccate a frame ricalcolato. Su M6 il caso peggiore 153069–153093–153099 rimane invariato con quota 1,74117 µm. Il margine normalizzato massimo calcolato è 0,162. Le basi con zero, uno, due o tre vertici vincolati fra le 117 impossibili sono rispettivamente 92, 6, 19, 0. Su HLPW5 sono 1135, 131, 425, 245. Occorre poter rimuovere o ridistribuire anche i vertici su curva conservando i vertici CAD, gli intervalli e le discontinuità. Non sono sufficienti gli scambi su diagonali libere.

L'area metrica è 4137,71 sulla prima M6 contro 58.314,22 su HLPW5. A lato metrico unitario l'integrale equivarrebbe rispettivamente a 9556 e 134.671 facce. Su HLPW5 la stima sarebbe ancora di 2.274.863 nodi aggiuntivi, prima del costo dei vincoli geometrici. La configurazione è quindi esposta a un problema di memoria anche senza sovraraffinamento di parete. I 21 pannelli HLPW5 con terminazione alla prima fila sono stati valutati con il contributo di transizione prescritto. Il piano di 2.853.401 passi coincide con 689651. Non è una misura dei passi realizzati.
