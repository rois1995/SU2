# Effetti locali nelle soluzioni salvate, candidata edd95ec9fd

Usare le quattro mesh del ciclo su sei processi e gli stati firmati degli stessi due eventi. Riunire [i file della prova](pin.sha256) con [i sorgenti verificati](../README.md) e build_h8.py del [solver osservato](../../goal_iges3/build_h8.py). Il controllo indipendente ripete positività esatta, orientazione, facce esposte e contatti illegittimi sui file consegnati. Il [controllo degli stati](state.py) esige che anche Buffet sia finito. I due stati di HLPW5 vanno controllati anche se lo strict ha già dato esito negativo.

[La prima prova sul supporto](nodal.py) tenta di associare i nodi dei tetraedri segnalati ai dati VTK a doppia precisione di M6 per uguaglianza delle coordinate. Verifica che la corrispondenza sia biunivoca sui nodi coinvolti e ripete i volumi. Calcola i quantili e il contributo alla norma dei residui locali di densità, energia e Nu_Tilde, con un secondo confronto diviso per il volume duale baricentrico. I campi Residual provengono da LinSysRes in CFlowCompOutput e CFlowOutput. La normalizzazione è diagnostica, non è un residuo addizionale del solver.

Per CRM-HL i file di soluzione a superficie contengono y+, Cp e attrito. Il confronto usa i vertici della parete del pannello genitore per i soli tetraedri BL. Richiede una biezione dei punti della parete con le righe del file entro la precisione di scrittura. Il valore di Cp riportato è assoluto e quello di Cf è la norma delle tre componenti. Il volume esterno non è osservabile in questi campi.

Per ciascuna classe confrontare i nodi interessati, i vicini diretti esterni al gruppo e i vicini che non appartengono ad alcun elemento respinto. Le classi si sovrappongono a livello nodale. Nella classe mild_diag_only un nodo appartiene soltanto a celle respinte per diagonali marginali fra i rifiuti osservati. La definizione di isolamento per spigolo rimane separata. Il confronto può segnalare concentrazioni locali e dipende dalla posizione nel flusso. Non dimostra causalità né convergenza aerodinamica.

## Forma ottenibile sulla base esistente, 5b59e87830

Nel primo adattamento HLPW5 la forma è insufficiente in 2.174 celle del primo strato e in 2.149 del secondo. Un cambio di diagonale nel raccordo e il moto tangenziale dei vertici successivi non cambiano la base del primo tetraedro sulla parete. Verificare [sui dati salvati](foot.py) quanto del difetto si ripete lungo gli stessi pannelli. La risposta distingue la necessità di una redistribuzione sul CAD prima dell'estrusione da quella di cambiare l'avanzamento delle sezioni.

Per ogni tetraedro respinto con tre vertici sulla parete, recuperare dal pre-BL i tre tensori, l'altezza locale, la normale a metà passo e l'incremento direzionale di ConstrainNormal. Considerare i sette tensori di apice ammessi dai coni attuali, quelli di ciascuna colonna, di ciascun punto medio e del punto interno H9. Verificare q e J originali sulla posizione misurata e riportare lo scarto relativo di ricostruzione. Il calcolo mantiene separato il contributo di rango uno per limitare la cancellazione delle cifre significative. L'analisi non modifica la metrica.

Per ciascuna delle sette metriche medie trasformare le lunghezze e l'altezza. Sia A il doppio dell'area trasformata della base, S la somma dei quadrati dei suoi tre lati, P il massimo prodotto di due lati incidenti, h l'altezza trasformata. La somma dei quadrati dei tre lati verso l'apice è almeno S/3 + 3h², con uguaglianza sulla verticale metrica del baricentro. Segue

- q ≤ 12 (Ah/2)^(2/3) / (4S/3 + 3h²), massimo a h² = 2S/9 oppure all'estremo più vicino della finestra H9 trasformata.
- J ≤ min(1, √2 A/P, √2 A/h²). Ciascun lato verso l'apice misura almeno h. Usare l'altezza minima della finestra.

Se anche il migliore fra i sette minimi normalizzati dei due limiti è inferiore a uno, lo spostamento del solo apice con questi stessi tensori non basta. È una stima numerica ottimista. Un valore pari o superiore a uno non dimostra l'esistenza di una posizione conforme. I controlli comprendono tetraedro regolare, base sottile, limite sull'altezza e coppia di tetraedri con uguale qualità in metrica ma passo normale diverso di cinque ordini di grandezza.

