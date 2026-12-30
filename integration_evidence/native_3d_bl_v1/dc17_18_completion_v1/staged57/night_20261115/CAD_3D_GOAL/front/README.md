# Fronte adattivo e celle di raccordo

## Controllo delle sorgenti e scelta di costruzione, 30 dicembre

Il [vincolo di apertura](../opening/README.md) individua 602 lati che non possono conservare il collegamento terminale diretto alle quote realizzate, nei limiti del modello di raggi esaminato. Il [tentativo di suddividere le sezioni a posteriori](../slabs/README.md) non risolve nessuno dei 602. I cambi di diagonale interni non rendono ammissibile la cavità esterna già imposta. Il [trasporto tangenziale](../sector/README.md) lascia un solo collegamento eccessivo rispetto alla misura tangenziale iniziale. La [prova di orientazione](../untangle/README.md) mostra che i segni negativi possono essere corretti lavorando sullo stesso vertice condiviso dalle facce incidenti. Il [successivo miglioramento della forma](../stations/README.md) non verifica il raccordo con i tetraedri esterni. Il punto che va verificato ora è se la nuova superficie può realmente delimitare il volume ai due lati.

### Lettura usata

- Il profilo fisico è locale. BuildBLWallFrame, la direzione iniziale, il controllo dell'altezza H9 e ColumnStep determinano prima quota, incrementi e limiti di distanza. L'origine del campo di h₀ non entra nel criterio di apertura. Dopo la separazione si applica il passo della stazione corrente, compreso il troncamento dell'ultimo incremento. Gli arresti di spessore, collisione e validità sono eventi diversi.
- In ExtrudeAndStitchBLMultiLayer, AdvanceTriangle, emit e nel registro BLRowCell, il vertice del fronte è anche l'indice nella parete. In ApplyBLTransition, RecombineBLRows e RunLocalBL si suppone inoltre che una faccia conservi i suoi tre indici di parete. Una nascita può introdurre più posizioni allo stesso livello per la stessa colonna. Un triangolo nuovo nella striscia di raccordo può dipendere da due colonne della cresta. La lettura fisica di questo vincolo riguarda l'altezza e la legge di crescita. L'ordine del 30 dicembre rende modificabili indice, numero e incidenza delle stazioni.
- La rappresentazione e la numerazione delle sezioni possono essere temporanee. La base pre-BL precede l'estrusione. In fase di restituzione conservare i dati effettivamente necessari al prossimo evento, compresa la proiezione dalla soluzione donatrice. Non aggiungere dipendenze persistenti dalle decisioni di una crescita conclusa. Rileggere la coppia originale di stati in caso di riavvio.
- Il vecchio controllo RowMetric ricostruisce una normale dalla faccia alla quota media prescritta. Per un settore aperto servono la normale del rispettivo pannello o quella radiale alla metà dell'intervallo, la quota e il tensore tangenziale ereditati. I punti di raccordo dopo l'ultima quota appartengono al volume esterno e restano disponibili a H8. Riportare la qualità prima e dopo anche per loro. Il riferimento strict mantiene gli stessi limiti. Nessun verdetto si basa su una nuova metrica scelta osservando i difetti.

### Prova integrata sui checkpoint

Partire da 690030 e 690032, gli stessi due controlli dei settori. Usare anche i tetraedri completi di outer.bin prima di H8 e le loro proprietà MPI. La sola fascia dei lati già lunghi salvata per 690079 non dà la stella completa di un generico vertice. Non trasferire identificatori fra diverse numerazioni di ciclo.

Per ciascuna cresta convessa separabile considerare le due componenti del collegamento delle facce incidenti. La crescita resta comune finché la distanza tangenziale prevista fra i raggi non richiede un nuovo punto. Aprire un arco con centro all'ultima quota comune. Il numero di intervalli varia a ogni stazione con il raggio, l'angolo e la metrica sul piano di apertura. La componente normale delle falde vicine è vincolata. La correzione tangenziale per stazione è condivisa da tutte le celle incidenti. Gli estremi bloccati, le concavità e la simmetria mantengono le protezioni. I due ordini di visita di un lato usano lo stesso ordinamento angolare e gli stessi pareggi a verso invertito. Le stazioni con ordini diversi si connettono tramite triangoli di sezione e tetraedri, anche quando una delle due linee è già ferma.

Per raccordare il fronte finale sono disponibili i vecchi vertici del volume deformato. Ciascun vertice sostituito da un arco diventa un vertice interno libero del raccordo. In ordine globale, prendere il disco di triangoli della sezione che toccano l'arco e congiungerli con questo punto. La nuova frontiera del disco usa il punto comune. I triangoli che collassano in un lato si esauriscono al passo corrente. I triangoli rimanenti possono entrare nel disco adiacente. L'operazione costituisce una fusione delle linee dopo la loro ultima quota. È ammissibile soltanto se coincide con la frontiera volumetrica orientata e le stelle hanno volume positivo. Includere nel calcolo simultaneo dello spostamento le celle del raccordo, le colonne delle falde e i tetraedri esterni interessati. Imporre un'unica posizione per ID anche se la stella attraversa una partizione. Non spostare vertici fisici esterni o la prima cella.

Requisiti della prova privata prima di un'integrazione con MPI

1. Conservare la prima quota e gli incrementi normali su entrambe le geometrie, mantenere una sola triangolazione per interfaccia e coincidenza di tutte le facce orientate interne. Verificare anche la regola di nascita e fusione su una striscia nota. Rifiutare i gruppi non positivi e registrare il primo esempio e gli eventuali vincoli attivi.
2. Misurare il cambiamento nel numero e nelle posizioni dei punti e la distribuzione separata delle violazioni prima e dopo. Distinguere le celle sulle falde, le strisce, le nuove celle del raccordo e quelle originarie del volume. Individuare eventuali trasferimenti dei difetti e la sensibilità al numero di lati per sezione. Verificare le posizioni scelte in relazione alla scala locale.
3. Per la produzione estendere i controlli alle collisioni a ogni avanzamento, all'accordo dei proprietari, al bilancio di volume e alla separazione finale, incluso il controllo indipendente sulla mesh pubblicata. Conservare i controlli strict, la ripetibilità e le regressioni. Nessuna prova sulla sola stella sostituisce la convalida dei due cicli.

