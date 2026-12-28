# CAD 3D · Decisioni per chiudere la prima fase

28 dicembre 2026 · [Obiettivo](order.md) · [Stato dei controlli](STATUS.md) · [Dossier tecnico](README.md) · [Questioni al reviewer](../QUESTIONS_FOR_REVIEWER.md)

**Raccomandazione.** Mantenere la protezione dai ripiegamenti. Per correggere una regione curva serve poter cambiare insieme i triangoli di parete e i tetraedri che li sostengono. Le prove delimitano dove basta riusare gli operatori esistenti, dove occorre includere le celle vicine e dove la geometria di riferimento impedisce di scegliere una triangolazione.

Il binario di produzione esaminato arriva a `8d34cdbcd7`. Le proposte sotto ricadono in R2 di [AGENTS.md](../../../../../../AGENTS.md). Le prove sulle copie non hanno modificato gli operatori di produzione. Nessuna mesh sperimentale è stata usata per il trasferimento o il calcolo CFD.

## HLPW5 TC1 con STEP

### Che cosa cambia sulla stessa porzione di fusoliera

La [prova a due rank](README.md#ownership-on-the-captured-aft-cavity) taglia 2.692 tetraedri attraverso lo spigolo 323–368. Le cifre indicano il residuo alla fine dei due passaggi. Le celle migrate misurano il lavoro di distribuzione. La partizione è riprodotta per la prova, perché il checkpoint pre-BL v1 non registra il proprietario di scrittura.

| Prova | Vincolo e operazione | Celle migrate | Fuori soglia | Massimo in | Decisione |
|---|---|---:|---:|---:|---|
| A | Taglio iniziale, disponibili 36 delle 456 celle selezionate | 0 | 23 | 1,18980 | La frontiera blocca la stella |
| B | Due chiamate a FocusBorders, disponibili 437/456 | 1.676 | 13 | 0,54925 | Resta lo spigolo 261510–1552598 |
| B | Assegnazione degli estremi e di quattro apici, 456/456 | 420 | 12 | 0,54925 | Occorre ancora accedere ai vertici interni condivisi |
| C | Operatori attuali con intera zona e opposti, 582/582 | 528 | 12 | 0,54925 | La sola proprietà non elimina il massimo residuo |
| D | Stesse 582 celle con riconnessione su copia | 528 | 8 | 0,25653 | Migliora, ma supera ancora 0,05 |

Nel [controllo a un proprietario](aftplans/trial/run.log) la regione osservata contiene 228 triangoli, di cui 32 fuori soglia. La coppia di proposte 1067 e 306736 e due passaggi di produzione lasciano entrambi 13 violazioni e un massimo di 0,54925 in. Qui conviene verificare la disponibilità distribuita delle stelle prima di introdurre un altro operatore.

### Quando servono celle oltre la stella

Per ciascuna riga i due rami ripartono dallo stesso volume, con gli stessi vertici e gli stessi limiti. In tutti e tre il primo rifiuto rilevante è `NoExistingReconn`. Nessun tetraedro aggiunto attraversa il contorno fisico congelato. Il conteggio delle celle sostituite include già le celle vicine liberate. Il limite di 128 rimane attivo.

| Regione e spigolo | Soluzioni escluse a guscio fisso | Vicini necessari nella prova | Tet prima → dopo | Minimo rapporto | Fuori soglia prima → dopo | Massimo prima → dopo, in |
|---|---:|---:|---:|---:|---:|---:|
| [6 · 142130](aftplans/vol6p/trial.log) · 591–857 | 16 | 1 | 15 → 25 | 0,023369 | 10 → 0 | 0,597589 → 0,021044 |
| [6 · 210093](aftplans/face6west/vol6p/trial.log) · 551–813 | 16 | 2 | 15 → 27 | 0,006028 | 10 → 0 | 0,658731 → 0,023210 |
| [7 · 306766](aftplans/vol7/trial.log) · 261510–1552598 | 80 | 2 | 30 → 44 | 0,004756 | 14 → 0 | 0,549247 → 0,045501 |

La dimostrazione di impossibilità riguarda **solo** quei contorni, le 112 triangolazioni ammissibili considerate e i vertici disponibili. La [verifica delle prime due famiglie](aftplans/independent/verify.log) e [quella di 210093](aftplans/face6west/verify.log) sommano pesi interi sulle facce orientate. Ogni tetraedro positivo ha somma non negativa, ogni guscio candidato ha somma negativa. Le facce interne si cancellerebbero a coppie. Aggiungere tentativi sul medesimo guscio non può chiuderlo. Sulle tre copie ampliate la correzione tiene anche al passaggio successivo.

## ONERA M6 con IGES

Stesso stato pre-BL di [688973](m6-688973.log), 15.833 triangoli di parete, 214.692 tetraedri, soglia 0,1 mm. Ho usato il modello con bordo d'uscita a spessore finito compatibile con le coordinate della mesh. Quest'analisi non modifica il controllo separato NativeMapped.

| Prova | Prima limitazione | Lavoro osservato | Violazioni M→S / S→M | Massimo M→S, mm |
|---|---|---|---:|---:|
| A | Costruzione distribuita originale | 6 rank | 18 / 208 | 0,485247 |
| B | [Stella completa](m6reader/ms1/result.log), 7 rifiuti di posizionamento, 3 di distanza e 2 di validità | 12 spigoli, un proprietario | 18 / 208 di partenza | 0,485247 |
| C | [Selezione ordinaria](m6stage/selective/result.log) oppure [scansione completa](m6stage/direct/result.log) | 2 oppure 14 riconnessioni, rimangono i 12 spigoli | 18 / 208 oppure 20 / 219 | 0,485247 |
| D | [Due transazioni C++](m6plans/expanded/result.log) su supporto ammissibile | Incluse 3 celle per completare il bordo | 10 / 94 | 0,27609 |
| D su ipotesi geometrica | [Sei regioni](m6free/cert.log), con più supporti ammessi fra i campioni | 33 → 25 tet, 10.725 confronti | 0 / 5 | 0,0996503 |
| D su ipotesi geometrica | [Sette regioni](m6second/m6free/witness/cert.log), compreso il triangolo 7380 | 35 → 27 tet, 11.556 confronti | 0 / 0 | 0,0996503 |

**Due limiti impediscono di accettare M6.** Il file IGES importato ha [30 spigoli senza adiacenze condivise](interfaces-scan.log). La prossimità tra due curve campionate non dimostra che attraversarle rispetti bordo, corpo e continuità. Inoltre la verifica delle sette regioni dà `INCOMPLETE` su 15.832 triangoli e 860.479 celle del CAD. Il [controllo a 325 campioni per triangolo](m6second/m6free/witness/dense/summary.log) non ha rilevato violazioni. Il massimo dista solo 0,00035 mm dalla soglia.

Conservare [7380](m6free/inverse.log) come regressione. Il campionamento diretto ordinario non rilevava il difetto. Cinque campioni inversi, tre punti distinti, lo localizzano sullo stesso triangolo. Il campionamento più fitto in avanti conferma 0,100783 mm. Dei tre scambi possibili, [solo quello sullo spigolo 66257–67937](m6free/local.log) riduce il massimo inverso osservato e rimane sotto soglia in avanti.

## Intervento minimo da sottoporre a revisione

1. **Proprietà e scelta delle celle.** In `FocusBorders`, `RunCADPatches` e `RunCADMultiApexReconnection` verificare prima che lo stesso proprietario disponga di tutta la stella, compresi gli opposti necessari. Misurare le celle migrate e lo squilibrio. Trattare i bordi MPI incompleti come proposte da rimandare. I numeri non giustificano altri passaggi globali alla cieca.
2. **Ricostruzione simultanea.** Nei casi dimostrati estendere solo attraverso le facce interne che impediscono la riconnessione. Valutare sulla copia di `PatchRepair` l'intero contorno prescritto, segno esatto, contatti locali e remoti, associazioni e ritorno allo stato iniziale in caso di rifiuto. La ricerca combinatoria offline prova l'esistenza di soluzioni. Prima dell'integrazione serve una regola deterministica per generarle entro i limiti di lavoro e memoria. Nessuna di queste prove richiede un nuovo vertice volumetrico.
3. **Supporto CAD.** In `CADModel3D`, `StateSurfaceGeometry` e `BoundaryParameterState` distinguere una giunzione regolare validata da una feature fisica. Per M6 scegliere fra una sorgente con topologia cucita verificata e una validazione esplicita delle adiacenze all'importazione. Mantenere la tracciabilità delle curve e del dominio trimmato. La sola distanza dal punto più vicino può mascherare uno scambio di corpo.
4. **Prova continua.** In `CertifyHausdorff` servono limiti superiori su tutto il dominio trimmato in entrambe le direzioni, con gli stessi marker e le stesse unità. Mantenere la distinzione tra violazione dimostrata e copertura incompleta. Provare il caso 7380, il foro nel piano, la porzione mancante e i cambi d'ordine MPI prima di usare la prova per l'ammissione.
5. **Ripartenza e verifiche condivise.** Decidere come rendere equivalente la proprietà delle celle tra memoria e `ReadBLFreeBase`. In v1 i proprietari non sono salvati. Verificare anche la scelta del riferimento piano e il riavvio CFD, che differisce già in seriale. Tenere separati i confronti GQ, G3, saved_current e G5 con i riferimenti storici. Restano falliti.

Le modifiche di produzione vanno riesaminate sui due casi completi fino al confronto del secondo evento isolato, inclusi qualità, strato limite, H9, trasferimento e prosecuzione del flusso. Il 2D di scenario e la campagna prestazionale seguono l'accettazione 3D.
