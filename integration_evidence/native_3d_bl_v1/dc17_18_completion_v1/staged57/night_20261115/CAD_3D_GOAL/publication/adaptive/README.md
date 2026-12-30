# Effetti locali nelle soluzioni salvate, candidata edd95ec9fd

Usare le quattro mesh del ciclo su sei processi e gli stati firmati degli stessi due eventi. Riunire [i file della prova](pin.sha256) con [i sorgenti verificati](../README.md) e build_h8.py del [solver osservato](../../goal_iges3/build_h8.py). Il controllo indipendente ripete positività esatta, orientazione, facce esposte e contatti illegittimi sui file consegnati. Il [controllo degli stati](state.py) esige che anche Buffet sia finito. I due stati di HLPW5 vanno controllati anche se lo strict ha già dato esito negativo.

[La misura sul supporto](nodal.py) associa i nodi dei tetraedri segnalati ai dati VTK a doppia precisione di M6 per uguaglianza delle coordinate. Verifica che la corrispondenza sia biunivoca sui nodi coinvolti e ripete i volumi. Calcola i quantili e il contributo alla norma dei residui locali di densità, energia e Nu_Tilde, con un secondo confronto diviso per il volume duale baricentrico. I campi Residual provengono da LinSysRes in CFlowCompOutput e CFlowOutput. La normalizzazione è diagnostica, non è un residuo addizionale del solver.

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