### Contratti da sostituire nella copia privata

La ricerca dei chiamanti di BLExtrusionResult, ExtrudeAndStitchBLMultiLayer, ApplyBLTransition e RecombineBLRows individua CNativeLocalBL3D.hpp, CNativeLocalBL3D.cpp, CNativeLocalBLRows.inc, NativeRemeshRun.inc e CNativeLocalBL3D_tests.cpp. StitchBLIntoVolume ha un contratto separato per l'estrusione diretta convenzionale. Nel ramo accoppiato anche retain_tets deve riprodurre le stesse celle, protezioni e posizioni della costruzione a memoria ridotta. Non sono necessarie chiavi di configurazione o modifiche ai file del solver.

Il primo avanzamento conserva la scelta di FirstAdvanceOrder e la correzione H9. Dopo la prima quota si possono ordinare le stazioni di un arco tramite la frazione di angolo al centro di ogni segmento. Il confronto esatto di rapporti interi e l'inversione dei pareggi quando il percorso cambia verso devono dare le stesse diagonali a entrambi i proprietari. Un intervallo senza avanzamento conserva sia le coordinate sia l'identificatore. Separare le identità di stazione, colonna e punto globale. La forma della sezione intermedia dipende dalla profondità già accumulata, dal tensore e dal numero di intervalli assegnato a quella quota. Nelle zone lisce senza aperture conservare gli ID originali. Nel raccordo finale confrontare il contorno triangolato con quello richiesto dall'esterno, compresi i vertici dove finisce la cresta.

Per la fase di qualità tenere separati i pannelli rimasti prismatici e le regioni nuove. La numerazione delle bisettrici dei lati non può riutilizzare un solo punto comune fra due falde già distinte. La pelle effettiva comprende tutte le linee nuove rimaste attive, con le rispettive sorgenti per il passo normale e l'interpolazione. La verifica dei contatori deve includere le transizioni, la proprietà, il massimo ID di punto e di cella dopo il raccordo, i dati dei profili e la prova che ogni cella è stata misurata. Estendere il confronto su entrambe le rappresentazioni, una striscia di cresta e una regione regolare. Sono obbligatori i controlli estesi ai casi reali, inclusi NativeMapped e i percorsi condivisi.

### Provenienza e limiti della prova

Prototipi privati [sezioni](../offset/README.md) e [raccordo](../join/link.py). Per replicare ricostruire offset con [le firme](../offset/design.sha256), i sorgenti di stations, untangle, sector e fan e i relativi manifesti, mantenendo i nomi originali. Per join usare [le firme](../join/design.sha256) e le stesse dipendenze in comune. Verificare anche la base e i due [volumi esterni](../join/outer.sha256). Il primo programma salva le posizioni iniziali in section-1.npz e section-2.npz, prima della correzione locale. Il secondo associa tramite indice di colonna e livello i punti comuni al volume. I numeri di parete e le coordinate finali di controllo devono corrispondere esattamente agli ingressi. I punti di settore sono numerati separatamente. La geometria locale si ricostruisce con le leggi di avanzamento effettive e gli arresti registrati. I segni vicini a zero sono ricontrollati su frazioni esatte delle coordinate binarie. Prima della prova controllare la corrispondenza tra le connessioni orientate C++ e quelle indipendenti in Python, la presenza di ogni faccia interna due volte con verso opposto, le condizioni fisiche e le incidenze della sezione finale. Il campo prescritto di taglia è fissato prima del movimento.

Stato iniziale del 30 dicembre, 11:27 CET. Manifesti degli ingressi preparati, nessuna compilazione o verifica di esito sul nucleo nuovo. Durante 690127 restano congelati i file coinvolti in quella prova.

### Montaggio del prototipo accoppiato

Il 30 dicembre alle 11:46 CET ho [ricostruito](materialize.sh) in una cartella vuota le due prove di geometria e i due programmi di calcolo. Il primo argomento è una cartella nuova. Il secondo è il file observe.cpp di goal_integral1/candidate/Common/src/adaptation/native_local, con firma SHA256 5d7fb9bbda2963dc99552e055ce808a0b7e0e1b5213a9085c270764d0f70ee30, ricostruibile dal [controllo integrale](../integral/README.md). Utilizzare il checkout di a0d124da37 per le quattro unità di produzione controllate. I due programmi generati corrispondono alle firme di [replay](../engineering/replay/driver.sha256) e [private](private/driver.sha256). Le prove numeriche sono ancora da eseguire.

La [copia privata](private/prepare.py) introduce i seguenti cambiamenti.

- Raccolta delle creste con gli stessi criteri e le stesse normali del calcolo dello spessore. Confronto dei tensori di cresta fra i proprietari. Sul percorso convenzionale, memorizzazione temporanea degli identificatori delle sezioni per costruire la previsione di collisione e di ingombro.
- Il [calcolo degli archi](../join/CNativeLocalBLFront.inc) determina la risoluzione dalla massima densità metrica nel piano di rotazione. Aprire solo dopo la prima quota. Raccordare con le falde attraverso il campo di spostamenti relativi alle posizioni previste, proiettato sul piano tangente del vertice. La fattorizzazione sparsa LDLT con due componenti per sito si riusa a ogni quota e a ogni punto intermedio prescritto. Confronto previsto con il gradiente coniugato proiettato a tre componenti. La norma dello scarto si riferisce alla profondità locale.
- [Sezioni](private/CNativeLocalBLSections.inc) con sorgenti per sito, normali per settore, punti di unione e transizione volumetrica. Numerazione nell'ordine replicato e creazione sul proprietario del pannello. Verifica della variazione orientata del contorno, incluse le facce remote. I lati di una cresta già aperta non possono condividere il punto medio nella ricombinazione di due prismi. L'incremento direzionale sulla pelle usa il passo del genitore alla quota raggiunta.
- [Risoluzione dei vincoli](private/CNativeLocalBLStars.inc) sulle stelle delle celle in conflitto con gli incrementi e le direzioni prescritti, i punti fisici bloccati, il vincolo di altezza minima dei tetraedri esterni già usato per il moto e la rivalutazione esatta del segno. Lo scambio comprende le incidenze remote e la verifica delle coordinate. Se la soluzione manca, la costruzione privata viene respinta prima di pubblicare il volume.

