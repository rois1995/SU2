# Qualità a passo normale assegnato sulle sezioni delle creste

## Controllo preliminare

La prova privata [sulle creste](../untangle/README.md) apre lo spazio fra due falde, mantenendo le stazioni fisiche e le incidenze. La soluzione che rimuove le inversioni non impone la lunghezza dei lati interni. I 12.206 e 107.996 difetti nelle strisce e i 13.741 e 272.527 sulle falde bloccano quel metodo. Non è giustificato spostare il lavoro sulla crescita con MPI prima di verificare la fattibilità della sezione con i tensori prescritti.

Letti controllo delle colonne, orientazione e accoppiamento delle due falde, sequenza delle stazioni e terminazioni, scelta dell'angolo alla nascita, tensori analitici della riga, direzioni di transizione, apertura e movimento a segno vincolato. Le misure di riferimento sono NodalMeasures e NodalEdgeLength e le loro ricostruzioni indipendenti in volume.py. Lavorare sulla connettività comune indicizzata del controllo, dopo che è stata dimostrata l'orientazione. Imporre a ogni vertice mobile uno spostamento tangenziale alla direzione assegnata. Conservare tutte le stazioni, i punti della prima riga, i due bordi vincolati e le taglie normalizzate iniziali. Nessuna correzione a posteriori della metrica.

Per ciascuna stella, tenere fermi gli altri vertici. Nelle coordinate del tensore medio siano D il determinante orientato, S la somma dei quadrati dei sei lati e P il prodotto delle lunghezze dei tre lati di un angolo. Per q occorre D ≥ 2(0,2 S / 12)^(3/2), per J occorre D ≥ 0,05 P / √2 in ciascun angolo. Con un vertice libero D è affine. Valutare direttamente le derivate di questi vincoli e dell'integrale di lunghezza P1 in due direzioni indipendenti. Usare l'intera stella per verificare qualsiasi correzione. Confrontare prima e dopo anche con il lettore indipendente, misurando i vincoli irraggiungibili con entrambi gli estremi fissi. Non ammettere inversioni né degradare una classe di qualità. Un controllo su un settore aperto non prova il contatto né la conformità con il volume esterno.

## Riproduzione

Preparare una cartella temporanea con i file di questa prova e le dipendenze verificate. Servono [mesh e solve](../untangle/), trial-motion.sha256, [transport e programme.sha256](../sector/), [fan, trial.sha256 e inputs.sha256](../fan/), [stars.py](../goal_iges2/stars.py), [forced-initial.csv](../goal_opening1/hlp/forced-initial.csv), [columns.py](../columns.py) e [volume.py](../volume.py). Usare il percorso assoluto del repository e la radice dei checkpoint come argomenti di [trial.sh](trial.sh) col launcher a un core. Il controllo riutilizza le soglie registrate, le stesse mappe di stazioni e le stesse interruzioni dei checkpoint. I test elementari comprendono derivate per differenze finite e i due casi del lato lungo, libero e vincolato. Il tempo stampato include la ricostruzione e la verifica indipendente.

## Esito negativo del 30 dicembre

[Prima e dopo](quality.log) con la stessa connettività, tensori e direzioni di riferimento. Nell'ultima colonna, celle respinte senza vertici liberi con questa scelta delle mobilità. Le zone sono quelle della prova sui settori e non includono il volume esterno.

| Caso | Tetraedri | Inversioni finali | q o J | L | Unione | Bloccate |
|---|---:|---:|---:|---:|---:|---:|
| [M6](quality-1.csv) | 251.886 | 0 | 9.869 → 6.034 | 22.747 → 17.519 | 25.947 → 19.589 | 1.255 |
| [CRM-HL](quality-2.csv) | 2.241.414 | 0 | 10.651 → 1.836 | 380.193 → 183.584 | 380.523 → 183.641 | 32.740 |

R5. Sulle falde rimangono 11.672 e 127.072 celle fuori specifica, sulle strisce 7.917 e 56.569. La componente normale delle correzioni cambia al massimo di 1,34e−16 m e 2,19e−13 in. Lo spostamento tangenziale cumulato massimo diviso per il passo normale della stazione vale 396,56 e 577,85. Un grande rapporto in sé non dimostra uno spostamento eccessivo rispetto alla scala tangenziale. Manca però la dimostrazione di raccordo alle colonne circostanti e al fronte esterno, e ci sono 32.738 celle CRM-HL con L troppo grande già senza alcuna libertà ammessa. Il numero di spostamenti non risolve la connettività delle celle bloccate. Scartata la strategia di solo movimento. Nessuna modifica produttiva. [126,58 s, 3.466.036 KiB](timing.log) incluso il kernel di prova compilato su un solo core.
