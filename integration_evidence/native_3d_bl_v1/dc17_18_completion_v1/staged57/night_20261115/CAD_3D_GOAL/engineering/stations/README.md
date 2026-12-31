# Interpretazione delle code di forma sulle sezioni

## Domanda fisica e misure fissate sullo stato 690410 E1

Fra 124 celle gravi per q inferiore a 0,05 o J inferiore a 0,0125, 55 appartengono ai pannelli adiacenti 15374 e 15400, vicino alla tip M6. La prima cella su 15374 ha lati di base metrici 0,0644, 0,1438 e 0,1184, altezza metrica di circa 1 e diagonali vicine a 1. I lati di base fisici vanno da circa 0,38 a 0,57 mm, le taglie tangenziali principali da 3,95 a 6,53 mm, la prima altezza locale da 2,12 a 2,18 µm. Esaminare la parte dovuta al rapporto fra discretizzazione tangenziale effettiva e prescritta. Verificare anche la distorsione residua dopo la normalizzazione delle scale. Un calcolo geometrico da solo non dà una stima dell'errore del solver.

Riferimento invariato sulle celle finali, dopo vincolo e ridistribuzione. Per ogni tetraedro ordinario di sezione con tre colonne distinte, di cui una ripetuta su due quote successive, proiettare sul piano tangente del pannello alla quota considerata. Usare il punto medio dei due nodi della colonna ripetuta per il solo calcolo della scala. Conservare il triangolo tangenziale e dividere entrambe le sue coordinate per la stessa media quadratica delle tre lunghezze fisiche proiettate. Non ortogonalizzare il triangolo. Dividere tutte le distanze normali per il passo locale prescritto sulla colonna ripetuta. Questa misura supplementare conserva le altezze relative errate, il collasso, gli angoli del triangolo tangenziale e lo sfalsamento fra nodi a pari quota. Controllare a parte l'inclinazione fisica della colonna ripetuta e la componente normale del suo incremento rispetto alla richiesta. Per le strisce, le interruzioni, le celle riconnesse e l'esterno l'ipotesi di tre colonne complete non vale.

Verificare il metodo su un prisma con due scale tangenziali uniformi diverse e su una base quasi collineare. Includere tutti i tetraedri gravi della mesh osservata nel denominatore e dichiarare quelli esclusi dal calcolo. Non sostituire i tensori del remesher, i limiti o i verdetti originali.

## Valutazione delle sezioni finali, 690410

| Evento | q < 0,05 o J < 0,0125 | Esterno, di cui sul fronte | Sezione primaria | Altre celle BL | Sezioni primarie complete | q e J entro soglia nelle unità locali | Ancora gravi nelle unità locali |
|---|---:|---:|---:|---:|---:|---:|---:|
| [M6 E1](../../goal_cavity9/m6-1/shape.log) | 124 | 34, di cui 25 | 64 | 12 su terminazioni e 14 su strisce | 63 | 56 | 6 |
| [M6 E2](../../goal_cavity9/m6-2/shape.log) | 32 | 9, di cui 8 | 17 | 6 su riconnessioni | 15 | 13 | 2 |

I 55 tetraedri E1 dei pannelli 15374 e 15400 superano entrambi i criteri nelle unità locali. Minimi q di 0,764 e 0,533, minimi J di 0,504 e 0,294. Passo normale rispetto alla richiesta fra 0,975 e 1,012. Inclinazioni sino a 46,6°. Le piccole scale tangenziali effettive rispetto al target contribuiscono al giudizio strict. L'inclinazione rimane rilevante. Non si può estendere la conclusione a tutto lo strato o dedurne l'effetto sul carico aerodinamico.