La dimostrazione di avvenuto montaggio riguarda soltanto file e firme. Le verifiche di geometria, orientamento, conservazione, costo, ripetibilità e regressione rimangono aperte. L'estrusione di controllo in 690127 è convenzionale. Il programma qui preparato apre le creste con due falde e chiude le linee sul raccordo, mantenendo gli arresti fisici delle colonne originali. Resta da valutare la fusione anticipata in compressione. Non attribuire a questa versione la capacità di trattare ramificazioni arbitrarie o l'assenza di contatti prima di averle verificate.

R3. Nel primo montaggio dell'osservatore privato, una riga vuota aggiunta fra il conteggio dei tetraedri generati e l'assegnazione della superficie finale impediva di ritrovare il testo di inserimento del registratore di crescita. Rimossa la riga dal generatore privato. Verificata la ricostruzione delle due unità dal checkout senza alterare l'osservatore dei cicli.

## Verifica delle sezioni e delle stelle comuni

R3, [690162](../goal_capvol1/offset/audit.time). Dopo la correzione geometrica del caso M6 si è interrotto il conteggio delle cause di L. La formula diretta (2/3)(a + b − ab/(a + b)) e la forma normalizzata (2/3) max(a,b) (1 + r + r²)/(1 + r) con r = min(a,b)/max(a,b) sono equivalenti in aritmetica esatta. L'arrotondamento attorno a 1,8 può cambiare il conteggio. Usare le sei componenti e lo stesso ordine del calcolo che assegna l'esito, registrando anche il confronto fra le due espressioni. Il [nuovo contatore](../offset/audit.py) non tocca la metrica, le soglie o le decisioni. Per riprodurre il fallimento usare audit.py e design.sha256 di 4acdb5f431. Il [lancio](bridge.sge) esegue entrambe le prove in sequenza se la prima produce le sezioni verificate, anche quando resta debito di qualità.

### Secondo controllo prima della modifica di produzione

La prova sulle sole sezioni valuta l'orientazione nel BL con il fronte mobile, poi migliora la qualità. La prova del raccordo riparte dalle stesse proposte iniziali, prima di entrambi gli interventi. Una soluzione ottenuta muovendo il fronte liberamente può spingere quel fronte nelle celle esterne. Controllare insieme segno, blocchi fisici, quote dei punti, incidenze reali e volume complessivo. I campioni appartengono alle basi di 690030 e 690032. Non sono le nuove basi dei due cicli completi.

La lettura di CNativeLocalBLMotion, OuterClearance, TetHeightRatio, del profilo ColumnStep, della sostituzione delle sezioni e di Recover distingue due problemi. Il modello di moto per il volume originario richiede un rapporto minimo fra altezza e lato. L'esperimento iniziale di raccordo controlla solo il segno. Per la prova su stelle salvate applicare 0,004 alle nuove celle esterne e il minimo fra 0,004 e metà del rapporto salvato alle celle esterne preesistenti. Il valore salvato proviene dal volume finale di controllo. La prova MPI deve conservare i due rapporti effettivi della costruzione, prima e dopo il primo strato. Nessuno dei due criteri sostituisce la verifica esatta di positività. In particolare non usare un rapporto di forma come vincolo isotropo sui tetraedri dello strato.

Le stesse celle rimangono in conflitto anche quando il costo quadratico è molto piccolo. Il vecchio gradiente coniugato visita tutte le celle a ogni prova del passo. Nel [nuovo risolutore privato](projection/solve.inc) una riga di J è il gradiente del vincolo di spazio libero proiettato sul piano imposto dal passo locale, oppure libero in 3D per un punto interno. La norma usata per la scala è fissa. Risolvere il sistema sparso J Jᵀ regolarizzato per le righe attive. Il peso di regolarizzazione scende col massimo difetto adimensionale. Ogni passo rivaluta anche tutte le disuguaglianze incidenti a un punto che potrebbe muoversi. Quelle escluse hanno le stesse coordinate. Il limite di tentativi resta quello della costruzione ordinaria. Un limite raggiunto senza soluzione è un fallimento.

[Prova seriale](projection/projected.py) con controllo fattibile, controllo già soddisfatto, caso impossibile con una coordinata bloccata e due raccordi completi. Verificare anche la direzione prescritta, la prima sezione, la geometria fissa, i lati del raccordo e il segno sull'intera proposta. In caso di conflitto salvare il vicinato coinvolto. Per la prova distribuita, [salvare](adaptive/checkpoint.inc) l'ordine esatto dei siti, le coordinate e i vincoli di tutte le stelle prima di risolverli. La stessa prova verifica provenienza, disposizione delle sezioni e ricostruzione delle metriche.

R3 del montaggio. Il primo confronto della nuova cartella con la ricostruzione includeva per errore incidence.inc, un frammento inutilizzato del prototipo precedente. Escluso dal pacchetto. Il [montaggio](materialize.sh) in una seconda cartella vuota verifica ora le firme delle due versioni precedenti del programma, del lancio 690164, del vincolo e del terzo programma con proiezione. Queste verifiche non provano il comportamento a runtime.

### 690164, esito negativo su HLPW5

[Sezioni](../goal_capvol2/offset/audit.log), [raccordo](../goal_capvol2/join/link.log), [tempi](../goal_capvol2/join/link.time), [SGE](../goal_capvol2/account.log). Stato 124 dopo 1.988 s. Verificate le firme delle due sezioni, dei risultati conclusi e dei log all'arresto. Il controllo di arrotondamento rileva 126 divergenze su 62 gruppi fra le due espressioni nelle diverse fasi. Il primo valore diretto è 1,8000000000000003 contro 1,8. Ora il conteggio per causa coincide con il controllo di qualità in tutti i gruppi.