Ripartire le celle secondo l'esito del pannello di origine e del tetraedro di base, distinguendo anche le zone in cui il primo strato ha un difetto fuori dal tetraedro di base. Tenere separati i settori angolari. Verificare che i conteggi restituiscano la popolazione sheet. Le celle associate a un pannello problematico non sono tutte necessariamente causate dalla sua geometria.

Il confronto riprende [il limite di 690079](../../slabs/envelope.py) e il margine di 2·10⁻⁶ usato per separare i casi al confine nella sola stima ottimista. Quella prova parte da un archivio di fasce con le matrici delle celle. Qui l'ingresso è la base del solver con le colonne e i record di rifiuto. Si ricostruiscono le matrici senza formare il prodotto fra le componenti quasi parallele del tensore vincolato. Si riconta il limite per il singolo spigolo r ≥ 0,05488224 con r rapporto fra lato trasformato e altezza minima. Il conteggio sulle giunzioni usa le incidenze della triangolazione fra marker distinti. Non identifica da solo le curve CAD protette. I numeri storici dei pannelli, 30 e 2.100, e i 78 spigoli corti con entrambi gli estremi fissi appartengono alle basi di 690079. Il controllo strict del solver resta invariato.

## Mesh pubblicate e corrispondenza con i campi

[690375](../../goal_tets3/account.log) verifica le mesh salvate da 690286 e 690290, con gli [stessi controlli](../../goal_tets3/controls.log) di inversione, incidenza e contatto. I quattro processi consecutivi di convalida restituiscono 0. Tutti i 59.163.774 tetraedri sono positivi, le facce interne accoppiate sono orientate in senso opposto e i bordi chiusi. Nessun contatto illegittimo nei 305.814.877 confronti delle stelle e della superficie previsti dal controllo. Gli [stati CRM-HL](../../goal_tets3/state.log) hanno coordinate coincidenti e variabili fisiche ammissibili. Per lo specifico significato dei controlli, incluse le coppie esaminate, vedere il [metodo](../README.md).

| File elaborato | Tetraedri positivi | Facce interne | Facce di contorno | Coppie controllate |
|---|---:|---:|---:|---:|
| [M6 E1](../../goal_tets3/goal_iges3-adapted_mesh_adap_00001.log) | 2.013.956 | 4.009.678 | 36.468 | 13.960.512 |
| [M6 E2](../../goal_tets3/goal_iges3-adapted_mesh_adap_00002.log) | 3.234.047 | 6.446.801 | 42.586 | 12.369.966 |
| [CRM-HL E1](../../goal_tets3/goal_crm3-adapted_mesh_adap_00001.log) | 23.103.904 | 46.105.066 | 205.484 | 126.607.373 |
| [CRM-HL E2](../../goal_tets3/goal_crm3-adapted_mesh_adap_00002.log) | 30.811.867 | 61.473.294 | 300.880 | 152.877.026 |

R3. SGE 1 in 690375 per due asserzioni di uguaglianza delle coordinate in [M6 E1](../../goal_tets3/goal_iges3-1-nodal.time) ed [E2](../../goal_tets3/goal_iges3-2-nodal.time). Il registro di qualità è scritto prima di aggiornare le associazioni parametriche del bordo. NativeRemeshRun.inc aggiorna le coordinate con BindNewPoint, verifica l'orientazione delle celle mosse e misura H9 dopo lo spostamento. L'uguaglianza delle coordinate fra registro e pubblicazione fallisce realmente. Lo scarto è confinato a 399 e 838 nodi della simmetria nei due insiemi, al massimo 1,2713·10⁻¹⁰ e 1,7003·10⁻¹¹ m. Interessate 994 e 2.005 celle, variazione relativa massima del volume 1,19·10⁻⁶ e 1,63·10⁻⁵. Nessun cambiamento di segno. Per la prossima candidata serve il conteggio strict anche dopo questo aggiornamento. I conteggi attuali descrivono la fase immediatamente precedente.

