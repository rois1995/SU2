# Qualità a connettività di sezione variabile

## R4, 5f7f0c1d60

Dopo la chiusura geometrica di 690192 i 71.998 tetraedri nuovi tra le sezioni terminali di CRM-HL e le vecchie stelle esterne hanno 37.853 difetti di forma. Il raccordo conserva l'orientazione ma concentra il degrado sugli apici comuni. Un cambiamento delle sole diagonali marginali risolve meno dello 0,3% dei rifiuti nelle prime tre basi di 690197.

Riesaminati i ruoli di Section::Advance, Sections::Grow, Normals, Join, Recover, ConstrainNormal, ApplyBLTransition, RecombineBLRows, Mesh::RunPass, l'ordine del ritiro delle celle protette in NativeRemeshRun e i controlli in 690084 e 690026. Uno scambio MPI da solo lascia irrisolti i lati incidenti al fronte e la precedente suddivisione di una sola generazione non sa trattare un lato che richiede molte divisioni. La validità è una fase autonoma. Sulle stelle complete archiviate in 690192 intervenire solo dopo la soluzione di tutti i vincoli. Verificare su entrambi i lati se il moto tangenziale può migliorare la forma e la taglia nella metrica imposta. Il test deve preservare ogni tetraedro e identità, le prime stazioni, i piani di quota, la distanza minima dei vertici dalle facce opposte e l'ordine dei punti di ciascun arco. Confrontare prima e dopo sulle stesse celle, con gli stessi tensori, per falde, strisce, raccordo ed esterno. Separare i risultati prima della transizione metrica da quelli della costruzione finale. Se i lati critici non hanno margine di movimento occorre cambiare la topologia congiunta.

Completare la directory di lavoro con [stars.py](../../goal_crm1/stars.py) e [volume.py](../../volume.py) prima della verifica di pin.sha256. I due moduli sono condivisi con la prova di 690192. Il controllo della copia priva dei due moduli li ha correttamente segnalati come mancanti. La directory di esecuzione contiene entrambi e supera la verifica.

## 690235, vincoli locali conservati, qualità ancora insufficiente

Il [controllo del ripristino](../../goal_smooth1/frame.log) ritrova le normali e le curvature esatte su una parete sintetica e respinge identificativi, triangoli, quote o lunghezze del file incoerenti. Restano da verificare gli ingressi reali dal solver. Il [controllo indipendente](../../goal_smooth1/test.log) conferma valori e derivate della penalità logaritmica sui quattro vertici. Nella redistribuzione si applicano quattro passate, limitando lo spostamento al piano tangente del vertice mobile. Per ogni famiglia di celle coinvolte si vincolano i conteggi di forma, lunghezza e unione e gli estremi fuori soglia. Il numero di elementi oltre una soglia diagnostica secondaria può aumentare. Nessuna ottimizzazione cambia i tensori.

| Cavità di 690192 | Celle | Strict prima → dopo | Forma prima → dopo | Sotto ¼ del minimo | L oltre 4 | L massimo |
|---|---:|---:|---:|---:|---:|---:|
| [M6](../../goal_smooth1/case-1.log) | 63.423 | 27.070 → 25.332 | 6.625 → 5.163 | 1.490 → 507 | 2.375 → 1.887 | 16,815 → 13,297 |
| [CRM-HL](../../goal_smooth1/case-2.log) | 532.467 | 288.426 → 273.827 | 85.216 → 65.952 | 33.856 → 17.439 | 57.874 → 51.186 | 73,055 → 73,055 |

Sul solo arco M6 le celle con L oltre 4 passano da 174 a 177. Sul raccordo CRM-HL i difetti gravi di forma scendono da 18.569 a 11.438, ma la lunghezza massima resta 22,185 e restano 64.929 celle strict sulle 71.998 del raccordo. Le componenti di spostamento nella direzione vincolata sono al massimo 4,57×10⁻¹⁶ m e 5,66×10⁻¹³ in. Il rapporto minimo della proiezione della corda è almeno 0,5 e tutte le distanze dalle facce rispettano il vincolo in aritmetica floating point. La [prova](../../goal_smooth1/account.log) riguarda solo le celle archiviate e i tensori precedenti ad ApplyBLTransition, prima della ricombinazione. Per la validità finale restano necessari segni esatti e verifica di contatto indipendente. La riduzione locale da sola non risolve il collegamento al volume.