| Sole sezioni, prima della ricombinazione | M6 | CRM-HL |
|---|---:|---:|
| Colonne aperte | 377 | 2.308 |
| Tetraedri delle falde e delle fasce fra falde | 227.706 + 12.694 | 1.466.386 + 544.821 |
| Inversioni iniziali sulle falde | 134 | 2.783 |
| Inversioni iniziali sulle fasce | 0 | 0 |
| Inversioni dopo il moto accoppiato | 0 | 0 |
| Scarti di forma e di lunghezza dopo il miglioramento | 2.862 e 9.841 | 5.093 e 272.698 |
| Unione sulle falde e sulle fasce | 9.471 + 1.980 | 264.012 + 9.186 |
| Tempo della ricostruzione e delle verifiche in s | 10,54 | 145,55 |

Nessuna violazione del limite inferiore basato sul solo incremento normale su 18.532 e 143.746 controlli. Rispetto alla [prova precedente](../stations/README.md) cambia il numero di celle. Su CRM-HL la riduzione degli scarti sulle fasce da 56.569 a 9.186 si accompagna a un aumento da 127.072 a 264.012 sulle falde. Fra le 263.825 celle delle falde oltre 1,8 la causa massima è una diagonale in 235.948 casi, il collegamento lungo colonna in 798, un lato della sezione in 25.700 e il raccordo fra sezioni in 1.379. Si contano 25.933, 72.109 e 165.783 superamenti nelle tre fasce di profondità. Il massimo è 7,169 allo strato 32. Lo spostamento tangenziale massimo raggiunge 2,21 in e 2,143 in unità metriche. Questi risultati escludono un giudizio favorevole basato solo sul ventaglio.

| Sezioni e volume, prima del miglioramento | M6 | CRM-HL |
|---|---:|---:|
| Nuovo fronte verso vecchio, triangoli | 3.197 → 1.737 | 45.669 → 6.789 |
| Tetraedri di raccordo | 4.545 | 71.998 |
| Coppie di facce orientate interne, nessun bordo aperto | 441.253 | 3.891.547 |
| Inversioni su falde, raccordo, esterno | 134, 537, 377 | 2.783, 1.751, 8.292 |
| Celle e punti mobili del problema accoppiato | 55.800 e 5.906 | 518.290 e 59.160 |
| Ultimo campione | 0 dopo 81 passi | 14 al passo 16.384, minimo 10 |

Il confronto C++ con la costruzione indipendente coincide su tutti i tetraedri e su 1.460 e 38.880 facce della sezione angolare. Sugli spostamenti di 47.920 e 386.453 siti, gli scarti massimi fra soluzione diretta e gradiente coniugato sono 2,94×10⁻¹² m e 5,41×10⁻¹⁰ in. Su M6 la variazione relativa di volume firmato delle stelle è −8,79×10⁻¹⁹. Il controllo strict sulle 17.510 celle esterne interessate passa da 12.001 a 12.375 scarti. Altri 3.002 scarti riguardano il raccordo e 14.475 lo strato. Su CRM-HL il limite privato di 1.800 s termina la prova prima di una soluzione. Queste prove non autorizzano la pubblicazione di una mesh.

### Vincoli simultanei di orientazione e ingombro, 690173 e 690174

R3. Dopo i controlli [su due tetraedri](../goal_clear1/run.log), il caricamento nella [prima prova](../goal_clear1/cost.time) ha cercato columns.py nella cartella corrente. Sia fan.py sia mesh.py leggono sorgenti relativi alla cartella di join. Il [nuovo caricatore](projection/projected.py) risolve il percorso dei dati prima dell'importazione ed entra nella cartella verificata di join solo durante l'importazione. Ricostruzione dalla cartella vuota con tutte le firme esatte. Il programma C++ resta invariato.

[690174](../goal_clear2/run.log), [costo](../goal_clear2/cost.time), [impronte](../goal_clear2/receipt.list). Il controllo fattibile viene corretto e resta bit per bit immobile se ripresentato. Il caso con spostamento normale vietato rimane impossibile. I due esempi reali usano gli stessi file di sezioni del 690164 senza ripetere l'estrusione. La risoluzione include questa volta il rapporto minimo per il raccordo e l'esterno. Cambia quindi anche il numero di celle e di punti interessati.

| Vincolo o misura | M6 | HLPW5 |
|---|---:|---:|
| Celle del sistema | 63.423 | 532.467 |
| Vertici mobili | 6.734 | 61.373 |
| Violazioni iniziali BL, raccordo, esterno | 134, 655, 403 | 2.783, 2.757, 8.579 |
| Violazioni finali BL, raccordo, esterno | 0, 0, 0 | 29, 7, 56 |
| Inversioni finali nelle tre parti | 0, 0, 0 | 29, 0, 2 |
| Variazione relativa del volume firmato | −1,36×10⁻¹⁸ | −3,29×10⁻¹⁹ |
| Tempo della sola risoluzione in s | 0,342 | 7,642 |

Su M6 il numero di celle esterne respinte da strict sulle 18.035 interessate aumenta da 12.299 a 12.673. Dei 4.545 nuovi tetraedri di raccordo, 1.706 non raggiungono q o J, 2.564 superano 1,8 e 2.966 falliscono almeno un requisito. Su HLPW5 le 29 inversioni BL sono tutte sulle falde agli strati 29–33, in successione 1, 5, 8, 9 e 6. Le 7 violazioni nel raccordo e 54 delle 56 esterne sono tetraedri positivi sotto il rapporto altezza/lato di costruzione. Il massimo deficit di determinante corretto per questo rapporto è 0,00093005 in³. Fra i 71.998 tetraedri del raccordo HLPW5 ne falliscono 66.414, di cui 66.406 oltre L, 37.847 per forma. La presenza di un volume negativo rende già inammissibile il risultato. Non sommare i confronti di qualità sui soli positivi al conteggio finale della mesh CFD. Lo stesso volume complessivo può nascondere inversioni locali.

