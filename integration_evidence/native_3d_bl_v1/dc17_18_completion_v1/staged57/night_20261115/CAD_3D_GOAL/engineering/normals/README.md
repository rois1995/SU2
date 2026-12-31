# Normali dello strato e del raccordo nei due eventi

## Scopo e provenienza

Verificare se il vincolo normale del volume esterno conti due volte la stessa richiesta di risoluzione e se una composizione differente possa risolvere i casi gravi. Esame di [690424](../../goal_iges6/report.sha256) e [690434](../../goal_crm6/report.sha256) sulle coordinate dopo il moto. Nessuna modifica alla mesh, ai tensori di produzione o al controllo strict.

La popolazione comprende le celle BL nelle stelle salvate che toccano il fronte finale e i cui quattro vertici corrispondono direttamente alle colonne del pannello. Sono incluse celle conformi. Le stelle sono complete intorno agli estremi inferiori dei collegamenti fra quote non consecutive con L > 1,8 e ai vertici dei tetraedri con q < 0,05 o J < 0,0125. Sono escluse strisce, vertici intermedi, apici interni e celle esterne. I numeri non vanno estrapolati a tutta la mesh.

## Confronto a coordinate e legge di crescita invariate

1. Ricavare i tensori M dalla base prima del BL per ID e coordinate identiche. Verificare il passo per ogni incidenza con h₀ locale e indice di strato. Per una normale unitaria n scrivere D(M,n) = 1/(nᵀ M⁻¹ n). Applicare al tensore di base il termine di RowMetric, R = M + max(0, 1/h² − D(M,n)) nnᵀ. Questo conserva la metrica sul piano tangente. Il campo row misura l'effetto dell'assenza del contributo esterno.
2. Il campo strict usa il tensore effettivo S consegnato a NodalMeasures. Tutti i verdetti riprodotti coincidono con gli esiti firmati. Verificare che S − R sia nullo lontano dal fronte e semidefinito positivo di rango al massimo uno sul fronte. La sua direzione u si ricava dalla differenza fra i tensori, senza usare né l'orientazione né la lunghezza degli spigoli. Per le celle incluse il residuo relativo massimo è 1,50 × 10⁻¹⁵.
3. Il campo dual impone a R il solo incremento ancora necessario a soddisfare l'intensità originaria lungo u. Con S − R = b uuᵀ, vale R + max(0, D(M,u) + b − D(R,u)) uuᵀ. Si verificano i due limiti duali e si conserva M. Non si presume che questa operazione conservi tutte le forme quadratiche del tensore di raccordo. Confrontare anche il peggioramento su celle inizialmente conformi.

## Risultati

| Stelle di giunzione | Celle confrontate | Rifiuti strict / row / dual | Gravi di forma strict / row / dual | L > 4 strict / row / dual | Nuovi rifiuti con dual |
|---|---:|---:|---:|---:|---:|
| [M6 E1](goal_iges6-1.csv) | 11.299 | 9.345 / 7.229 / 9.088 | 31 / 66 / 34 | 1.055 / 335 / 900 | 3 |
| [M6 E2](goal_iges6-2.csv) | 11.476 | 9.112 / 7.403 / 8.651 | 5 / 15 / 5 | 498 / 47 / 399 | 4 |
| [CRM-HL E1](goal_crm6-1.csv) | 157.804 | 99.218 / 88.822 / 96.130 | 2.233 / 3.831 / 2.238 | 15.197 / 8.762 / 14.682 | 43 |
| [CRM-HL E2](goal_crm6-2.csv) | 212.447 | 130.950 / 115.640 / 123.899 | 993 / 4.566 / 988 | 15.643 / 7.483 / 14.404 | 124 |

Il [massimo HLPW5 del primo evento](goal_crm6-1-worst.csv) misura 69,205 in S e 4,946 in R. Sullo stesso tetraedro le due direzioni di vincolo differiscono di 67,34° in valore assoluto, la composizione dual lascia 69,205. Al [secondo evento](goal_crm6-2-worst.csv) l'angolo del caso peggiore scende a 13,86° e L misura 20,695 contro 2,005 nel solo strato e 20,659 con dual. I massimi sono entrambi dopo il termine di almeno una colonna. La massima lunghezza su M6 E1 rimane oltre 9 anche senza il contributo esterno.

**Decisione**. Scartare entrambe le alternative come soluzione del raccordo. Eliminare l'incremento può nascondere la perdita di risoluzione richiesta dal volume e peggiora la forma in tutti gli eventi. Il vincolo duale conserva le due risoluzioni normali ma introduce nuovi rifiuti e non risolve la coda grave. La forma peggiore del BL di CRM-HL E1 sul pannello 143529 appartiene alla [piega con arresti anticipati](../../front/folds/README.md) vicino a X = 1.395 in. Verificare sia le pieghe iniziali sia il raccordo fra spessori differenti nella costruzione.

## Riproduzione

Preparare una directory di lavoro con stars.py, regions.py, volume.py di goal_iges6 e [stars_at_end.py](../../front/termination/roof/stars_at_end.py). In una sottodirectory vuota copiare [lettore e script](scripts.sha256). In essa disporre goal_iges6 e goal_crm6 con i 36 ingressi per caso elencati nei rispettivi manifesti .sha256, estratti da results.sha256 verificato con receipt.list. Copiare ciascun manifesto come files.sha256 nella directory del caso. Eseguire su un solo core `bash recheck.sh goal_iges6 1` e analogamente per i due eventi e i due casi. Python 3.12.14, NumPy e SciPy. [Risultati firmati](report.sha256). I tempi nei log includono lettura e scrittura.

R3. Il primo controllo delle fusioni presumeva che un vertice con tensore composto cambiasse sempre ID. Fallimento su 44945078 in E2. MergeBLEnds assegna il tensore comune anche alle incidenze della colonna conservata. Verificare l'ID del fronte finale e l'appartenenza a una sostituzione osservata quando l'altro estremo scompare. Le [19 celle E1](goal_crm6-1.log) e [7 celle E2](goal_crm6-2.log) con residuo di rango diverso sono escluse dal confronto, fra queste una respinta in E2. I controlli sintetici comprendono direzioni parallele, ortogonali e una differenza di rango due. Nessuna modifica all'esito strict.
