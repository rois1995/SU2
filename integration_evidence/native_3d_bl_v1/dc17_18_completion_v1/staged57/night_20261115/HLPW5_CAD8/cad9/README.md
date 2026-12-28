# CAD 3D · Ricostruzione delle cavità con parete curva

[Autorizzazione](order.md) · [Confronti precedenti](../DECISIONI_3D.md) · [Avanzamento](../../progress.md)

## Obiettivo di questo intervento

HLPW5 TC1 contiene regioni in cui le diagonali di parete vanno sostituite insieme. Sul volume del job 688889 sono state escluse 112 triangolazioni a interfaccia invariata. Le tre regioni delle facce 6 e 7 ammettono una soluzione includendo una o due celle adiacenti. La necessità immediata è scoprire tali sostituzioni senza un elenco di modifiche preparato offline.

Consumo i difetti ancora presenti dopo la riconnessione CAD. Formo componenti per adiacenza su un solo supporto, con contorno semplice, senza attraversare curve protette, interfacce di partizione o spigoli di feature. Provo le triangolazioni del contorno con i vertici esistenti, limitando la ricerca ai triangoli con orientazione CAD e dominio validi e campioni entro la tolleranza del marker. Riconnetto le stelle delle diagonali interne, consentendo solo la prima fascia di vicini di faccia. Una faccia da coprire vincola il lato del quarto vertice di un tetraedro. Uso questo vincolo e i segni esatti per cercare un riempimento deterministico. La ricerca ha un tetto di lavoro locale. Se resta incompleta deve rifiutare senza pubblicare.

Conservo la transazione già usata per lo scambio di diagonale, con controllo dell'interfaccia orientata, validità, rapporto volumetrico, contatto, parametri geometrici e annullamento. Mantengo tutte le coordinate, il contorno, le facce fisiche esterne, i sensori e gli identificativi dei punti. Nessuna decisione in base a nome caso, coordinate predefinite, ID reali o numero di processi. La validazione finale della geometria rimane separata dai controlli sui candidati.

## Controllo sorgenti R4 prima delle modifiche

- `CNativeLocalCore3DPass.cpp` chiama `CADPatchWork` solo nello stadio di superficie, prima della rivalutazione locale. `CNativeLocalCore3DSurface.cpp` seleziona i difetti escludendo anche alcuni vicini corti. Partire dai candidati e recuperare l'intera componente locale, rivalutando sulla connettività corrente.
- `CNativeLocalCore3DCADPatch.inc` recupera prima le stelle a un apice poi prova la diagonale alternativa con un solo vertice interno visibile da tutto il guscio. `NoExistingReconn` può quindi lasciare un riempimento valido da trovare. Nessun cambio a tale percorso se funziona.
- `PatchRepair` in `CNativeLocalCore3DPatch.cpp` già gestisce Copy, Relabel, Interface, StageSurfaceCells, Prepare, ExactlyPositive, FreshCellsTouch, Trial e Install. Riutilizzare la transazione per coordinate immutate. `CNativeCavity3D.cpp` richiede un contorno orientato e una palla topologica. Una somma di volumi non prova la separazione. Mantenere i test geometrici e di contatto, compreso quello distribuito al termine del passaggio.
- Contraddizioni e lettura adottata. Il prototipo offline fissa triangoli e tetraedri e usa una ricerca lineare esterna. Il solver deve produrli senza conoscere il risultato e senza nuove dipendenze. Il limite di 128 vale per la sostituzione. Per la ricerca iniziale uso al massimo 64 celle, come MaximumCavityCells. Le prove storiche a rapporto 0,0001 sono superate dalla soglia pre-BL di 0,004 nelle catture attuali. Il solver legge le opzioni correnti. Il valore 0 è un ID di nodo valido, non un indicatore di assenza.
- Ingresso della verifica mirata. Volumi e STEP originali delle tre regioni, percorsi ordinari e selettivi. Esito richiesto per il recupero delle tre regioni sulla copia completa con un proprietario, senza piani suggeriti al solver. Si richiede la riduzione dei difetti e del massimo dopo il secondo passaggio, conservazione di punti e vincoli, nessuna inversione o perdita di conformità. Controlli negativi per frontiera, feature e rifiuto. Rimangono obbligatorie le verifiche di integrazione e i gate completi dopo questo stadio.

## Prova del riempimento con superficie prescritta

[Traccia e hash](fill.txt) e [controllo](fill_check.cpp). Riprodurre nei percorsi dello studio con `bash check.sh` dalla cartella della prova contenente i due include. L'eseguibile usa il predicato di orientazione e `ConformingDisjoint` di SU2. I due elenchi di tetraedri di riferimento sono saltati integralmente. Solo questa prima prova legge le facce rimosse e quelle nuove. Il controllo ricostruisce le stelle delle diagonali interne, prima con i vicini a due facce in comune, poi se occorre con i vicini a una faccia. Tutte le celle devono essere positive e rispettare 0,004, il contorno deve coincidere con orientazione e ogni coppia deve essere conforme e disgiunta.

| Regione | Celle di partenza con i vicini | Celle in uscita | Celle rimaste identiche | Esito |
|---|---:|---:|---:|---|
| 142130 | 16 | 27 | 0 | superato |
| 210093 | 29 | 48 | 11 | superato al secondo insieme |
| 306766 | 30 | 46 | 7 | superato |

La prima compilazione del controllo mancava dell'include di `MaximumReplacementCells`. Aggiunto `CNativeCavity3D.hpp`. Con tutti i vicini insieme la ricerca esplorativa non trovava il terzo riempimento. Limitare la prima espansione ai vicini con due facce comuni ha ridotto la ricerca, da solo è stato insufficiente. Eliminare ricorsivamente i tetraedri con una faccia interna priva di vicino ha dato i tre risultati indicati a parità di limite. La regione 306766 ha 26 celle nelle stelle e quattro vicini a due facce, rettifica della stima iniziale di 28 e due. Sono controlli di un componente ancora isolato. Restano da verificare la selezione delle facce, l'ammissione completa e i passaggi distribuiti.
