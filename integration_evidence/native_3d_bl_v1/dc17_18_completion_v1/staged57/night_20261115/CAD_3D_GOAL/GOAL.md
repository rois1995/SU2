# Goal operativo CAD 3D di SU2

## Ordini in vigore sul ramo codex/native-3d-bl

Riprendere leggendo in ordine [l'obiettivo originale](CAD_3D_GOAL_PROMPT.md), [l'integrazione su memoria e qualità](ORDER_20261229.md) e [l'integrazione su estrusione e valutazione ingegneristica](ORDER_20261230.md). Le [tre firme](orders.sha256) identificano i testi integrali. Ogni aggiornamento prevale sulle indicazioni precedenti in caso di conflitto. Rileggere anche AGENTS.md, [avanzamento](../progress.md), [prove](README.md) e [tempi](../../../../../../Handbook/ADAPTATION_TIMINGS.md) dopo ogni compattazione. Conservare il testo originale del 28 dicembre e il suo hash. Il Goal del pannello resta attivo. L'interfaccia consente di aggiornare solo lo stato. Questa pagina registra l'obiettivo aggiornato per la prosecuzione.

## Risultato da dimostrare

Realizzare e validare il remeshing CAD 3D sul caso originale ONERA M6 IGES con criterio geometrico 10° e su CRM-HL HLPW5 STEP interno a 6° e Re 5,9 milioni. Per ciascuno servono due adattamenti con trasferimento conservativo, soluzione fisicamente ammissibile, prosecuzione CFD e ripartenza indipendente del secondo evento dagli stessi dati, oltre alla ripetibilità. Verificare sistematicamente NativeMapped e le regressioni del motore condiviso. Mantenere i confronti pre-BL diretto e progressivo e l'indipendenza dalla provenienza di h₀. Nessuno sviluppo 2D o campagna generale di ottimizzazione.

## Costruzione

Rigenerare l'intero strato limite a ogni evento. Conservare la base volumetrica senza BL in `.native_bl_base`, il riferimento persistente, i dati per ricostruire il target aggiornato e la coppia mesh e soluzione donatrici. La genealogia delle linee di griglia serve solo durante la singola costruzione.

La sezione attiva ha connettività, numero di vertici e proprietari propri. Prevedere espansione, compressione, ingombro, variazione degli spessori e lunghezze tangenziali e diagonali in base a metrica, normali, diedri, curvatura e distanze. Conservare l'estrusione ordinaria nelle regioni regolari. A ogni avanzamento rendere possibili la nascita di linee di griglia alla quota corrente con legge locale già avanzata, split, ridistribuzione, riconnessione, terminazione e fusione dove ammissibili. Raccordare le sezioni con tetraedri conformi e positivi e il fronte finale con il volume esterno anche quando cambia la triangolazione. Gestire in modo coordinato protezione, terminazioni, identificatori e sincronizzazione MPI. Nessuna selezione per geometria specifica, marker particolare, coordinata, caso o regime CFD.

## Verdetti separati

| Gruppo | Obbligo |
|---|---|
| A, integrità | Positività esatta, conformità, assenza di intersezioni e contatti illegittimi, corpi separati, feature, CAD bidirezionale e copertura. Prima altezza, progressione, copertura BL. Trasferimento conservativo, soluzione fisica, riproducibilità e restart. Nessuna deroga. |
| B, forma | Calcolare q e J nella metrica anisotropa prescritta. Misurare gravità, localizzazione, estensione e possibile effetto sul solver. Distinguere le celle degeneri dagli scarti marginali. |
| C, taglia | Separare gli intervalli di L richiesti, diagonali, lati di sezione, normali, terminazioni, raccordo ed esterno. Contare celle, spigoli distinti e regioni connesse con provenienza e denominatori. |

Riportare sempre l'esito originale strict con q ≥ 0,2, J ≥ 0,05, L ≤ 1,8. Uno scarto marginale e isolato di L permette di continuare l'indagine sul ciclo CFD. La sola prosecuzione non dimostra l'accettabilità della mesh. Confrontare quantitativamente qualsiasi criterio alternativo con lo strict e motivare ogni proposta di modifica definitiva con evidenze geometriche e, dove necessario, CFD. Non introdurre modifiche implicite delle soglie. Una singola iterazione prova il collegamento fra fasi. La convergenza aerodinamica richiede evidenze distinte.

## Esecuzione e rendiconto

Sono autorizzati interventi produttivi e architetturali in deroga a R2, CFDHub, commit e push sul ramo di lavoro, pulizia delimitata della cartella di studio. Un solo carico pesante, un core locale con agent-cpu, massimo sei processi pesanti sul cluster nei controlli previsti. Limite di 5.400 s per evento. Il tetto di 19.073 MiB vale sul PC. Su CFDHub richiedere allo scheduler la memoria effettivamente necessaria. Distinguere tempi e memoria di remesher, solver, trasferimento e ausiliari, con somma dei picchi. Un aumento ragionevole del costo dell'estrusione è ammesso. Rispettare i controlli di coda, carico, RAM, spazio e dipendenze. Attendere le esecuzioni attive e riusare i checkpoint firmati. Conservare le prove dei fallimenti. Pubblicare la tabella prima/dopo per caso, distinguendo prove, regressioni ed elementi aperti. Proseguire autonomamente finché gli obblighi siano verificati.
