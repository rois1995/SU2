# Ricostruzione delle cavità sul lato esterno della sezione

## R4, 30 dicembre, 54d287c8df

Il primo fronte adattivo firmato di CRM-HL riduce i difetti di forma BL da 120.013 a 92.082. Sul lato esterno le celle con J sotto 0,0125 passano da 11.123 a 30.405. Il passaggio di taglia alterna contrazioni e divisioni. Può ricreare una cattiva distribuzione di raggi durante il raccordo. Il recupero di forma considera una riconnessione per lato o faccia e limita la diagonale nuova alla taglia finale. La rimozione ottima del solo lato in RemoveEdgePlan copre solo un anello di grado da tre a sette. Il controllo completo delle celle spostate su una nuova partizione in [690084](../../outer/README.md) non risolve il limite. Né l'ulteriore divisione dei soli lati lunghi né l'ottimizzazione a connettività fissa sono sufficienti.

Rivisti crescita, Join, ApplyBLTransition, RunPass, LengthWork, QualitySweep, Collapse, Split, RemoveEdgePlan, SwapFacePlan, MovePoint, CapWork, PatchRepair, FocusBorders, Mesh::Prepare, Commit, Check, WriteBack e relativi chiamanti. La base dopo H8 ha già i sensori prescritti. Le facce singole con marker sono fisiche. Le altre sono sezioni o interfacce MPI. Come in 690084, escludere queste sezioni solo dall'incontro fra partizioni. Per la ricostruzione esterna mantenere fermi tutti i vertici della frontiera, con gli stessi identificativi, posizioni, sensori e vincoli. Gli identificativi di cella del test sul volume scorporato devono restare distinti da quelli dello strato adiacente. Nell'integrazione devono provenire dalla sequenza complessiva.

Per ogni tetraedro difettoso esaminare le stelle dei suoi sei lati come una cavità estendibile. Per ogni vertice opposto delle celle adiacenti, una selezione di tetraedri da sostituire produce un cono su ogni faccia del contorno della selezione che non contiene già quel vertice. Il costo di mantenere una cella è il suo difetto di qualità. Il costo di attraversare una faccia è quello del cono proposto. Una piramide rovesciata o degenere impone di includere anche il vicino, se presente. Si ottiene il minimo per quel vertice con un taglio orientato, imponendo di sostituire il seme. Questo permette di superare una sequenza di passi intermedi vietati cambiando la cavità in un'unica operazione. Nessuna nuova soglia finale. Richiedere per ciascuna sostituzione l'orientamento esatto, la medesima frontiera, i controlli fisici del nucleo, minore penalità e assenza di peggioramenti nei conteggi di forma, lunghezza, unione e relativi estremi fuori soglia. Controllare anche la coda grave.

Usare le tre basi completate da 690239 con le posizioni del fronte dopo fusione. Il secondo evento HLPW5 si è fermato al raccordo prima di H8 e non ha prodotto un volume da riconnettere. Il [controllore indipendente](interface.py) ricostruisce le due incidenze della sezione da after.bin e dai tetraedri BL adiacenti dopo la ricombinazione. Verificare su dati firmati, confrontare con i censimenti di tutti i proprietari, distinguere volume, interfaccia e coda severa. Il vincolo alle facce del fronte delimita l'effetto misurabile di questa prova. I lati sopra soglia che vi appartengono richiedono interventi sulla sezione stessa. La ricostruzione dei contorni non certifica da sola l'assenza di contatti non locali.

## Riproduzione

Dalla radice CAD_3D_GOAL usare una nuova cartella di lavoro. La firma è stata riprodotta localmente partendo dai file elencati.

```bash
g=$PWD
mkdir prova
cp front/interface/{interface.py,build.py,report.py,*.inc,*.sh,*.sge} goal_crm1/stars.py volume.py ../HLPW5_CAD8/cad9/build_h8.py prova/
cd prova
bash package.sh "$g"
cmp pin.sha256 "$g/front/interface/pin.sha256"
```

Trasferire la cartella accanto a goal_build6 e goal_fans1. Dopo i controlli di carico, eseguire `nice -n19 bash try.sh build`, poi `qsub outer.sge`. I [controlli](controls.inc) includono una bipiramide, la conservazione di una configurazione senza difetti e due reti con taglio noto. Il [resoconto](report.py) confronta le misure sui due lati della modifica con i conteggi della prova iniziale. Il [driver](closure.inc) opera dopo la generazione del fronte. Questa prova privata isola la capacità dell'operatore a parità di triangolazione della sezione.

## 690271 su sei processi

Esito SGE 0. [Firme](../../goal_outer2/archive.sha256) verificate sul cluster e in locale. Sono stati confrontati i volumi esterni della prima variante di fronte di 690239 prima e dopo il taglio, a sezione già costruita. Le ultime due colonne contano celle, anche quando condividono lo stesso lato. Una forma grave in questa tabella indica q sotto 0,05 oppure J sotto 0,0125.

| Prova | Cavità accettate | Celle esterne | Forma | L oltre 1,8 | Unione strict | Forma grave | L oltre 4 |
|---|---:|---:|---:|---:|---:|---:|---:|
| [M6 E1](../../goal_outer2/goal_iges2-1.audit) | 1.549 | 242.868 → 243.335 | 915 → 443 | 6.929 → 2.867 | 7.173 → 3.031 | 231 → 83 | 105 → 23 |
| [M6 E2](../../goal_outer2/goal_iges2-2.audit) | 2.846 | 1.011.167 → 1.012.434 | 383 → 257 | 13.012 → 4.816 | 13.185 → 4.964 | 43 → 27 | 35 → 11 |
| [HLPW5 E1](../../goal_outer2/goal_crm2-1.audit) | 46.667 | 3.152.154 → 3.156.827 | 74.904 → 30.351 | 162.854 → 82.217 | 173.272 → 88.591 | 30.571 → 9.632 | 31.751 → 11.226 |

Il contorno fisico e la sezione hanno la stessa firma orientata prima e dopo. Gli identificativi delle celle sono univoci e le coppie di incidenze interne hanno verso opposto. La somma dei volumi cambia di meno di 5e−19 in valore relativo. Il numero di punti esterni effettivamente usati cala di 11, 10 e 1.309. Una cavità può assorbire punti strettamente interni. I vertici di frontiera rimangono tutti presenti. Verificare che l'integrazione nel solver usi solo i vertici ancora incidenti. Il trasferimento conservativo richiede il donatore iniziale.

Su CRM-HL 64.475 degli 88.591 rifiuti rimasti riguardano il raccordo. Le sole riconnessioni esterne non possono cambiare la lunghezza di un lato protetto dal fronte. Il risultato permette di introdurre l'operatore a valle della costruzione e giustifica un trattamento congiunto della forma sui due lati prima di congelare la sezione. La qualità strict del volume esterno resta insufficiente su tutti e tre gli eventi. Le verifiche sui contatti non locali e quelle CFD sono ancora aperte. Non sommare questi delta a quelli di 690263, che ha sezioni diverse.
