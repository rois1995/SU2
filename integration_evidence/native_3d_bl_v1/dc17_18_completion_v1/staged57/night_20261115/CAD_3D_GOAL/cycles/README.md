# Due eventi con il CAD originale

## R4, integrazione di 917884d1bd

690043 esegue il solver verificato in 690042 con il file M6 del controllo originale 10°. Il secondo adattamento richiede il campo metrico e tutti i campioni della legge di parete, oltre alla soluzione. Su M6 il VTU fornisce y⁺ e il tensore, con i controlli di 689375 da ripetere sul nuovo stato. Su CRM-HL l'uscita voluta è il restart esteso. Il file di 689406 contiene già le sei componenti e Y_Plus. CFlowOutput::LoadSurfaceData sovrascrive il singolo valore del nodo. PopulateBLWallH0Samples in CSinglezoneDriver usa invece un valore per ogni occorrenza sui marker, e quando necessario ricostruisce la quota da viscosità, densità, normale e velocità del vicino. Occorre salvare la sequenza XYZ,h₀ di ogni proprietario prima della raccolta, inclusi i duplicati. La partizione a sei processi e l'ordine dei campioni entrano nella prova da disco.

Per il primo ciclo completo STEP usare una copia strumentata di CNativeRemesher3D e CNativeLocalBL3D. Si riusano il collegamento e le funzioni del controllo H8. Stessi oggetti CFD, driver e trasferimento, stessi parametri di prefix1 tranne il tetto di memoria del job assegnato da CFDHub. In RunWorkers salvare le quote. Conservare autorità, input composto prima di ciascun passaggio di superficie e basi pre-BL. In ApplyBLTransition, RecombineBLRows e RunLocalBL misurare la forma e le lunghezze a entrambe le estremità del trattamento, contando una volta ogni ID. Gli osservatori non devono decidere sulla costruzione. Confrontare con i totali stampati dal solver. Tenere distinti esecuzione, CAD, H9, qualità, trasferimento, continuità e ripetibilità. Una build di misura non sostituisce la ripetizione del solver finale.

Per il controllo da disco di M6 usare gli ingressi del primo evento, tutti e sei i campi e il tensore del VTU, verificando i limiti di applicazione della legge usata per y⁺. La prova in un processo MPI nuovo controlla provenienza della base, coordinate e valori esatti nel solver, confronto dei quattro file finali e corrispondenza delle misure di riga. I conteggi dopo la ricombinazione riguardano il solo BL. L'esterno richiede la verifica su dati completi con i tensori della transizione.

## ONERA M6 IGES, 690043, qualità finale fallita

[Configurazione](../goal_iges1/run.cfg) con ADAP_GEOM_ANGLE 10°, incidenza 3,06°, Mach 0,8395, Re 11,72 milioni e ADAP_ANGLE 60°. [Solver](../goal_build5/runtime.sha256) senza osservatori aggiunti, sei processi su ag1, un thread ciascuno, 12 GiB richiesti per slot. SU2_CFD ritorna 0. [Il controllore](../goal_iges1/check.time) ritorna 1 sulla qualità BL al termine delle 1.020 iterazioni. I dati dei due eventi consentono di provare il percorso CFD anche se le mesh restano provvisorie. Nessun aggiornamento dei riferimenti di accettazione.

| [Controllo](../goal_iges1/check.log) | Primo | Secondo |
|---|---:|---:|
| Base senza strati, punti e tet | 39.446 e 213.930 | 168.763 e 982.038 |
| Provenienza | mesh iniziale | memoria, P1 su 39.446 punti, 0 ripieghi |
| Tracce nella versione 18 | 698 | 709 |
| Superfici IGES coperte, certificato continuo | 8/8 superato | 8/8 superato |
| Massimo mesh → CAD e campionato CAD → mesh, mm | 0,0965485 e 0,0957762 | 0,087861 e 0,0865983 |
| Tasselli della verifica continua | 33.707 | 33.694 |
| Intervallo h₀ da y⁺, µm | 1,5397–9,1713 | 1,5943–50 |
| Facce H9 valide e rapporto altezza/obiettivo | 15.508 su 15.508, 0,914634–1,079987 | 20.887 su 20.887, 0,914634–1,07998 |
| Colonne, livelli min / p10 / mediana / p90 / max | 7.872, 20 / 29 / 36 / 38 / 39 | 10.563, 15 / 22 / 26 / 36 / 39 |
| Frazione di spessore min / p10 / mediana | 0,614118 / 0,971140 / 1 | 0,324133 / 0,966581 / 1 |
| Arresti validità / collisione | 5 / 3 | 123 / 1 |
| Punti aggiunti fra due livelli | 16.481 | 64.112 |
| Tet BL sostituiti → inseriti | 166.284 → 287.636 | 575.688 → 1.024.032 |
| **Tet BL respinti prima → dopo** | **151.510 → 20.314** | **512.203 → 37.211** |
| Totale BL finale, privi di misura | 1.760.538, 0 | 2.222.464, 0 |
| Punti e tet finali con il volume esterno | 337.236 e 1.998.249 | 534.062 e 3.222.489 |
| Minimo volume numerico, m³ | 5,92005e−15 | 4,57913e−15 |
| Densità ed energia interna volumetrica minime al restart | 0,55481 e 114.703 | 0,43043 e 87.011 |
| Iterazioni CFD successive | 500 | 500 |

