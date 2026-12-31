# Pieghe su un tratto regolare della fusoliera

## Controllo privato sul primo evento di 690434

Campione dal [checkpoint firmato](wall-1.sha256) di 3b07ead7e2 prelevato dopo la chiusura dei file di parete, durante la prova completa. Le dodici firme coincidono con il manifesto finale di 690434. [Ricalcolo](comparison.log) con Python 3.12.14, NumPy e Gmsh 4.13.1 a un thread, 14,30 s, 528.376 KiB. Verificare [le firme](checks.sha256) da questa directory. In un'area vuota con i quattro moduli locali, i tre lettori di goal_iges6 nello stesso percorso Python e lo STEP originale indicato da cad.py, eseguire `python3 -B slide.py DIR_CHECKPOINT 1`. Il manifesto della parete deve trovarsi in DIR_CHECKPOINT insieme ai suoi dodici file. Il lettore riconosce la faccia STEP per coordinate e parametri UV. Tabelle e numeri locali di questa prova si riferiscono solo al checkpoint indicato.

Fra 83.307 colonne, 221 terminano anticipatamente e 58 raggiungono meno della metà dello spessore locale. Di queste 58, 27 sono opposte a una diagonale condivisa con distanza fra gli apici inferiore al 10% della sua lunghezza e 38 al 25%. Ogni vertice conta al massimo una volta. Si tratta di un'associazione, il semplice rapporto non identifica la causa dell'arresto. R3, nel primo esame manuale il lettore sceglieva il primo lato incidente. La selezione riproducibile minimizza il rapporto fra distanza e lunghezza fra tutte le coppie della colonna peggiore.

Il vertice 266389 a X = 1.395,814 in raggiunge 0,409307 in su 4 in, 23 strati. L'altro apice 317812 raggiunge 0,592162 in, 25 strati. Le prime altezze sono uguali a 0,00125463 in, con progressione 1,2. I due vertici di supporto CAD 6 distano 0,201758 in attraverso la diagonale 1121–266413 di 6,885923 in, priva di traccia protetta. Sullo STEP, importato separatamente in mm e riportato in pollici, le quattro distanze dalla stessa superficie sono sotto 7e−13 in. L'angolo massimo fra le normali CAD nei quattro punti è 3,23°. Il diedro fra i triangoli è 57,38° malgrado il massimo campionato di 0,048728 in entro la tolleranza 0,05 in.

## Confronto a connettività fissa

Due stelle complete sul proprietario 0, otto facce e quattordici tetraedri prima del BL. I due apici mobili non condividono tetraedri. Provati i passi 0, 1, 1/2 e 1/4 verso ciascuna proposta, con proiezione e verifica del trimming. Segni con razionali esatti sui float effettivi. Distanze STEP ai tre punti medi e al baricentro, controllo dei parametri trimmati, q e J e lunghezza metrica su tensori nodali congelati. Il costo prismatico usa la miglior sequenza di tre avanzamenti su sei, altezza metrica normale unitaria, lunghezza alla base, q e J. Le diagonali sono misurate a parte.

| Metodo e passi | Diedro ° | Max campionato in | q min | J min | Rifiuti volume | Peggior costo prismatico |
|---|---:|---:|---:|---:|---:|---:|
| Originale | 57,38 | 0,048728 | 0,06095 | 0,01246 | 5 | 2,643 |
| [Media dei vicini](centroid.csv) 1/2, 1/4 | 15,47 | 0,048500 | 0,06424 | 0,01459 | 4 | 2,655 |
| [Centro libero](free.csv) 1, 1/2 | 10,17 | 0,066362 | 0,03112 | 0,00342 | 5 | 1,935 |
| [Centro vincolato](bounded.csv) 1/2, 1/4 | 17,37 | 0,049046 | 0,06581 | 0,01306 | 4 | 2,411 |

Il [centro](center.py) massimizza la minima altezza relativa alla lunghezza del lato opposto nel piano tangente. Il dominio vincolato è l'intersezione dei semipiani di volume positivo e dei vincoli linearizzati di distanza firmata dalle corde e dai baricentri. Le distanze vanno ricontrollate dopo proiezione. A passo intero il punto vincolato porta a 0,050008 in e J minimo 0,00251. Delle 16 combinazioni, comprese le posizioni iniziali, mantengono segni, estremi q/J/L e numero di rifiuti, tolleranza sui campioni, massimo e somma degli eccessi di costo prismatico e diagonali entro il maggiore fra riferimento e soglia, rispettivamente 4, 4 e 8.

La prova indica che la posizione delle linee alla parete può incidere sulla piega anche a numero di punti e connettività fissi. Non dimostra ancora il recupero dello spessore, la fedeltà bidirezionale, l'assenza di contatti né la qualità dopo trasferimento del sensore. Lo strict fallisce in tutte le proposte positive. Valutare il movimento nella stessa transazione di parete, conservando i controlli reali di cavità e la proiezione del sensore prima dell'estrusione.

## Secondo evento sulla stessa versione

Stesso codice, selezione sulla colonna di spessore relativo minimo fra 125.639, stessa sequenza di proposte senza scelta manuale del punto. [Firme](event2/checks.sha256) e [inventario della seconda parete](event2/wall-2.sha256), 12 firme su 12 confermate dal manifesto finale di 690434. Eseguire il comando del primo evento sostituendo 1 con 2 in un'altra directory. In 17,92 s su un core, 742.692 KiB. [Risultato](event2/comparison.log) su una stella diversa, otto facce e dieci tetraedri, proprietario 0. I quattro vertici hanno supporto STEP 7. La diagonale 261167–260861 priva di traccia protetta misura 7,08320 in contro 0,12998 in fra gli apici. Diedro 71,544° e differenza massima 4,779° fra le normali CAD. L'apice 1841836 a X = 2.171,753 in si ferma per incompatibilità col volume esterno dopo 0,258885 in, il 14,29% dello spessore locale. L'altro apice 261431 raggiunge la terminazione ordinaria.

| Metodo e passi | Diedro ° | Max campionato in | q min | J min | L max | Rifiuti volume | Peggior costo prismatico |
|---|---:|---:|---:|---:|---:|---:|---:|
| Originale | 71,54 | 0,041369 | 0,05138 | 0,00764 | 1,653 | 2 | 5,280 |
| [Media dei vicini](event2/centroid.csv) 1, 1 | 3,75 | 0,041369 | 0,35556 | 0,14104 | 1,308 | 0 | 0,726 |
| [Centro libero](event2/free.csv) 1, 1 | 2,99 | 0,041369 | 0,34688 | 0,18384 | 1,308 | 0 | 0,726 |
| [Centro vincolato](event2/bounded.csv) 1, 1 | 2,99 | 0,041369 | 0,34688 | 0,18384 | 1,308 | 0 | 0,726 |

Le limitazioni aggiuntive non sono attive su questa coppia. La diagonale peggiore del prisma retto passa da 1,937 a 1,648. La misura del volume si riferisce ai soli dieci elementi della cavità con tensori congelati. Ci sono 239 arresti, 68 sotto metà spessore. Dei 68, solo 6 hanno distanza relativa fra gli apici sotto il 10% e 13 sotto il 25%. La stessa configurazione locale può spiegare solo una frazione delle perdite. La prova completa deve valutare anche i cambiamenti nelle altre regioni.