Il [vicinato registrato](../goal_clear2/conflict-117869.npz) di 196.058 byte contiene le 2.326 celle incidenti ai 92 conflitti e i 757 vertici coinvolti. Riprodurre il problema mantenendo ferme le incognite fuori dal supporto completo. Distinguere il blocco geometrico da uno scambio di disuguaglianze attive durante il moto. Se la connettività è ammissibile, va ancora dimostrata la qualità dopo la ricostruzione esterna e la ricombinazione degli strati.

### Vincoli sui cinque gruppi del job 690174, 30 dicembre

[Impronte](conflicts/inputs.sha256), [analisi](conflicts/analyze.py) e [risultato](conflicts/regions.log). Le 92 disuguaglianze insoddisfatte condividono 164 vertici mobili su 176. Tenendo fermi i vertici residui del vicinato di 757 punti, i cinque gruppi contano 41, 20, 16, 12 e 3 vincoli. Il primo comprende 25 delle 31 inversioni. Il suo centro in pollici è circa (1868,85, 1118,52, 265,39). La derivata della distanza dal vincolo, proiettata sul piano ammesso e confrontata con differenze centrate, ha errore assoluto al 99° percentile di 3,71×10⁻⁹. Il più piccolo valore singolare del primo gruppo è 0,003625 con la scala del calcolo salvato. Il suo quadrato vale 1,31×10⁻⁵. Lo smorzamento lineare di 0,00138 nella matrice di Gram limita fortemente questo movimento.

Tutte le prove sotto riprendono le posizioni finali di 690174, con la stessa geometria locale, gli stessi rapporti minimi e la stessa ricerca del passo sull’intero vicinato. La scala di ogni riga viene calcolata una sola volta con le variabili mobili locali, alle posizioni iniziali della stella o a quelle del checkpoint. Per ogni risultato con zero violazioni nelle prove successive alla prima sono stati verificati con aritmetica razionale tutti i 2.326 orientamenti.

| Modello locale | Smorzamento | Scala | Passi esterni | Sistemi lineari | Esito |
|---|---|---|---:|---:|---|
| Sole righe attive | lineare | iniziale | 136 | 136 | 0 residui |
| Tutte le disuguaglianze | lineare | iniziale | 123 | 309 | 0 residui, prima prova con verifica in doppia precisione |
| Tutte le disuguaglianze | quadratico | iniziale | 11 | 120 | 0 residui |
| Tutte, variabili delle sole righe attive | quadratico | iniziale | 8 | 98 | 0 residui |
| Tutte, variabili delle sole righe attive | quadratico | checkpoint | ≥8 | ≥258 | arresto, insieme attivo interno instabile |
| Sole righe attive | quadratico | iniziale | 69 | 69 | 0 residui |
| Sole righe attive | quadratico | checkpoint | 95 | 95 | 0 residui |

Il controllo originale converge a sua volta sul sottoinsieme. I 31 segni sbagliati non provano che la connettività sia irrealizzabile. Anche a segni corretti, il più piccolo determinante dell’[ultima soluzione](conflicts/result.npy) è appena 3,655×10⁻¹² in³. Lo spostamento massimo è 0,17672 in. Verificare separatamente q, J e la posizione delle celle reali. Il test ristretto non stabilisce il comportamento a partire dalla configurazione completa.

R3. L’interprete predefinito [non aveva SciPy](conflicts/patch.time). Le prove successive hanno usato Python 3.12.14, NumPy 2.5.3 e SciPy 1.18.1, con agent-cpu su un core. Per riprodurre le prove, verificare inputs.sha256 nella cartella conflicts e copiare i tre sorgenti Python, model.patch e il checkpoint come input.npz in una cartella di lavoro vuota. Ricostruire model.py con `patch -s -o model.py variants.py model.patch`. Eseguire analyze.py e model.py per [la prima misura](conflicts/regions.log), [variants.py](conflicts/variants.py) per [il confronto](conflicts/choices.log) con arresto atteso nell’ultima variante [qui documentato](conflicts/choices.time), poi [simple.py](conflicts/simple.py) per [il controllo dello smorzamento](conflicts/simple.log). L’arresto appartiene all’algoritmo sperimentale.

R4. Per la prossima prova privata usare il [risolutore più semplice](damping/solve.inc) sulle stelle complete con il quadrato del massimo deficit adimensionale nella matrice di Gram. Mantenere la ricerca sull’intero supporto, il limite di 200 passi, l’immobilità dei punti vincolati e tutti i criteri geometrici. Ripetere prima la [verifica locale C++](damping/ring.py), inclusi segni esatti e idempotenza. Il [generatore MPI](driver/CNativeLocalBLSections.inc) deve usare lo stesso incremento arrotondato di AdvanceTriangle per ordinare le diagonali sulle due falde. La sottrazione di quote cumulative può rompere le parità. Verificare [per quota](driver/raycheck.inc) la progressione ereditata, il numero di linee, l’errore assiale, l’ordine dei punti e lo scorrimento. Un lato fra due quote della stessa colonna con frazioni angolari differenti è una diagonale. Mantenere separati i verdetti di geometria e di qualità. [Ricostruzione verificata](materialize.sh), compilazione e prove complete ancora da eseguire.

### Spessore fisico e inversione dell’ordine dei punti

Sul risultato positivo locale [verificato esattamente](conflicts/height.log) l’altezza minima di un tetraedro nello strato è 1,5524×10⁻¹¹ in. Fra le 917 celle BL del vicinato, 32 hanno un’altezza inferiore a 10⁻⁶ volte il più piccolo passo dei vertici mobili incidenti. Il minimo è 7,1910×10⁻¹¹ volte il passo. Le 1.409 celle rimanenti hanno un’altezza minima di 0,002666 in. Si tratta dell’altezza geometrica su base massima, distinta da h₀ e dalla distanza percorsa dal vertice lungo il raggio. Non è possibile ricavare i q e J esatti dalle sole coordinate salvate in 690174.