Nei [pannelli E1](../../goal_cavity9/m6-1/sections.log) 115 e 116 a quota 26 la legge taglia l'ultimo passo a profondità esaurita. Su 115 l'inclinazione rispetto alla normale costruita con il passo nominale raggiunge 88,28° e il minimo rapporto è 0,0151. La normale della sezione effettiva è diversa. Il coseno con le tre linee va da 0,284 a 0,404 a metà dell'incremento e da 0,913 a 0,969 alla fine. Sul pannello 494 a quota 24 due arresti per validità affiancano una fine prescritta. Coseno minimo di −0,032 alla base, −0,288 a metà e −0,536 alla fine. Su [E2](../../goal_cavity9/m6-2/sections.log) nel ventaglio a quota 22 sul pannello 5330 il minimo è −0,124 a metà e −0,201 alla fine. Su 10263 scende a 0,031 alla fine. I tetraedri positivi non bastano a garantire un avanzamento regolare di tutti gli angoli della sezione. L'anticipazione della rotazione della sezione con gli incrementi effettivi è quindi un obiettivo di costruzione.

La normale di riferimento usata per la qualità deriva dalla sezione a metà passo nominale, traslata con le correzioni delle posizioni. Vedere CNativeLocalBLRows.inc e CNativeLocalBLSections.inc. In sections.log la grandezza area è il modulo del prodotto vettoriale, pari a due volte l'area fisica. In physical.csv axis_ratio usa la direzione prima dell'apertura di eventuali settori. Per la legge sui raggi aperti il controllo resta BL_PROGRESSION con le loro direzioni effettive. La prova analitica in shape.py verifica l'invarianza di scala e il riconoscimento del collasso e dell'errore d'altezza. Nello sviluppo della prova R3 l'importazione di csv mancava nella prima lettura delle sezioni. La prima classificazione privata della cresta includeva il bit di presenza. Le misure pubblicate usano i bit 1 e 2 delle creste e l'importazione corretta.

In sections.log ratio è il coseno fra la normale della sezione e lo spostamento effettivo, cos usa la direzione iniziale della colonna. In physical.csv ratio è invece il passo normale nella direzione del riferimento di qualità diviso per la richiesta.

## 690424, controllo degli strati sulla candidata 3b07ead7e2

Verificare inputs.sha256 nella cartella degli ingressi di ciascun evento. Gli inventari provengono dai manifesti di 690410 e 690424. I file grezzi restano accanto al ciclo su CFDHub. In una cartella di analisi riunire i tre lettori di questa directory, [stars_at_end.py](../../front/termination/roof/stars_at_end.py), regions.py e volume.py da [690424](../../goal_iges6). Eseguire come in measure.sh omettendo il controllo affine già incorporato nel ciclo. Per stars.log chiamare anche stars_at_end.load con il percorso e il numero di evento. Per sweep.log eseguire `python3 -B sweep.py CARTELLA EVENTO sweep.csv`. Il programma include traslazione, rotazione di 180°, inversione tra due estremi positivi e invarianza di scala.

| Misura M6 | E1 | E2 |
|---|---:|---:|
| [Stelle E1](690424-1/stars.log) e [E2](690424-2/stars.log), vertici / celle | 885 / 22.024 | 805 / 22.888 |
| Decisioni strict ricalcolate sulle celle respinte / differenze | 12.489 / 0 | 12.284 / 0 |
| Forma grave, totale / esterno | 133 / 43 | 41 / 14 |
| Applicabile la scala di sezione a tre colonne | 75 | 17 |
| Superano q e J con la scala locale / restano gravi | 69 / 3 | 12 / 3 |
| [Sezioni E1](690424-1/sweep.log) e [E2](690424-2/sweep.log) intere / osservate | 583 / 3.891 | 744 / 3.888 |
| Flusso negativo nominale / effettivo | 1 / 0 | 1 / 4 |
| Riferimento [690410 E1](690410-1/sweep.log) e [E2](690410-2/sweep.log), effettivo / intere | 3 / 546 | 1 / 691 |

La [forma alla tip](690424-1/shape.log) rimane invariata sui due pannelli 15374 e 15400. Tutte le 55 celle gravi passano con la risoluzione tangenziale realizzata. Altri casi richiedono attenzione indipendentemente da questa misura. Su [E2](690424-2/shape.log), ad esempio, il pannello 10280 ha J minimo 0,01239 anche in scala locale. La statistica riguarda il sottoinsieme ordinario. La metrica prescritta e il verdetto strict rimangono invariati.

