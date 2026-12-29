# Confronto delle misure di qualità su 689938

R3 e verifica dei sorgenti del 29 dicembre, 78c4e5aaae. Uscita 2 del controllo indipendente con 3.131.817 celle respinte e 3.131.820 dal codice C++. Il primo scarto compare al tetraedro 5.560.232. La parete locale ha i vertici 257963, 260081 e 260783, h₀ di 0,0013571434 in su tutti e tre, spessore di progetto 4 in e 35 strati. In rows il margine è 0,9998073687708332 e la lunghezza 1,0701537352647956. La prima ipotesi è la cancellazione nella somma alternata del determinante del tensore medio. Una variazione di poche decisioni non spiega il fallimento della crescita.

La prova legge step.cpp, row.inc, CNativeMesh3D.hpp, CNativeLocalBL3D.hpp e CNativeLocalCore3DMeasures.cpp delle rispettive versioni. Ricostruisce le colonne, le etichette delle suddivisioni, i sensori della parete e le correzioni sui punti di interfaccia. Riusa la funzione RowField e il calcolo locale originale di forma e lunghezza. Il suo elenco di scarti deve coincidere con quello dei sei processi comprese le categorie. La seconda versione sostituisce solo il calcolo del determinante con tre pivot LDLᵀ. Per ogni tetraedro, le tre decisioni separate devono coincidere con la misura indipendente in volume.py. Le tabelle precedenti devono essere identiche. Registrare tutte le differenze e non cambiare né gli input né i criteri. I dati dei marcatori e delle regioni sono letti separatamente da [regions.py](../qualified_steps/regions.py).

R4. L'espansione diretta in NodalShape alimenta le mosse locali di Mesh e NodalMargin, usato dalla prova. Il verificatore generale SU2Native3D::Measure usa già una fattorizzazione in precisione estesa. PositiveTensor in CNativeLocalCore3DCaps verifica le proposte di interpolazione e TensorDetSqrt in CNativeLocalBL3D integra la densità della metrica della base. Non sono chiamati dal controllo sulle righe e non vengono alterati. Prima di intervenire sul codice condiviso occorre distinguere un difetto di NodalShape da quello del lettore e verificare quanto cambia su dati reali.

## 689949, uscita 0

[Confronto](../goal_recount1/verify.log) su tutti i 17.068.353 tetraedri, inclusi i cinque punti aggiunti in prima riga. L'elenco originale di 3.131.820 scarti è riprodotto esattamente. Le cinque differenze nel calcolo diretto riguardano il solo determinante. Su 5.560.232 J passa da 0,04999036844 a 0,05003112239 (indipendente 0,05003112239). Su 5.569.153 e 6.046.324 q risulta superiore a 0,2. Nel verso opposto, su 5.569.151 q scende sotto 0,2 e su 5.648.017 J sotto 0,05, entrambi già respinti dall'altro indice. La versione fattorizzata riproduce le tre decisioni indipendenti su ogni cella. Nessuna modifica alle celle, agli ingressi o ai limiti. Le firme di [parete, strati e qualità](../goal_recount1/checks.sha256) coincidono con le [tre tabelle iniziali](../goal_qualified1/region.sha256). Era un problema aritmetico del calcolo di forma, non un errore di mappatura della fixture. La crescita rimane respinta con 3.131.817 celle difettose. Il binario 78c4e5aaae usa ancora il determinante diretto.

### Riscontri regionali e fisici

I [dati per marker](../goal_recount1/regions.log) usano i tre ID del triangolo per collegare le tabelle alla geometria. Le colonne sui confini sono contate per ogni marker adiacente. Le aree sono misurate sulla triangolazione in pollici quadrati. Le tre colonne dei superamenti di lunghezza contano triangoli con almeno un lato oltre 1,8 alla parete, allo spostamento finale con la metrica di parete e sul fronte con la metrica comune ai due volumi. La colonna successiva conta i triangoli con almeno un tetraedro difettoso nella pila.

| Marker | Triangoli | Area in² | Parete | Spostati | Fronte | Pile | Tetraedri fuori soglia | Colonne sotto il 90% di T |
|---|---:|---:|---:|---:|---:|---:|---:|---:|
| Fuselage | 66.404 | 825.530,80 | 38 | 1.545 | 4.528 | 14.276 | 755.861 | 1.272 |
| WingLower | 47.454 | 268.347,87 | 64 | 8.566 | 10.228 | 23.533 | 1.054.754 | 1.419 |
| WingUpper | 48.724 | 266.754,80 | 44 | 9.191 | 10.922 | 26.838 | 1.191.463 | 1.699 |
| WingTEIB | 642 | 63,34 | 0 | 637 | 641 | 642 | 30.417 | 30 |
| WingTEOB | 1.657 | 164,57 | 0 | 1.647 | 1.653 | 1.655 | 84.467 | 233 |
| WingTip | 3.768 | 904,01 | 0 | 15 | 206 | 1.049 | 14.855 | 581 |
| Totale distinto | 168.649 | 1.361.765,40 | 146 | 21.601 | 28.178 | 67.993 | 3.131.817 | 4.510 |

I 13 campioni di 689651 ricadono ora su sei triangoli distinti, 44,93 in². Le 16 colonne raggiungono almeno 0,97914 T. Nessuno dei sei triangoli supera la lunghezza in superficie o sul fronte. Una pila ha ancora sei tetraedri fuori soglia. Allargando al tratto netto della curva 70 si ottengono 61 triangoli, 521,99 in², 15 pile con difetti e 4 colonne su 109 sotto 0,9 T. Il minimo è 0,324 T. La tip e i due bordi d'uscita meritano attenzione anche a fronte della loro area ridotta. Nessuna inferenza sulle forze aerodinamiche.

Sulla prima riga il conto è di 84.462 celle difettose, 75.477 per lunghezza. Con normale metrica unitaria e angolo retto il margine per la componente tangenziale della diagonale vale √(1,8²−1) ≈ 1,497. Fra questa taglia e 1,8 ci sono 30.961 pannelli e 74.221 tetraedri troppo lunghi nella prima fila. Nelle zone lisce sono 69.182. È una stima del meccanismo, senza imporre una soglia aggiuntiva. Per giudicare le celle si misura ogni spigolo P1. L'area superficiale nella metrica al baricentro equivale a circa 134.708 triangoli equilateri unitari. Vi è più spazio per ridistribuire la densità sulla fusoliera (rapporto 1,83) e sulla tip (6,04, con vincoli geometrici) che sulle due grandi superfici dell'ala (1,005 e 0,995).

Su 4.164 la colonna 226333 arriva allo strato 3 contro i 35 delle due vicine. T richiesto localmente è già 0,00463538 in per campo costante ed effettivo, contro 3,95049 e 4 in. L'altezza iniziale vale 0,00133271 in, vicina a 0,00133157 e 0,00132506 in. Il salto di T appare già nel piano 689929 e non deriva dal controllo delle collisioni. La colonna entra nella cella 6.174.284, L di 661,11 e J di 3,85×10⁻⁶, e nella 4.202.697 esterna, L di 1.334,26 prima e dopo H8. In esame la stima di curvatura nel punto sulla simmetria con due soli pannelli incidenti.
