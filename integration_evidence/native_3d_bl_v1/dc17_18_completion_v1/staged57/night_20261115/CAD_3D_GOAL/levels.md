# HLPW5, costruzione progressiva 689539 scartata

[Metodo](design.md), [ingressi](goal_levels1/inputs.sha256), [programma](goal_levels1/program.sha256), [log di fase](goal_levels1/stages.log), [contabilità](goal_levels1/account.log), [hash del fallimento](goal_levels1/failure.sha256). Il solver e lo script terminano entrambi con codice 1, con la soluzione CFD precedente conservata. Nessun aggiornamento del solver di produzione. La prova privata costruita da 2e62182070 non viene adottata.

Il confronto `cmp` con 689469 ha dato identità di input.bin (1.224.216 tetraedri, partizione inclusa) e initial.native_ref prima della deduplicazione. Il campo di altezze conserva la modalità locale. Le soglie sui marker, la metrica finale, i passaggi disponibili e i limiti di lavoro coincidono. Le seguenti somme usano i file per rank e le 24 tabelle residual del primo gruppo. [Lettore](pass_stats.py) da eseguire con la directory del caso e `--seam-rejection`. Le colonne dei tempi indicano massimi tra i rank. La distanza è inclusa nel passaggio. Possono intervenire contesa e costo di scrittura.

| Passaggio | Fattore | Split per L | Split per distanza | Oltre soglia | Indeterminati | Massimo / soglia | Diedro locale >90° | Distanza s | Passaggio s |
|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|
| 1 | 16 | 5.022 | 5.098 | 20.583 | 2 | 324,99 | 12 | 7,79 | 154,31 |
| 2 | 4 | 1.823 | 9.753 | 31.356 | 16 | 709,09 | 32 | 10,83 | 140,58 |
| 3 | 1 | 17.539 | 44.939 | 8.947 | 17 | 709,09 | 60 | 22,77 | 290,48 |
| 4 | 1 | 309 | 3.025 | 8.839 | 17 | 543,86 | 69 | 13,18 | 188,41 |

Si contano triangoli dopo la misura di costruzione, prima della riparazione delle cavità, con i tre punti medi e il baricentro sul supporto assegnato. Il massimo indica il valore della ricerca locale del core. In particolare i 35,45 in sulla faccia 7 nei passaggi 2 e 3 hanno il rifiuto Walk sullo spigolo 62–224107. Non rappresentano una distanza minima allo STEP dimostrata. I diedri sono i massimi fra vicini disponibili su ciascun rank, limitati ai residui convergenti sul target fisico. I vicini possono cambiare e le righe non seguono una popolazione fissa. Il primo passaggio diretto dava 26.482 split per L e 56.680 per distanza. La dilazione concentra la gran parte delle suddivisioni al ritorno al target, con un aumento dei diedri critici. Al passaggio 4 restano 8.191 righe con motivo Refused. Fra tutte le scelte annotate compaiono 4.946 Walk, 2.038 Near e 1.173 Validity. Il conteggio per motivo di arresto e quello per ultimo rifiuto dello spigolo hanno basi diverse.

## Prima violazione e diagnosi R5

Il quinto e il sesto passaggio impiegano al massimo 15,28 e 41,91 s. L'ultima somma locale è 2.801.031 celle, di cui 31.802 segnate bad_out. Alla pubblicazione della superficie del primo gruppo la verifica della giunzione congelata fallisce. Con 2.860 vertici e 2.862 spigoli di riferimento, 16.256 rifiuti, rimangono zero suddivisioni pubblicate. Il controllo diretto arriva oltre il secondo gruppo con 1.147 suddivisioni pubblicate. Lo zero del fallimento non consente di ricostruire quante fossero in prova.

Lettura unica del 28 dicembre dalle 23.38 alle 23.47 CET. InstallLocalSurface passa la nuova pelle a BuildSurfaceState, che chiama CheckSeam e CheckFrozenSeam prima di installarla. Lo stesso errore copre coordinate o vertici persi, incidenze e intervalli non validi sulla giunzione. Il registro non identifica lo spigolo o l'operatore responsabile. Le copie di compilazione attivano i livelli nei primi due passaggi e tornano al percorso ordinario dal terzo, senza cambiare la verifica. Nessun errore di collegamento riscontrato. Nessuna seconda esecuzione. Mancano la prima superficie pubblicata, il passaggio FocusCADPatches, le distanze finali nei due versi, il BL e gli stadi successivi. Non si può dedurre un guadagno finale di geometria o di tempo.

Durata SGE 1.265 s, massimo parziale del remeshing 898,244 s, somma dei sei picchi riportati 17.791.115.264 byte, 16.966,93 MiB. Il launcher esterno ha un solo picco completo dopo l'aborto MPI. [Registro di pulizia](goal_levels1/retired.log) con 430.499.208 byte fra copie sostituite da link relativi e due binari privati ricostruibili. I contenuti unici e le prove del rifiuto sono conservati. La prova successiva usa la base diretta con le stelle complete e vincola congiuntamente la pelle e il volume.

Il [riepilogo per singolo rank](goal_levels1/passes.csv) copre i sei passaggi. La [lettura](goal_levels1/summary.log) conferma tempo e memoria parziali.
