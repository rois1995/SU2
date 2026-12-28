# HLPW5 e memoria dello strato limite

## Criterio di fattibilità, prima del codice

Sul caso HLPW5 del job 688889 sono registrati 394.194 triangoli, 198.478 vertici di parete, 24.266.334 tetraedri estrusi e 3.020.898 tetraedri nella base. La somma dei picchi riportata dal solver su 20 rank è 158.157.467.648 byte. Si tratta di una prova diagnostica storica oltre i 19.073 MiB disponibili per la validazione.

A parità di elementi, anche con sei soli rank, ci sono due ostacoli distinti. Con il layout a 64 bit previsto, 152 byte per BLExtrudedTet, un vettore intero per processo richiede 21.106 MiB complessivi, senza contare la capacità inutilizzata. Con 408 byte per OwnedCell, la partizione di H8 che copia le righe del volume prima di cancellarle richiede da sola 21.235 MiB. Entrambi i conti escludono gli indici e le altre strutture. Per questo la memoria in H6–H9 è parte della fattibilità del 3D. Lo studio generale delle prestazioni resta successivo al 2D.

## Verifica dei sorgenti su c6f103cf64

1. ExtrudeAndStitchBLMultiLayer produce lo stesso fronte globale su ogni rank. La numerazione deriva dall'ordine strato, triangolo e tetraedro. Anche l'inserzione interna per H9 avanza gli ID globali. La funzione materializza tutti i tetraedri, una mappa globale punto-colonna e i puntatori per triangolo, poi inserisce solo le celle di local_wall_tris. NativeRemeshRun usa il vettore esclusivamente per il conteggio. Le API d'estrusione separata e le chiamate dirette devono poter conservare il vettore. Risultato atteso per il percorso integrato, una sola materializzazione delle celle sul proprietario in una mappa privata, con il conteggio globale invariato. Si possono risalire i tre indici di colonna direttamente dalle due terne del prisma, anche al termine della colonna. Il punto aggiuntivo H9 deve conservare il sensore di riserva e non appartenere a una colonna.
2. In H8 separare solo le celle esterne con i nodi di std::map e ricomporre senza duplicare il volume. Mantenere protezione per ID, ricostruzione delle coordinate, tensori metrici, parametri di parete, positività, transazione e scarti collettivi. Il massimo di ID e l'ordine di visita sono quelli della mappa originale. L'operazione non autorizza la pubblicazione parziale se due ID coincidono.
3. Directory::Build è usato una sola volta come controllo finale in Mode S BL. Non ci sono lookup né altre operazioni sul risultato. Il commento del chiamante parla di conformità, ma in assenza di parametri e notifiche il codice verifica chiave e ID, quattro vertici distinti, orientazione positiva, unicità di ogni cella fra rank e coordinate identiche per ogni ID di punto. Non dimostra le incidenze di tutte le facce. Per il controllo singolo bastano validazione locale, ID di cella ordinati per confronto sul rank di destinazione e una coordinata distinta per vertice locale, con la stessa regola di uguaglianza. Riutilizzare i predicati, gli scambi a blocchi e il voto esistenti. Conservare Directory::Build completo per ogni altro chiamante.
4. La validazione richiede confronto a 1, 2 e 4 rank con e senza elenco globale, inclusi ID, sensori, facce laterali, coordinate e protezione. Confrontare l'esito con Directory::Build anche su duplicati, coordinate diverse e orientazione errata. Eseguire i controlli di annullamento al secondo strato e le prove integrate sugli stessi input. Tenere separati H9, qualità finale e certificazione delle distanze. Verificare che gli output di riferimento M6 restino identici. L'entità della riduzione sul caso reale va misurata, le stime non sono un esito positivo.

## Pubblicazione locale e verifica distribuita

In Mode S ogni processo continua a numerare tutti i tetraedri nell'ordine stabilito. Il proprietario del triangolo scrive le sue sole celle in una transazione privata. I sensori e le etichette delle facce laterali derivano dalle tre colonne del prisma. Un byte per triangolo identifica le colonne interamente ferme, necessarie al recupero dell'altezza H9. La prima [compilazione](stream1/build.log) aveva ancora un riferimento alla vecchia lista in questa ricerca. Il [secondo build](stream2/build.log) include il controllo sull'emissione effettiva.

H8 sposta i nodi della mappa del volume esterno e ne verifica la riunione senza collisioni con la zona protetta. Tutti i processi partecipano alla propagazione metrica anche quando il volume esterno locale è vuoto. Il controllo finale conserva la convalida su ogni riga e distribuisce gli ID delle celle e le coordinate dei vertici per verificare l'unicità e la coerenza senza una stella residente per ogni vertice.

[Il solver e i test](stream2/runtime.sha256) corrispondono ai [sei sorgenti](stream2/pins.sha256). I [15 casi CAD](stream2/pairs.log) hanno superato 1.060 asserzioni. Nel [job 689396](stream2/account.log), le prove mirate a [uno](stream2/memory-1.log), [due](stream2/memory-2.log) e [quattro processi](stream2/memory-4.log) verificano l'identità delle righe serializzate e la protezione, H9 con punto interno, i triangoli su piano di simmetria, l'annullamento al secondo strato e il comportamento del controllo con celle duplicate, invertite, vertici ripetuti o discordanti e memoria insufficiente. Gli undici casi NativeLocalBL3D sono riusciti in seriale e a due rank. Rimane aperto il [test storico sullo scambio di diagonale a quattro rank](restart.md).

Le prove dirette confrontano due opzioni dello stesso emettitore. Per escludere errori comuni occorre confrontare gli output completi con quelli precedenti. Il [registro di pulizia](dedup11.log) conserva gli hash dei cinque duplicati della prova isolata M6 di riferimento. Dopo il collegamento ai file identici della prova continua sono stati riverificati entrambi i manifesti.

## Confronto NativeMapped a sei processi

[689397](mapped2/account.log), solver 40a1636a4611 su 6f7227ccb6. [Confronto con 689390](mapped2/identical.log) riuscito sui dieci file, inclusi i due VTU, le due basi v2, mesh, riferimenti e soluzioni. [Controllo del volume e dei campi](mapped2/check.log) su 20/500/500 iterazioni, altezza H9 rispettata su 14.329 e 19.531 facce.

| Misura | 689390 | 689397 |
|---|---:|---:|
| Somma dei picchi dei rank alla fine del primo remeshing, MiB | 7.745,86 | 7.042,34 |
| Alla fine del secondo remeshing, MiB | 11.894,91 | 11.317,13 |
| Picchi osservati alle frontiere temporizzate dell'intero caso, MiB | 14.428,06 | 14.783,16 |
| Massimo tempo di remeshing, primo evento, s | 134,094 | 145,927 |
| Massimo tempo di remeshing, secondo evento, s | 159,776 | 161,230 |
| Job completo, s | 1.267 | 1.301 |

I massimi di processo sono cumulativi. Il risparmio fino al termine del remeshing non determina il massimo successivo durante la ricostruzione CFD e il trasferimento. La misura del job è aumentata del 2,46%. Il confronto non dimostra un'accelerazione. [Copie ritirate](dedup12.log) per 770.233.726 byte, con verifica ripetuta dei tre manifesti di uscita.
