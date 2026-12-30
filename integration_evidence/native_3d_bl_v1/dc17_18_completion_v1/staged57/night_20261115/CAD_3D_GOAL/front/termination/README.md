# Spigoli fra quote non consecutive

## Decisione da prendere sui dati già disponibili

La [ridistribuzione a topologia fissa](../equilibrium/README.md) non risolve gli eccessi elevati. Per ciascun bordo fuori soglia si considera il massimo di L sulle incidenze BL del secondo conteggio di 690380. Il ruolo è quello di questa incidenza. Due estremi distanti almeno due livelli costituiscono un collegamento fra quote non consecutive.

| Evento | Spigoli BL con L > 4 | Fra quote non consecutive | Di cui sul fronte finale |
|---|---:|---:|---:|
| [M6 E1](../../goal_relax2/goal_iges3-1/quality-2/edges.csv) | 388 | 303 | 150 |
| [M6 E2](../../goal_relax2/goal_iges3-2/quality-2/edges.csv) | 155 | 106 | 70 |
| [CRM-HL E1](../../goal_relax2/goal_crm3-1/quality-2/edges.csv) | 9.682 | 7.204 | 2.373 |
| [CRM-HL E2](../../goal_relax2/goal_crm3-2/quality-2/edges.csv) | 8.887 | 7.770 | 2.732 |

[Verifica sugli stessi tetraedri](bridges.py). Identificare la colonna dell'estremo più basso soltanto quando coincidono un unico identificatore del fronte primario e la quota effettiva. Distinguere le terminazioni nominali, anche con h₀ variabile, da quelle causate da collisioni, inversioni nello strato o ingombro del volume esterno. Contare le componenti connesse per vertice. Usare l'incidenza con massima lunghezza sulla base dati dello stesso evento. La posizione fisica è misurata nella configurazione dopo il moto.

Se l'eccesso è prevalentemente associato alla normale fine della progressione, prolungare colonne per superare ostacoli del volume non può risolverlo. Occorre modificare la discretizzazione delle superfici di raccordo fra incrementi di taglia diversa. Il numero minimo di tagli per rientrare in 1,8 su un segmento rettilineo in campo metrico invariato è il soffitto di L/1,8 meno uno. Si somma questo limite inferiore sugli spigoli distinti, assumendo che ciascuno debba essere mantenuto come catena collineare. Non è un limite per una nuova triangolazione libera di eliminare le diagonali.
