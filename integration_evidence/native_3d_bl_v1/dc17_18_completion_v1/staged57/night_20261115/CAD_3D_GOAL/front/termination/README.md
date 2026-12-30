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

## Provenienza e risultati sui quattro checkpoint

[Controllo](../../goal_bridge8/reader.log) in serie su CFDHub, dopo la conclusione di 690387. Per riprodurlo copiare check.sh, check.sha256, bridges.py e paired.py in una directory sorella delle prove. Aggiungere regions.py e stars.py da goal_iges3 e foot.py da publication/adaptive. Eseguire `bash check.sh`. Le [firme](check.sha256) identificano i lettori, le due configurazioni e gli inventari. Il primo controllo usa i file della seconda misura di 690380, dopo il moto, il secondo anche quelli di 690387. Tutte le verifiche di firma e coerenza dei conteggi sono passate.

| L > 4 con almeno due livelli di salto | Fine nominale | Collisione | Strato | Volume | Indeterminati | Componenti | Salto max | L max |
|---|---:|---:|---:|---:|---:|---:|---:|---:|
| [M6 E1](../../goal_bridge8/goal_iges3-1/bridge.csv) | 303 | 0 | 0 | 0 | 0 | 64 | 8 | 7,102 |
| [M6 E2](../../goal_bridge8/goal_iges3-2/bridge.csv) | 106 | 0 | 0 | 0 | 0 | 29 | 7 | 5,386 |
| [CRM-HL E1](../../goal_bridge8/goal_crm3-1/bridge.csv) | 5754 | 152 | 78 | 1191 | 29 | 242 | 19 | 51,563 |
| [CRM-HL E2](../../goal_bridge8/goal_crm3-2/bridge.csv) | 6063 | 59 | 858 | 788 | 2 | 469 | 14 | 16,660 |

Su M6 tutte queste connessioni e su CRM-HL il 79,87% e il 78,03% partono da una colonna arrivata al termine ordinario della propria legge. Anche considerando solo queste ultime, su CRM-HL i massimi sono 25,681 e 14,322. I peggiori singoli casi appartengono invece a un ostacolo del volume nel primo evento e allo strato nel secondo. Il primo coinvolge un salto fino a 19 livelli. Un completamento delle colonne arrestate da ostacoli lascia quindi irrisolta gran parte del problema.

Su CRM-HL E1 servirebbero almeno 20.395 tagli conservando le 7.204 catene rettilinee, dei quali 14.986 per arresti ordinari. Il raccordo deve poter cambiare la triangolazione laterale e terminale e le stelle esterne, preservando la progressione fisica. Le [misure sulle due pareti](../wall/README.md) distinguono la perdita di spessore da questa incompatibilità anche in presenza di diversa connettività.