[Prova scartata](conflicts/padding.log). Aggiungere solo dopo il collasso un rapporto minimo altezza/lato di 0,004 scalato con il minimo fra uno e il rapporto passo/lato lungo fa riapparire 22 inversioni. Il [problema linearizzato](conflicts/linear.log) massimizza simultaneamente la distanza di tutti i tetraedri BL, mantenendo i vincoli esterni e i piani tangenti. Anche muovendo ogni componente di un passo il miglior incremento lascia una quota comune pari ad appena 1,49×10⁻⁸ della scala locale. Il certificato riguarda la linearizzazione e le sole 164 incognite vettoriali mobili.

L’[ostacolo principale](conflicts/fixed.log) è la riga 238731 del supporto in 690174, indice 699 del ritaglio. Solo il vertice locale 185 può muoversi nel ritaglio. La faccia opposta 175, 178, 177 aveva area doppia 0,0450013 in² prima del primo spostamento e 1,49027×10⁻⁹ in² dopo. La proiezione del lato 178–177 lungo la sua corda iniziale è −0,065901 volte la lunghezza iniziale. Il cambio di segno avviene durante la risoluzione globale, prima di salvare il vicinato. La ripresa sul ritaglio non lo può correggere. Verificare la corrispondenza con colonna e livello mediante le sezioni originali.

R3. [La prima stampa](conflicts/constraint.log) riportava il numero di moltiplicatori globali significativi in ogni riga di lato sotto il nome bad. [La stampa corretta](conflicts/constraint.py) conta le celle adiacenti sotto il milionesimo. Le coordinate e l’ottimo sono invariati. [Impronte](conflicts/collapse.sha256). Riprodurre dopo simple.py con height.py, padding.py (uscita attesa 2), linear.py e constraint.py, con un solo thread HiGHS.

R4. La [prossima prova](guard/coupled.py) controlla l’ordine delle corde fin dall’inizio sul supporto integro. Confrontare lo smorzamento quadratico semplice e la sua combinazione con la protezione geometrica. Mantenere metà della separazione iniziale proiettata su ogni corda angolare modificabile. Per le celle BL mobili provare l’ingombro di costruzione di 0,004 sulla minore delle scale locale normale e lato lungo, con al massimo metà del rapporto iniziale se positivo. I rapporti dell’esterno restano invariati. Sono due ipotesi di costruzione più vincolanti. Scartare la prova se la risoluzione non soddisfa i limiti. Salvare le due soluzioni, le stelle, le scale, le direzioni e i tensori prima di H8. In [MPI](guardstage/attach.py), trasmettere il flag di appartenenza allo strato con ciascuna cella perché la mappa di protezione è locale al proprietario. Verificare firme e confronto sulle sezioni di 690164 prima del collaudo distribuito.

### Candidati alla fusione alle quote finali

[Analisi indipendente](compress/geometry.py) dei file di colonna e triangoli firmati di 690113 e 690127. Verificare [le firme](compress/checked.sha256), poi eseguire il programma con la cartella CAD_3D_GOAL come argomento. R3. Il primo rilevamento [con fattore di correzione unitario](compress/eligible.log) ha selezionato zero coppie lisce in compressione. Anche una superficie liscia curva richiede una correzione della direzione locale. Il [calcolo corretto](compress/planes.log) usa come BuildBLWallFrame la soglia ADAP_ANGLE di 60° sul diedro. Esclude il bordo aperto, i vertici di cresta e la prima fila. Distingue la fattibilità delle due quote dal successo della riconnessione volumetrica.

| Caso | Lati | Lunghezza finale più che doppia | Fra vertici regolari | Meno di metà | Regolari con pari livello sotto metà | Coppie sotto ¾ con punto comune vicino |
|---|---:|---:|---:|---:|---:|---:|
| M6 1 | 23.373 | 731 | 227 | 3 | 1 | 1 |
| M6 2 | 31.278 | 729 | 196 | 0 | 0 | 0 |
| CRM-HL 1 | 249.467 | 6.194 | 2.464 | 376 | 1 | 1 |
| CRM-HL 2 | 376.465 | 4.429 | 1.626 | 309 | 0 | 1 |

La lunghezza è fisica. Il salto di quota concorre alla distanza fra gli estremi. Per l’ultima colonna si richiedono anche due vicini comuni, normali concordi linearmente indipendenti e uno spostamento massimo inferiore a metà del lato in parete. Sono esempi di mobilità, senza modifiche alla metrica o alla topologia. Per la coppia 4386–24046 di M6 il lato si riduce al 37,88% alla quota 23 e il punto di intersezione dei piani più vicino al centro della corda richiede al massimo il 20,90% del lato iniziale. La coppia 283674–282870 del CRM-HL ricorre in entrambi gli eventi alle quote 12 e 7. Misurare sulle stelle complete i tetraedri che sparirebbero, la proiezione sulle due normali, i segni e il costo su entrambi i lati prima di accettare qualsiasi fusione.

[Estrazione delle stelle](compress/end.inc) e [prova di contrazione](compress/audit.py). Le due varianti ricostruite da materialize.sh usano lo stesso osservatore dopo il raccordo e la ricombinazione. Ogni rank scrive le celle incidenti, i quattro tensori della misura e le facce fisiche coinvolte. Il punto proposto è sul piano di quota di entrambe le colonne. Per ogni coppia il controllo riunisce i contributi e verifica la condizione sui link nel BL, nel volume esterno e nell’unione. Verifica inoltre la frontiera orientata, i determinanti esatti, il volume conservato e il costo locale q, J e L separatamente sui due lati con i tensori incidenti originali. Nel [test sintetico](compress/fixture.log) due piramidi opposte ammettono la contrazione interna. Il controllo esclude anche uno spostamento che inverte celle, una faccia protetta e un link incompatibile. Per le mesh reali restano da eseguire estrazione e prova. Prima di attuare una fusione serve anche la validazione sulla metrica ricostruita e il controllo dei contatti.

### Incidenza delle facce e dimensioni delle celle