La soglia è 0,1 mm. Il massimo inverso campionato da solo non certifica la copertura. Il [log](../goal_iges1/run.log) riporta i due verdetti continui e zero fallimenti o zone irrisolte. Lo spessore richiesto è 10 mm con g = 1,2. Il minimo realizzato del secondo evento corrisponde a circa 3,24 mm. La prima altezza soddisfa H9 anche lì. Serve una verifica della terminazione e della transizione. Il numero di punti è rispettivamente −32,55% e +6,81% rispetto alla complessità nominale 500.000. La seconda previsione vale 500.490 con α = 0,43323, contributo BL 333.189 ed esterno stimato 167.301. La ricombinazione introduce 64.112 punti oltre la previsione per colonne. La parte esterna e la discretizzazione delle colonne compensano parte dello scarto.

Il primo scarto dal requisito di qualità del controllo è 20.314 contro zero. La ricombinazione può risolvere le diagonali di coppie complete. Restano vincoli già violati sulle sezioni e celle di terminazione. [La ricostruzione distinta per causa](../panels/README.md) riguarda basi diverse e non attribuisce conteggi a questi due eventi. Mancano ancora prova esterna q/J/L, certificazione indipendente di orientamento esatto, contatti e conformità finale, verifica passo per passo della crescita, ripartenza e ripetibilità di questa coppia.

[Trasferimento](../goal_iges1/transfer.csv) senza stati inammissibili. Scarto relativo finale massimo fra massa, tre componenti della quantità di moto ed energia 5,276e−16 e 1,962e−16. I limiti applicati a 4.623 e 6.943 valori di Nu_Tilde portano a 4,321e−16 e 4,481e−11 sul corrispondente integrale. [Storia](../goal_iges1/history.csv) di 20, 500 e 500 passi con log₁₀ RMS della densità a fine blocco −1,95917, −2,92430 e −4,40318. Non si deduce una differenza aerodinamica da questi residui.

[Scheda risorse](../goal_iges1/resources.csv) ricostruibile dalla radice di questa cartella con `python3 -B resources.py ../goal_iges1`. I tempi per processo di sostituzione includono inizializzazione, geometria e trasferimento. Le somme dei massimi residenti ai confini di fase sono cumulative. Il massimo finale da time sui sei processi vale 17.552,04 MiB. [Firme](../goal_iges1/payloads.sha256) verificate su CFDHub, prebl.bin identico al primo native_bl_base. [Ricevuta](../goal_iges1/receipt.list) verificata anche dopo la copia locale dei registri.

## CRM-HL, avvio di 690061

[Configurazione](../goal_crm1/run.cfg) del caso locale a 6° e Re 5,9 milioni. Unica differenza da [689406](../../HLPW5_CAD8/cad9/prefix1/run.cfg) per la memoria complessiva dello studio su cluster, portata a 196.608 MiB. Conservati FGMRES 20, ILU, i criteri per marker e la crescita 1,20 su 4 in, h₀ da 0,0005 a 0,02 in da y⁺. [Osservatore](../goal_crm1/observe.py) sulle copie di due unità di compilazione verificate di 917884d1bd, [binario e vincoli](../goal_crm1/inputs.sha256), [prova del lettore](../goal_crm1/fixture.log). La verifica dei risultati richiede i conteggi finali separati per forma e lunghezza sulle due parti del volume. Il numero di iterazioni configurato è utile per verificare la catena operativa. Non costituisce una prova di convergenza aerodinamica.
