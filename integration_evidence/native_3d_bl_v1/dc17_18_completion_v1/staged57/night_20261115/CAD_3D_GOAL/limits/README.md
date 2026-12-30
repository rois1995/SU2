# Prima altezza e possibilità di correggere la forma

R4 del 30 dicembre, 46f2c8cd62. Il test [690079](../slabs/README.md) dà limiti superiori di forma per il tetraedro sulla parete. Rileggere i campi memorizzati delle due prove originarie e delle due prove con nuova chiusura del ventaglio. Usare anche le basi dei cicli reali. Confrontare i vincoli di mobilità del riferimento di partenza e la partizione per ruolo sullo stesso STEP. La prima verifica è il recupero del conteggio su 690032, compresi i 78 lati. Le scelte di H9, RowMetric, ConstrainNormal, ApplyBLTransition, il sensore medio e l'elenco degli apici possibili sono gli stessi della prova sulle sezioni. Se una colonna termina alla prima sezione, il suo incremento esterno non è deducibile dalla sola base. Separare tutti i pannelli che la toccano. Le altre colonne portano il sensore di parete e il passo analitico imposto lungo la normale a metà avanzamento.

Se un triangolo resta incompatibile per tutti e sette i tensori dell'apice, un moto dell'apice a parità di sensore e normale non basta. Distinguere i casi bloccati per taglia, angolo o area, la ripartizione fisica, la distanza tra estremi fissi e la possibilità di ricostruire le superfici. Confrontare anche il limite nel piano originario come analisi di sensibilità. Questo confronto non modifica la metrica d'accettazione. La verifica d'insieme dei tetraedri resta quella della singola prova.

## 30 dicembre, 09:50 CET

[Calcolo](capacity.py), [dipendenze](deps.sha256), [log](joined.log), [tempo](joined.time) e [firme](results.sha256). Riprodurre nella cartella di questa prova con `bash trial.sh "$G" m6 hlp` usando il percorso assoluto dell'evidenza, gli ingressi sotto checkpoints/ organizzati per job e un solo processo sotto agent-cpu a priorità 19. Il lettore riconosce le due esecuzioni complete solo quando sono presenti i rispettivi checkpoint. Per 690113 prebl-1 e prebl-2 sono i due native_bl_base. I confronti delle tre tabelle della parete e del riferimento salvato verificano le firme della stessa esecuzione. Il tempo della verifica locale è 13,75 s, picco 719.252 KiB.

Con la stessa normale e il tensore medio M = LLᵀ, trasformare i lati della parete con L. Indicare con A il doppio dell'area trasformata, con S la somma dei quadrati dei tre lati e con z la quota trasformata. A z è il determinante fisico moltiplicato per det(L). La somma dei quadrati dei sei lati è minima sulla proiezione baricentrica e vale 4S/3 + 3z². Per q prendere z² = 2S/9 limitato all'intervallo H9. Per J usare il minore tra √2 per il seno dell'angolo peggiore e √2 A/z². Anche se l'apice potesse muoversi liberamente, nessuno dei sette tensori permette di passare entrambi i criteri sui pannelli indicati. Un lato di lunghezza a ha il limite indipendente q³ ≤ 24r²/(2r²+3)² per r = a/z. Sotto r = 0,05488 circa nemmeno cambiare il terzo punto con questo tensore risolve il difetto. Si applica il margine numerico conservativo della prova 690079. Una condizione necessaria soddisfatta non prova l'esistenza di una costruzione ammissibile.

| Base | Pannelli | Esclusi per arresto immediato | Incompatibili | q | J | Angoli | Lati corti distinti | Entrambi gli estremi fissi per differenza di tolleranza |
|---|---:|---:|---:|---:|---:|---:|---:|---:|
| [M6 690030](m6-prior.csv) | 20.420 | 0 | 30 | 21 | 29 | 2 | 5 | 0 |
| [M6 690095](m6-surface.csv) | 20.252 | 0 | 24 | 20 | 21 | 2 | 5 | 0 |
| [M6 690113 primo](m6-1.csv) | 15.504 | 0 | 6 | 6 | 6 | 0 | 0 | 0 |
| [M6 690113 secondo](m6-2.csv) | 20.773 | 0 | 17 | 7 | 16 | 0 | 0 | 0 |
| [CRM-HL 690032](hlp-prior.csv) | 168.649 | 19 | 2.097 | 1.724 | 2.032 | 139 | 266 | 78 |
| [CRM-HL 690095](hlp-surface.csv) | 167.277 | 19 | 1.157 | 969 | 1.115 | 66 | 225 | 78 |