R4 del 30 dicembre, e863c5b65a. In Sections::Grow e Join ogni sostituzione registra le quattro facce orientate prima e dopo, poi SameBoundary confronta le somme. Due coppie opposte sullo stesso triangolo potrebbero annullarsi. Il [nuovo controllo](incidence/verify.inc) usa FaceKeyHash e World::exchange sul comunicatore dei partecipanti, con una sola destinazione per chiave indipendente dal verso. Per ogni triangolo richiede tre ID distinti e al massimo un'incidenza per verso in ciascuno dei due complessi, oltre alla coincidenza del contorno orientato. Il controllo riguarda il sottoinsieme sostituito. Restano necessari i controlli globali su volume, orientazione, facce fisiche e contatti. Il [controllo MPI](incidence/check_faces.inc) del programma di prova distribuisce una suddivisione in quattro, una faccia mancante, un verso cambiato e un doppio accoppiamento a somma nulla. Esecuzione ancora da verificare.

Per ogni cella che fallisce strict la [lettura dimensionale](dimensions/physical.py) ricava il minimo delle altezze dalle aree e dal volume, lo divide per il lato maggiore e lo confronta con il minimo dei tre incrementi nominali del pannello di origine. Questa è una scala fisica anche per i pannelli con arresti anticipati. Non stima l'ultimo passo troncato né verifica H9. Le misure euclidee q e J usano il tensore identità in volume.measures. L'accettazione continua a usare le misure del remesher nella metrica prescritta. Raggruppare gli scostamenti per il minore dei rapporti q/0,2 e J/0,05, indicando i casi inferiori a un quarto e quelli marginali fra 95 e 100 per cento. physical.csv riporta i percentili sui soli rifiuti. witness.csv identifica i tetraedri estremi, volume, posizione e vertici per zona.

R3. La [prima verifica su PC](dimensions/in1d.time) ha trovato che NumPy locale non espone in1d. La lettura riproducibile usa isin sui due vettori. Passano il tetraedro di controllo e la variazione di scala, la ricostruzione delle quote e [18 celle su sei partizioni simulate](dimensions/test.log), fra cui sei celle con cinque diagonali lunghe distinte. Ricostruzione pulita dei programmi baseaudit-physical e fancheck-physical con firme verificate e controllo numerico Python comune. Il primo conserva il codice C++ di misura sulle basi originali, il secondo contiene la verifica delle incidenze.

## 690192, confronto sulla stella completa

[Programma](guard/changes.patch), [esito](../goal_clear3/run.log), [controllo del vicinato](../goal_clear3/ring.log) e [firme](../goal_clear3/receipt.list). Il lancio usa la directory guard prodotta da materialize.sh. Il primo controllo dei processi ha intercettato una compilazione estranea prima della creazione della directory remota. Verificate le directory dei processi e limitato il controllo alle compilazioni dello studio. Nessun altro lavoro toccato. SGE 0 in 198 s su un core di ag1, picco per Python 1.554.416 KiB. I due archivi joint contengono l'intero supporto con coordinate, assi, passi, triangolazione volumetrica, tensori, vincoli e proposte.

| Grandezza prima di H8 e della ricombinazione | M6 | CRM-HL |
|---|---:|---:|
| Celle coinvolte, punti mobili | 63.423 e 6.734 | 532.467 e 61.373 |
| Corde con estremi mobili | 1.711 | 27.243 |
| Inversioni di partenza | 1.048 | 12.826 |
| Solo smorzamento quadratico, vincoli violati e inversioni | 0 e 0 | 185 e 55 |
| Solo smorzamento, corde invertite e altezze sotto 10⁻⁶ | 0 e 79 | 41 e 2.080 |
| Separazione e distanza attive, vincoli violati e inversioni | 0 e 0 | 0 e 0 |
| Minimo della proiezione relativa delle corde | 0,500000000006 | 0,500000000042 |
| Minimo dell'altezza relativa nel BL | 0,003019 | 0,0001505 |
| Variazione relativa del volume coinvolto | −5,44×10⁻²⁰ | −5,40×10⁻¹⁹ |
| Tempo della soluzione libera e vincolata in s | 0,288 e 0,397 | 118,964 e 21,076 |

Il rapporto di altezza usa come scala il minore fra l'incremento nominale dei vertici mobili e il lato massimo locale. La verifica del punto 9546 agli strati 31 e 32 conferma la perdita di area tra le due stazioni nel primo tentativo. Il moto vincolato dall'inizio preserva l'ordine e impedisce il collasso locale. A livello di prova privata si soddisfano i vincoli di orientazione e ingombro in aritmetica floating point su entrambe le configurazioni. Restano da verificare i segni esatti e i contatti sull'intera mesh distribuita.

**Qualità ancora insufficiente**. I 18.035 e 184.268 tetraedri esterni interessati passano da 12.299 e 136.836 rifiuti a 12.681 e 139.375. Nelle celle di raccordo lo strict respinge 2.962 su 4.545 e 66.408 su 71.998. Sulle falde si contano 11.927 e 460.655 rifiuti, sulle strisce 2.536 e 12.813. Il confronto con le produzioni 690113 e 690127 richiede la loro stessa base, H8 e la ricombinazione. Separare le celle scartate per forma dai soli superamenti di L, il raccordo dall'esterno e le componenti connesse dagli spigoli condivisi.

## Compressione verificata su cavità reali di 690197

[Verifica iniziale](compress/audit.py), [ricerca lungo la retta](compress/line.py), [prove](../goal_sections1/contraction/test3.log). La coppia è regolare, alla stessa quota nominale di strato e in compressione. Ogni estremo può spostarsi al massimo di mezzo lato originale. Verificare l'intersezione dei due piani di quota e la condizione sul link sui due lati e sull'unione. Su ogni intervallo fra 128 suddivisioni, il determinante massimo sta a un estremo. Le lunghezze al quadrato nella metrica prescritta sono quadratiche convesse. I loro minimi danno stime favorevoli di q, J e L per scartare intervalli lontani dalla qualità iniziale. È un filtro numerico a tensori incidenti invariati, senza pretesa di impossibilità esatta. Per ogni posizione trattenuta verificare segni, contorno orientato e conservazione con i determinanti razionali, poi la qualità diretta con i tensori originali. Restano da costruire un singolo valore coerente dei dati nodali del vertice comune e la scelta delle cavità compatibili fra loro.

