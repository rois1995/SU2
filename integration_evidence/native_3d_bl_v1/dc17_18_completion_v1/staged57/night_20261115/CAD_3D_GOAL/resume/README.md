# Ripresa del secondo evento CRM-HL dopo 690061

Il primo adattamento di 690061 ha pubblicato i file e completato un passo CFD. Il secondo ha certificato lo STEP e poi ha esaurito i 5.400 s prima di sostituire la mesh. Questo esperimento privato consente di controllare l'effetto sul trasferimento della maglia da 31.153.885 elementi, senza ripetere il primo adattamento. La prova richiede prima il confronto a parità di triangolo dell'[indice spaziale](../nearest/README.md). Non fornisce la ripetibilità del ciclo o l'identità di un secondo restart mai scritto.

In una cartella vuota sullo stesso livello del job originale copiare [crm-disk](../cycles/crm-disk/), [replay_m6.py](../../HLPW5_CAD8/replay_m6.py), build_h8.py, capcheck.py, check.py, stars.py e supports.py da [goal_crm1](../goal_crm1/), transform.py e bucket.inc da [nearest](../nearest/), work.py, reuse.inc, prepare.py e parent.sha256 da questa cartella. Verificare il manifesto del test completo, eseguire `python3 -B prepare.py` e verificare il [nuovo manifesto](disk.sha256). Solo su CFDHub, con la build 690042 e il job padre concluso, eseguire `bash isolate.sh` e sottomettere disk.sge da replay. Nessuna modifica alle directory del solver o del caso originale.

La configurazione conserva la seconda voce delle quattro liste di adattamento e attiva la ripartenza. Il driver di prova ripristina i sei campi e la metrica alle coordinate identiche del restart e l'intera lista ordinata delle altezze per processo. L'obiettivo è la stessa base prima dell'estrusione, le stesse scelte su H9, colonne, tetraedri e chiusura esterna, la certificazione di tutte le 27 superfici e il rispetto del tempo. Controllare separatamente il trasferimento, il volume di tutte le celle, lo stato termodinamico e il passo CFD. Il controllo finale continua a segnalare il fallimento di qualità qualora rimangano celle fuori soglia. Restano necessari i due eventi consecutivi e la loro verifica indipendente su una versione ammissibile.

## R4 dopo 690083

Limite osservato sulla ricerca dei triangoli, 64,80 s contro i 428,50 s da recuperare. La prova in avanti con il proiettore originale costa 477,08 s. Alle proiezioni ripetute della costruzione si aggiungono 973,85 s complessivi di tentativi di riparazione sul processo 2, di cui 828,84 s senza modifica. Visti gli usi di ProjectOnSpecificFace, ProjectOnFaceWithGuess, ProjectLocal con e senza normale, CADProjectOnFace, i due percorsi CADPatch, i controlli in MeasureWall per campioni di costruzione e per il certificato, CellInBall, la classificazione dei trimming, coverage::Prove e le prove CAD7E, CADRadius e CAD9Coverage.

La prova ripresa usa l'indice verificato e le seguenti esclusioni di lavoro ridondante. Ogni campione continua a essere esaminato. La faccia suggerita è sottoposta allo stesso filtro della scatola delle altre facce quando è obbligatorio il trimming. Una diagonale parametrica con estremi tridimensionali distanti più del diametro della sfera esclude già l'inclusione dell'intera scatola OCCT nella sfera. In tal caso la cella resta da provare in copertura continua. Non si può ottenere un PASS con questa esclusione. La proiezione mantiene la scelta attuale dei minimi e riusa solo la coppia UV della costosa chiamata ValueOfUV in caso di identità esatta del modello, faccia e coordinate. Restano da calcolare il trimming, le distanze, i confronti con Newton e le derivate richieste. Una copia privata controlla chiamate ripetute contro OCCT e registra il lavoro per processo. Qualunque disaccordo, modifica alle decisioni della seconda base o ai conteggi dei certificati va investigato prima di integrare.

## 690085, ripartenza privata sulla base di 690061

[Programma](../goal_resume1/replay/start.sha256), [ingressi](../goal_resume1/replay/input.sha256), [risultati](../goal_resume1/replay/results.sha256), [SGE](../goal_resume1/replay/account.log), [misure per fase](../goal_resume1/replay/resources.csv). Compilazione 121,35 s. Ripresa su ag1, sei processi, 32 GiB per processo richiesti, 5.094 s SGE. Il codice di uscita di SU2_CFD è zero. Il controllo finale termina con codice 1 alla verifica del numero di celle. [Log della verifica](../goal_resume1/replay/check.log) e [punto del rifiuto](../goal_resume1/replay/check.time). Il filtro iniziale di 64 MiB sulla raccolta locale aveva escluso surface_adap_00001.csv, di 87.024.322 byte. Copiato separatamente nella cartella locale checkpoints/goal_resume1/replay e verificato con tutte le altre ricevute. Nessun rilancio.

| Misura, stesso evento | 690061 in memoria | 690085 da disco |
|---|---:|---:|
| Proiezione sulla base, s | 76,02 | 109,03 |
| Preparazione prima degli strati, s | 3.932,71 | 1.901,21 |
| Crescita, s | 303,20 | 239,31 |
| Esterno H8 e ricostruzione delle file, s | 133,94 | 139,52 |
| Parametri di superficie, s | 93,74 | 97,22 |
| Certificazione continua, s | 1.181,73 | 942,31 |
| Massimo nativo, s | 5.828,50, rifiuto | 3.534,50 |
| H9 | 255.987 su 255.987 | 255.987 su 255.987 |
| Arresti per validità, collisione, spessore | 1.322, 104, 126.875 | 1.136, 105, 127.060 |
| Tetraedri BL dopo le coppie | 27.413.267 | 27.415.015 |
| Fuori soglia BL | 460.882 | 463.902 |
| Esterni, totale | 3.740.618 | 3.763.954 |
| Tetraedri complessivi | 31.153.885 | 31.178.969 |