R3. Il primo lettore presupponeva la versione 2 della mobilità anche sul caso IGES a tolleranza uniforme. La versione 1 non blocca giunzioni per differenza di tolleranza a ruoli uniformi. La seconda prova richiedeva lo stesso ordine delle facce nei due file iniziali di M6. Sono diversi 15.733 indici di marker. Verificati invece i nomi e le stesse coppie di marker su ogni lato originale, usando poi le facce del riferimento effettivo della simulazione. Fallimenti [1](failure1/pre.time) e [2](failure2/after.time). Gli scarti massimi rispetto a 690079 sui 30 e 2.097 pannelli verificabili sono 2,45×10⁻¹⁵ e 1,16×10⁻¹⁰.
| [CRM-HL 690127 primo](hlp-1.csv) | 166.165 | 0 | 469 | 409 | 427 | 70 | 47 | 0 |
| [CRM-HL 690127 secondo](hlp-2.csv) | 250.775 | 0 | 73 | 62 | 46 | 5 | 7 | 0 |

La prova 690095 inizia dalla base già suddivisa. I 78 lati restano esattamente gli stessi. Il guadagno sulla fusoliera è da 1.661 a 840 pannelli, da 1.093,42 a 421,62 in². Il lato 295842–309840 di 0,02936 in limita q a 0,0533 e J a 0,00443. Il ciclo da STEP consente di misurare l'effetto congiunto della riduzione delle bisezioni e del nuovo trattamento delle stelle. Sulla tip di M6, i 6 e 17 pannelli coinvolgono 0,7615 e 1,861 mm², incluse celle con margine massimo 0,2663 e 0,4105 della soglia. Restano difetti localizzati in una zona sensibile. Il solo conteggio non consente di attribuire una variazione di portanza.

Verificate anche la somma geometrica per il numero atteso di strati e le due disuguaglianze di gradazione in entrambi i versi su tutti i lati, inclusi quelli esclusi dal calcolo dei limiti di forma. Il confronto con la normale nel piano iniziale aumenta le incompatibilità a 25 sul secondo M6 e 1.455 sulla base STEP di 690095. Tutti i difetti del calcolo principale persistono in questa variazione.

## Applicazione ai due eventi STEP completi

[Ricalcolo](crm.log) a un core con lo stesso programma, incluse le due basi precedenti con risultati identici byte per byte. [Firme nuove](updated.sha256) e [consumo](crm.time). Il riferimento del primo evento ha lo stesso ordine dei marker della prova di controllo su tutte le facce e le stesse coppie sui lati. Con i dati aggiornati nessuno dei 78 lati a estremi bloccati è ancora in quella categoria. Rimangono altri lati troppo corti per l'altezza prescritta. La modifica del supporto è ammessa solo rispettando le curve, le pareti e gli altri vincoli.

| Evento | Localizzazione dei pannelli incompatibili | Area in² | Margine superiore minimo | Conta con margine inferiore a metà soglia |
|---|---|---:|---:|---:|
| 1 | Fuselage | 405,3629 | 0,1153 | 199 |
| 1 | WingLower | 0,2886 | 0,1507 | 2 |
| 1 | WingTip | 0,1068 | 0,1349 | 4 |
| 2 | Fuselage | 6,9002 | 0,6550 | 0 |
| 2 | WingUpper | 0,7824 | 0,0781 | 10 |
| 2 | WingTEOB | 0,0067 | 0,1327 | 4 |
| 2 | WingTip | 0,2337 | 0,0872 | 5 |

Al primo evento la fusoliera contribuisce a circa il 99,9% dell'area incompatibile, circa lo 0,049% della sua superficie. Al secondo, tutti i casi sotto metà soglia riguardano l'ala. Il minimo è presso (1434,03, 424,15, 212,34) in. Sulla tip e sul bordo di uscita esterno due casi severi distano meno di 0,08 in fra i centri dei pannelli. La piccola area non esclude un problema di qualità, soprattutto intorno al bordo sottile. Una correzione limitata al fronte esterno lascerebbe tali limiti sulla parete.

La previsione media con h₀ nominale passa da 38,68 a 39,33 strati. Con il campo campionato e la compatibilità locale si ottengono 33,87 e 30,00 contro 34,04 e 30,21 effettivi. Le colonne con meno strati della parte intera prevista sono 715 e 700. Al primo evento l'altezza corretta per l'altitudine coincide con il campo precedente. Al secondo le due colonne di dati differiscono in 251 punti su 125.691. H9 si riferisce al target effettivo. Gli ultimi confronti richiedono gli ingressi alla stessa partizione. Le coordinate, gli identificatori di parete, le due disuguaglianze di gradazione e la legge geometrica sono verificati sui due eventi.