[690378](../../goal_bind1/account.log), SGE 0. Ripetuta solo l'associazione ai campi e la misura sulla prima fila. [Corrispondenza](../../goal_bind1/mapping.py) attraverso vicinanza reciproca univoca, appartenenza al contorno e presenza esatta delle quattro incidenze in ciascun file. Per ogni nodo lo spostamento è inferiore a 7,81·10⁻⁸ della distanza dal secondo vicino. Per tutte le 22.048 e 42.428 celle esiste una e una sola corrispondenza sia nella mesh SU2 sia nel VTU. Tutte le coordinate pubblicate sono identiche tra restart, mesh e VTU. [E1](../../goal_bind1/goal_iges3-1-nodal.log) e [E2](../../goal_bind1/goal_iges3-2-nodal.log) riportano separatamente gli spostamenti.

## Quanto si può correggere spostando solo l'apice

La colonna dei pannelli incompatibili conta quelli il cui primo tetraedro sulla parete non può soddisfare entrambi i limiti di forma con la base e le sette alternative di metrica descritte sopra. Gli altri conteggi riguardano le celle sulle stesse colonne, esclusi i settori angolari. Una stessa origine non implica la stessa causa per tutti gli strati.

| Evento | Pannelli incompatibili | Pannelli totali | Difetti q o J associati | Di cui sotto ¼ della soglia | Difetti q o J su pannelli con prima fila interamente conforme |
|---|---:|---:|---:|---:|---:|
| [M6 E1](../../goal_bind1/goal_iges3-1-foot.csv) | 6 | 15.504 | 550 | 200 | 846 |
| [M6 E2](../../goal_bind1/goal_iges3-2-foot.csv) | 11 | 20.675 | 407 | 17 | 398 |
| [CRM-HL E1](../../goal_tets3/goal_crm3-1-foot.csv) | 469 | 166.165 | 46.521 | 10.251 | 20.703 |
| [CRM-HL E2](../../goal_tets3/goal_crm3-2-foot.csv) | 78 | 250.962 | 5.491 | 1.020 | 23.988 |

In E1 di CRM-HL 455 dei 469 pannelli sono sulla fusoliera. Complessivamente i 469 pannelli occupano 405,76 in² e sono associati al 50,58% dei 91.976 difetti di forma BL. Gli spigoli distinti sotto il limite analitico del lato corto sono 47 in E1 e 6 in E2, nessuno sulle giunzioni tra marker. In E2 i difetti associati ai pannelli con prima fila conforme si concentrano dopo lo strato 20, 15.157 su 23.988. Intervenire sulle basi incompatibili prima di estrudere e valutare separatamente il moto degli strati avanzati. Un limite su un tetraedro a base fissa non implica l'impossibilità di una diversa triangolazione.

## Significato dei segnali CFD

Il confronto è locale. In tabella si usa il percentile 99 dei moduli sui nodi coinvolti e sui nodi adiacenti privi di segnalazioni. Per M6 è il residuo lineare di densità diviso per il volume duale baricentrico, per CRM-HL è y+ sui vertici del pannello di origine. I due segnali hanno unità e significato differenti. Le diagonali lievi includono solo i nodi i cui tetraedri segnalati rientrano tutti nella classe near_diagonal. Il conteggio per nodo differisce quindi da quello per spigolo isolato.

| Evento | Nodi con forma sotto ¼ | P99 sui nodi e sui vicini | Nodi con soli eccessi lievi di diagonale | P99 sui nodi e sui vicini |
|---|---:|---:|---:|---:|
| [M6 E1](../../goal_bind1/goal_iges3-1-nodal.csv) | 299 | 53.010 e 42.010 | 249 | 11.050 e 4.404 |
| [M6 E2](../../goal_bind1/goal_iges3-2-nodal.csv) | 181 | 3.202 e 549 | 528 | 141 e 183 |
| [CRM-HL E1](../../goal_tets3/goal_crm3-1-nodal.csv) | 3.524 | 1,698 e 2,290 | 150 | 0,791 e 0,837 |
| [CRM-HL E2](../../goal_tets3/goal_crm3-2-nodal.csv) | 2.247 | 1,275 e 1,215 | 1.363 | 1,124 e 1,183 |

Su M6 E2 il rapporto fra i percentili sui nodi con forma molto scarsa e sui vicini è 5,83 dopo la normalizzazione. Il residuo assoluto sullo stesso insieme è 7,79·10⁻⁷ contro 9,63·10⁻⁷. Il volume della cella influenza quindi il segnale. Su CRM-HL un passo dopo il trasferimento non consente di attribuire a una classe di elementi un effetto sulla portanza. Le differenze sulle diagonali lievi cambiano di segno tra le due prove M6. Nessuna revisione permanente delle soglie è sostenuta da questi confronti.