Il [confronto per processo](../goal_resume1/replay/compare.log) si ripete con `python3 -B resume/compare.py goal_crm1 goal_resume1/replay` da CAD_3D_GOAL. Le sei sequenze dei campioni coincidono con il riferimento, una per processo. Coordinate e sei campi dei 3.713.294 punti coincidono in ingresso. P1 su 475.608 punti, nessun ripiego. Corrispondono i contatori delle 2.146 passate, delle 26 riparazioni di zona e delle richieste di intervento su due pannelli e quattro zone inverse. Stesse 387.271 proiezioni nelle riparazioni. I 973,85 s cumulati sul processo più costoso scendono a 253,91 s. Il riuso delle coordinate parametriche registra 1.568.798 successi su 7.343.253 richieste. Ogni 257 successi si ricalcola il risultato con OCCT, 6.107 corrispondenze esatte. Si escludono subito 6.145.165 palle troppo piccole e si tentano 14.679 verifiche di inclusione. Il campionamento di controllo non dimostra l'identità di tutte le possibili risposte. Sono diversi anche driver, carico, strumentazione e origine della base. Il risparmio osservato non è attribuibile in blocco a un singolo intervento.

Identica l'intera base serializzata, SHA256 `c2b9d9b9940ce706eb5448106bdc7d210549df5c07c820328543ec95a0b1102e`, 606.582 punti, 3.294.311 tetraedri, 5.095 tracce. Identici i 24 campi del certificato senza il tempo, su tutte le 27 facce STEP, con zero fallimenti e zero zone indeterminate in entrambi i versi. Massimi campionati 0,0433295 in verso CAD e 0,0455824 in verso mesh, con 865.537 tessere. Il confronto con la tolleranza è locale per marker. La riga globale riporta anche il minimo delle tolleranze, 0,005 in.

### Fallimento di identità e qualità

Stessi riepiloghi di costruzione delle direzioni, prime quattro partenze e due ritentativi riportati. Al terzo strato il tetraedro proposto 4065432 ha rapporto 0,0494968 e orientamento non positivo in entrambi i log. Viene respinto. Prima divergenza nei campi di crescita registrati, rapporto di spessore minimo da 0,0680091 a 0,0113298, decile inferiore da 0,968131 a 0,968382. Invariati minimo, decili e mediana degli strati 1, 23, 31, 36, 41. Il peggioramento nel minimo rappresenta un rischio di copertura locale anche se la prima quota supera H9. Restano 15 campi diversi. Il numero di celle cresce di 1.748 all'interno e 23.336 nell'esterno. In 690085 la ricostruzione delle file riduce gli scarti da 5.216.555 a 463.902, nessuna cella priva di misura. La prova non raccoglie la distribuzione separata q/J e L di questo nuovo volume. Per le misure complete sul controllo vedere [690061](../goal_crm1/distribution-2.csv).

I [17 confronti dei blocchi compilati](sections.log) coincidono tolti gli indirizzi di collegamento. Il controllo non mostra lo stato numerico degli operandi. La [verifica sullo stesso pre-BL](../anchors/README.md) serve a separare il calcolo del piano di crescita dall'aggiornamento delle posizioni. Le varianti della continuazione rimangono private. Nessun risultato del ciclo originale viene sostituito.

### Trasferimento e prosecuzione

Su 5.140.360 punti, obiettivo nominale 4 milioni, la [sostituzione](../goal_resume1/replay/run.log) richiede 928,93 s, dei quali 827,66 s per trasferire la soluzione da 22.422.750 celle. 490.524.978 coppie sovrapposte, variazione relativa di volume −2,328·10⁻¹². Nessuno stato non ammissibile allo stadio 1. Azzerata la quantità di moto sui 128.301 nodi no-slip con ridistribuzione conservativa. [Variazioni relative degli integrali](../goal_resume1/replay/transfer.csv) al più 1,486·10⁻¹⁶ per il flusso. Limitati 41.926 valori di Nu_Tilde, variazione 5,589·10⁻¹⁶. Densità minima sul restart 0,00510387, energia interna per volume minima 1.041,53. Un [passo CFD](../goal_resume1/replay/history.csv), log RMS di densità −1,12278691. Dimostra la prosecuzione, senza alcuna conclusione sulla convergenza aerodinamica.

I picchi residenti cumulativi sommati sono 41.281,07 MiB all'inizio, 104.413,72 MiB al termine del remesher, 120.694,29 MiB al ritorno della geometria e 176.566,05 MiB alla sostituzione e all'uscita. Il modello del remesher stima 31.208,76 MiB. Le previsioni del trasferimento per il processo più impegnato sono 12.890 MiB per i dati residenti e la copertura e 23.978 MiB per le importazioni. I massimi cumulativi non misurano il costo esclusivo delle sole matrici o dei vettori. SGE rileva 171,979 GiB di picco virtuale. Copertura dei timer nativi almeno 99,9055 %. Il tempo nativo sommato dei sei processi è 21.203,48 s. Il massimo di evento e il tempo della sostituzione sono distinti.

Il [controllo aggiuntivo](../publication/continued/actual.py) misura i file prodotti mantenendo il riferimento di 31.153.885 tetraedri per l'identità. Mancano ancora ripetibilità sulla stessa versione, qualità e qualifica integrata dei due eventi.
