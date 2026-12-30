# Qualità delle celle effettivamente pubblicate

## Controllo dei sorgenti R4, 4737ebe22a, 30 dicembre 2026

Il [riscontro sulle coordinate](../../publication/adaptive/README.md) individua 399 e 838 punti di simmetria di M6 riallineati dopo la misura dei tetraedri. I quattro confronti di [690380](../equilibrium/README.md) riducono i difetti gravi a topologia fissa. Il primo confronto difforme con la traiettoria del solver è l'impronta delle normali. L'intero confronto deve avvenire nella stessa esecuzione, sulle coordinate dopo il riallineamento e con gli stessi tensori di riga. Restano validi i controlli preliminari della [parete](../wall/README.md), delle [diagonali](../ordering/README.md) e della [ripartenza](../../paired/target/README.md).

Riletti i soli chiamanti di RecombineBLRows, la coppia di prismi, la costruzione delle metriche di riga, AdvanceTriangle nei tre passaggi, la ricostruzione delle falde, la selezione finale di Recover, il ripristino dopo conflitto, le due suddivisioni stellari, le celle marcate H7, la fusione, il raccordo esterno, il controllo dei proprietari, la sostituzione delle coordinate in NativeRemeshRun, H9, CertifyCADSurface e gli osservatori di 690286. La ridistribuzione va eseguita dopo il riallineamento e prima di H9. Tutti i punti su tracce fisiche restano bloccati, inclusi quelli di simmetria, così come la prima riga, le origini dei ventagli e le direzioni non univoche. Lo spostamento comprende le due stelle ai lati del fronte, con verifica esatta di ogni tetraedro e obiettivo separato per gruppo. Una direzione di espansione appartiene alla quota del vertice dopo l'apertura. Non dedurla dalla normale media del triangolo.

| Discrepanza | Lettura adottata |
|---|---|
| Rows distrugge le quattro metriche delle celle ricombinate e la fase H8 rilascia l'estrusione prima della simmetria | Conservare per questo evento i dati delle celle sostitutive e le direzioni delle linee aperte. Usare un unico percorso di visita per raccogliere i candidati, instradare le stelle e verificare il risultato. Non cambiare i tensori del donatore. |
| Le celle protette di pannelli senza avanzamento sono escluse dal contatore di riga | Conservare i pannelli fisici relativi a ciascun cappuccio. Verificare tutte le normali incidenti con h₀ locale, una volta per cella usando gli estremi. Tenere fissi i punti condivisi con questi cappucci. Verificare la cardinalità BL ed esterna dopo tutte le sostituzioni. |
| Il contatore dei punti BL ignora gli apici stellari | Contare solo le suddivisioni riuscite. Separare le stelle della prima riga replicate dalle stelle a proprietà locale sui pannelli senza avanzamento. Conservare il significato di extra_sites per i ventagli. |
| Il controllo della Directory precede il moto | Verificare la coerenza di tutte le copie durante lo scambio delle stelle e applicare una sola posizione distribuita per punto. Il controllo completo sulla mesh pubblicata rimane necessario. |
| Il contatore dei difetti di ricombinazione precede il raccordo | Conservarlo. Misurare separatamente il risultato strict sugli stessi tetraedri prima e dopo il moto e verificarne la riproducibilità da disco. |

Rifiutare i movimenti che peggiorano i minimi di forma sotto soglia, il massimo di lunghezza sopra soglia o i conteggi distinti nei sei gruppi della prova. Mantenere separati esito strict, integrità e confronto CFD. I vincoli di quota non implicano da soli il raggiungimento dello spessore. Verificare esplicitamente le terminazioni. Non dedurre la ripetibilità dalla sola identità della base.

## Confronti previsti sulle stesse coordinate

Il controllo indipendente prima del riallineamento ricostruisce per ogni strato il bilancio di numero, q, J, L e delle due unioni fra celle originali, ritirate e introdotte. Il primo conteggio dopo il riallineamento usa la connettività risultante e fornisce il riferimento per il moto. L'ultimo censimento salva le celle difettose nelle loro coordinate finali. Deve concordare con il totale pubblicato dal remesher, i numeri per strato e il conteggio esterno indipendente. La visita include ogni cella del volume su un solo proprietario. Misurare le quote normali delle colonne e dei ventagli prima del riallineamento e sulle celle effettivamente pubblicate. I file delle colonne descrivono ancora lo stato prima delle fusioni. Per le coordinate dopo il moto usare i tetraedri e la mesh finale.