### Anticipazione della rotazione della sezione

[Sweep](sweep.py) misura il prodotto scalare fra lo spostamento di un vertice e il prodotto vettoriale dei lati del triangolo orientato durante la sua interpolazione lineare fra due quote. A tempo fissato il minimo si trova su un vertice. Per ogni vertice basta confrontare gli estremi e l'eventuale minimo interno della quadratica in funzione del tempo. In tabella si divide il minimo per il modulo del prodotto vettoriale iniziale e la lunghezza dello spostamento di quel vertice. Si escludono le strisce, le mezze sezioni, gli apici interni e le coppie per cui i file non contengono tutti i sei punti richiesti. Le stelle sono campionate in base a forma e collegamenti lunghi, quindi le percentuali non si estendono a tutta la mesh. Questo controllo in doppia precisione valuta il moto di un ipotetico prisma continuo. I tetraedri discreti hanno il loro controllo di positività esatta.

Sulla prima base il moto combinato elimina il minimo negativo del pannello 494 a quota 24. Su [E2](690424-2/sweep.csv) l'avanzamento nominale ricostruito con miter, crescita e troncamento è già negativo sul pannello 107 all'ultima quota. Sugli altri tre intervalli negativi, 556 a quota 20 e 6191 a quote 22 e 23, è positivo. Entrambi i pannelli sono adiacenti a rami nuovi. Le colonne 750 e 5562 si aprono rispettivamente a quote 19 e 22. Il minimo effettivo peggiore è −0,444 alla fine dell'intervallo. Tutti i minimi negativi capitano all'estremo finale in questi dati. Solo due delle 17 celle gravi ordinarie di E2 sono coinvolte. Attraverso le coppie di pannelli si osserva il risultato cumulato di apertura, ridistribuzione e vincolo geometrico. La sola verifica dei tet a fine crescita non descrive tutta la rotazione. Usare questo confronto per valutare la distribuzione degli spostamenti di sezioni adiacenti.

## CRM-HL, entrambi gli eventi pubblicati in 690434

[690447](../../publication/joint/README.md), unione delle incidenze reali di tutti e sei i processi. Le stelle contengono le celle gravi e gli estremi inferiori degli spigoli oltre soglia fra quote non consecutive. Una sezione completa richiede le sei posizioni su due quote successive. La distribuzione del campione non stima la frazione di tutta la mesh.

| Misura | [E1](../../goal_tets4/goal_crm6-1-layers.log) | [E2](../../goal_tets4/goal_crm6-2-layers.log) |
|---|---:|---:|
| Stelle, celle | 21.278, 425.648 | 13.773, 351.622 |
| Rifiuti ricalcolati, esiti differenti | 187.282, 0 | 165.081, 0 |
| Forma grave, di cui esterne | 15.165, 6.178 | 3.199, 643 |
| Gravi su tre colonne ordinarie fra quote consecutive | 7.616 | 1.618 |
| Di queste, forma conforme con scala tangenziale realizzata | 3.222 | 1.277 |
| Ancora gravi alla scala locale | 706 | 71 |
| Sezioni complete sulle osservate | 35.243/77.515 | 14.300/70.546 |
| Minimo negativo nominale / effettivo / su entrambi | 6 / 384 / 3 | 33 / 45 / 16 |
| Tetraedri gravi su sezioni a flusso negativo fra quelli coperti | 153/7.612 | 9/1.618 |

Nessun minimo negativo interno all'intervallo. Il moto simultaneo lineare dei tre vertici può produrre una componente normale locale di segno opposto alla crescita a un estremo. La tetraedrizzazione procede invece per singoli avanzamenti con diagonali assegnate. Tutti i tetraedri pubblicati risultano positivi. Verificare che il miglioramento di forma non concentri moti tangenziali discordi su livelli adiacenti. Le [firme E1](../../goal_tets4/goal_crm6-1-layers.sha256) e [E2](../../goal_tets4/goal_crm6-2-layers.sha256) permettono il confronto delle tabelle riprodotte con layers.sh.