- [M6 E1](../goal_sections1/goal_iges2-1/line.csv). Tre coppie, 160 celle uniche. Una viola il link e una cambia il segno. Per la più compressa, vertici di parete 4386 e 24046 a k=23, il lato è il 37,875% di quello iniziale. Fra 61 tetraedri, 37 nel BL e 24 esterni, il q minimo BL scende da 0,16760 a 0,06391 e le celle di forma insufficiente salgono da due a quattro. J minimo esterno passa da 0,04894 a 0,03790 e L massimo da 3,06457 a 3,17202. Anche la stima più favorevole del q minimo BL sui 68 intervalli di segno ammissibile è 0,14527. Rifiutare.
- [M6 E2](../goal_sections1/goal_iges2-2/line.csv). Due coppie, 106 celle. Una viola il link, l'altra peggiora L. Nessun candidato.
- [CRM-HL E1](../goal_sections1/goal_crm2-1/mergers.csv). 333 coppie e 14.813 celle. Al centro 20 violano il link, 134 invertono, 88 peggiorano il BL e 42 l'esterno. Dei 49 candidati, uno coinvolge due proprietari. La [ricerca](../goal_sections1/goal_crm2-1/line.csv) ne trova altri due prima scartati per il volume esterno. Su 313 coppie ammissibili per topologia, 260 non hanno intervalli superstiti, due restano inconcludenti al campionamento e 51 hanno un punto candidato. Il rapporto minimo del lato per questi ultimi è 0,75066. Le prove sono indipendenti e nessuna modifica è stata installata.

R3. Su 4693894–4693895 l'espressione algebricamente equivalente della lunghezza sul lato fisso escludeva tutti gli intervalli nonostante il controllo diretto favorevole al centro. Usato l'ordine delle operazioni del controllo e arrotondato verso l'esterno il solo filtro di preselezione, con asserzione per i punti centrali riusciti. [Due righe di intervalli diverse](../goal_sections1/contraction/screen.diff), stessi verdetti diretti e stessi 51 candidati. La prova comprende la verifica contro volume.measures a intervallo nullo con tensori anisotropi. 8,31 s e 75.548 KiB su un core locale per le tre basi.

## Metrica comune e conflitti fra coppie

[Selezione](compress/compatible.py) e [lanciatore](compress/check.sh). In una directory separata con i file di [program.sha256](compress/program.sha256), copiare stars.py dalla directory goal_crm1, mantenere il percorso relativo degli altri sorgenti e controllare le firme dei tre casi continui. La directory di prova è goal_reconcile1, sorella delle campagne. Lanciare `nice -n19 bash check.sh goal_sections1 goal_crm2-2` o specificare l'altra base salvata. Sono elaborazioni offline dei dati con firme verificate. Per l'evento 1 di CRM-HL la tabella delle posizioni candidate proviene dal confronto già eseguito.

Per una contrazione dei punti a e b, definire il tensore comune esterno come (A+B+|A−B|)/2 dove il modulo opera sugli autovalori della differenza simmetrica. Per costruzione il risultato domina entrambi i tensori in ogni direzione. Confermarlo numericamente, esigere che ogni copia esterna dello stesso punto abbia lo stesso tensore e applicare nella metrica BL della rispettiva fila la differenza dal valore nodale originale, come in RowMetric::At. Ripetere i controlli diretti e scartare qualsiasi peggioramento di forma, lunghezza o conteggi sui due lati. Preferire le riduzioni di rifiuti prima delle riduzioni del numero di celle. Se le due stelle di una proposta contengono una cella già impegnata, lasciare la proposta fuori dall'insieme.

| Ricostruzione | Coppie iniziali | Posizioni candidate | Dopo la metrica comune | Stelle disgiunte | Tetraedri eliminabili | Riduzione strict | Riduzione dei difetti di forma |
|---|---:|---:|---:|---:|---:|---:|---:|
| [CRM-HL E1](../goal_sections1/goal_crm2-1/compatible.csv) | 333 | 51 | 39 | 35 | 191 | 0 | 0 |
| [CRM-HL E2](../goal_sections1/goal_crm2-2/compatible.csv) | 270 | 23 | 15 | 15 | 87 | 2 | 0 |

In E1 fra i 12 rifiuti aggiuntivi, nove dipendono dall'esterno e tre dal BL. In E2 sono tre e cinque. Una delle 35 proposte del primo evento coinvolge due processi. La contrazione è possibile e consente di gestire la compressione con una sola posizione fisica e un solo tensore esterno. Il beneficio sui difetti gravi è nullo su queste basi. Si tratta di una selezione offline su cavità reali, senza modifiche alla mesh del solver. La prova trasferisce gli incrementi normali su due piani distinti fino al livello finale, senza persistenza delle colonne nel nuovo evento.

Il [prototipo di fusione](terminal/README.md) verifica la compatibilità delle stelle in MPI e può installare un solo sito per due colonne a uguale stazione finale. È una prova privata da confrontare con i verdetti indipendenti. La [prova di redistribuzione](smooth/README.md) usa gli stessi sensori di 690192 e mantiene i vincoli fisici del raccordo. Entrambe richiedono un controllo successivo sul ciclo completo.

Su [690235](smooth/README.md) il miglioramento a quota vincolata riduce le forme gravi da 1.490 a 507 e da 33.856 a 17.439, rispettivamente nelle stelle M6 e CRM-HL. La lunghezza massima esterna di CRM-HL rimane 73,055. Mantenere separati i dati sul sottoinsieme pre-H8 e il confronto sulle mesh complete.

## Verifica su quattro eventi con raccordo MPI

[690239](terminal/README.md) supera H9 su M6 e sul primo evento HLPW5. Sulla medesima ricostruzione a freddo in tutti e tre gli eventi aumenta il numero di difetti di forma. Il raccordo del secondo evento HLPW5 fallisce. [690260](isolated/README.md) verifica le frontiere orientate, le posizioni e i conteggi dei tre esiti e localizza i conflitti dell'altro nella zona del bordo d'uscita esterno. Il [limite di apertura](support/README.md) usa gli arresti durante la crescita. La [prova di cavità](interface/README.md) riguarda il degrado esterno successivo.