La prova BLRows del parallelepipedo usa le due sezioni preesistenti di una e due righe. Controllare ancora numero di spigoli divisi, celle inserite e rimosse e qualità dopo la ricombinazione. Verificare anche la positività dopo il moto, le quote del piano e delle due sezioni, il numero di celle e l'identità delle tracce fisiche. Una cella con due facce di parete e tensore unitario prima della composizione verifica la copertura dei cappucci. La prima faccia ha altezza 0,001 e forma conforme nella metrica locale. La seconda ha altezza 1 e viola i requisiti di taglia e forma nella propria metrica. Il totale deve contare una sola cella, bloccata. La prova non rappresenta una mesh con H9 accettabile.

Il generatore su copia separata ha rilevato due occorrenze della suddivisione stellare in CNativeLocalBL3D. Una appartiene al percorso non accoppiato. Entrambe devono dichiarare il numero di apici effettivi nel risultato dell'estrusione. Il lettore degli spigoli fra quote distanti usa [i dati precedenti](../termination/README.md) per stabilire se intervenire sulle terminazioni ordinarie o sulla gestione degli ostacoli.

## Candidata integrata da verificare

Il confronto della [parete 690387](../wall/README.md) motiva la prova congiunta, conservando come rischi specifici la fusoliera, l'intradosso e l'aumento della coda di L. La candidata combina la preparazione con riconnessione per settori, l'ordine per strato condiviso dalle facce incidenti, il moto sulle stelle dopo il vincolo di simmetria e il [salvataggio esplicito del target](../../paired/target/README.md). La verifica del riferimento strict resta distinta dall'ammissione alle indagini CFD. Non cambia la legge di crescita, né la metrica delle celle, né il vincolo sul primo strato. Le opzioni di salvataggio e ripresa del target sono inattive per omesso parametro. Prima della compilazione verificate 12 firme della costruzione congiunta e 6 della modifica di ripartenza, incluse le prove e la configurazione.

Attesi i controlli funzionali della suite ed entrambi gli eventi nei due casi. Confrontare in ciascuna esecuzione la qualità dei due lati del fronte sulle stesse coordinate di partenza e a fine moto. Verificare anche la copertura con gli integrali di spessore, la conservazione dei vincoli sulle direzioni e la coincidenza del censimento con i file finali. I collegamenti lunghi fra quote distanti rimangono un problema da risolvere anche a parità di profondità raggiunta. Nessun giudizio di accettazione.

## 690400, compilazione e controlli funzionali della candidata 644ba5cc0d

[Risultati per gruppo](../../goal_build8/suite.csv), [firme delle unità modificate](../../goal_build8/delta.sha256), [eseguibili](../../goal_build8/runtime.sha256), [riscontro](../../goal_build8/report.sha256). CConfig cambia dimensione. Sullo stesso nodo con GCC 10.2 e glibc 2.17 sono stati ricompilati anche CEulerSolver e CSinglezoneDriver. L'avvio ha verificato le firme dei due oggetti precedenti. Il controllo finale conserva separatamente le loro firme prima e dopo.

[Ricostruzione](../../goal_build8/build.log) completata, 273 operazioni. Il controllo a secco conclusivo richiedeva ancora quattro librerie e il binario del solver. [Diagnosi Ninja](../../goal_build8/post.log) con tempi registrati per le librerie precedenti agli ultimi oggetti delle rispettive dipendenze. R3, verificati i cinque collegamenti residui ed eseguito [relink.sh](../../goal_build8/relink.sh) nella medesima build. Ripetuto anche il collegamento del binario delle prove. Entrambi coincidono byte per byte con le [firme precedenti al secondo collegamento](../../goal_build8/before-link.sha256). Il [controllo a secco](../../goal_build8/settled.log) è ora vuoto. Nessuna modifica ai sorgenti.

| Gruppo | Processi | Riscontro |
|---|---|---|
| Target del donatore | 1, 2, 4 | 2 casi e 24 asserzioni per processo. Integrità, abbinamento con la soluzione, ordine dei campioni, tensori posseduti e copie sui processi adiacenti |
| BL completo | 1 | 22 casi, 13.754 asserzioni |
| Riga, ordine, transizione, memoria, annullamento e volume | 2, 4 | 8 casi per processo |
| Insieme dei controlli, compreso CAD | 46 esecuzioni di processo | 24 gruppi superati, SGE 0 |

R3, l'ultima stampa di selezione dei gruppi BL nel comando di raccolta ha perso le parentesi della regex. L'archivio e la tabella erano già completi. Ripetuta la selezione con espressione estesa e verificate le firme delle prove, della raccolta e della tabella. Non occorre ripetere alcun caso. Questo esito non include le due sostituzioni CFD con il nuovo driver né le regressioni storiche.
