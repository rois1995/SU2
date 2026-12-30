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
