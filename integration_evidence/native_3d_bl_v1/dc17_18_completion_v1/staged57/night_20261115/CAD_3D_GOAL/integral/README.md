# Crescita sui due checkpoint con il codice di bec3ed4a51

Impiego le superfici certificate e il campo di ciascuna prova senza rimappare identificativi, quote o tensori. La [verifica R4](../coupled/README.md) riguarda crescita e raccordo. Questa prova esegue quegli operatori fino a H8 su sei processi. Non comprende il trasferimento, il rinnovo delle associazioni del nuovo volume, la certificazione di contatto finale o la ripartenza.

## Metodo riproducibile

[Compilazione](build.py) con le librerie di 689978 e i cinque sorgenti della [candidata](../coupled/candidate.sha256). [Esportazione](observe.py) dai due programmi già firmati, contact.cpp di 689969 e step.cpp di 689938. La sola aggiunta alla costruzione registra i tre riferimenti di colonna e il pannello al momento dell'emissione. Tutti i tetraedri espliciti rimangono in memoria per la crescita, la propagazione distribuita e H9. Solo dopo si indicizzano i nodi interni per il salvataggio. H8 usa la griglia esterna, la stessa numerazione di partenza e lo stesso limite di celle. Il controllo H9 qui precede H8, che non riceve i tetraedri di parete. Resta necessario ripeterlo sul dominio ricomposto nel solver.

Per riprodurre [690030](../goal_integral1/integral.sge) usare il contenuto di questa cartella e i cinque moduli columns, check_collar, stars, volume e row_metric di [goal_push1](../goal_push1), con i [manifesti](../goal_integral1/pin.sha256) e la cartella candidate della revisione indicata. I due programmi storici sono vincolati in [bases.sha256](../goal_integral1/bases.sha256) insieme all'IGES, alla base e alle prove CAD precedenti. Il [controllo indipendente](verify.py) ricava orientamento, attributi e qualità dalla numerazione completa e dalla metrica anisotropa a metà passo con i contributi del raccordo. Richiesti 24 GiB per slot su CFDHub e 5.400 s per l'evento. Nessuna modifica alle soglie fisiche.

## M6 originale, 690030

[SGE 0](../goal_integral1/account.log), [eseguibile](../goal_integral1/program.sha256), [misure](../goal_integral1/run.log), [risultati](../goal_integral1/results.sha256), [ricostruzione indipendente](../goal_integral1/verify.log) e [distribuzione](../goal_integral1/layers-step.csv). Si riusa la prova IGES di [689969](../resample/README.md) sulla stessa base. Campioni e incidenze della superficie identici byte per byte. Quote prescritte e campioni equivalenti producono lo stesso piano. Nel campo variabile ci sono 351.107 avanzamenti su 351.120 previsti, nessuna colonna a zero e una suddivisione interna alla prima fila. Quattro arresti per validità e uno per collisione. Spessore fra 0,49845 e 10 mm, rapporto al target locale minimo 0,28675 e decimo percentile 0,97082. H9 passa su 20.420 facce con rapporto 0,914634–1,079963.

| Verifica | 689969 | 690030 |
|---|---:|---:|
| Tetraedri BL | 2.082.964 | 2.083.291 |
| Fuori q o J, senza contributo di raccordo | 12.008 | 11.978 |
| Oltre L senza raccordo | 13.281 | 13.210 |
| Fuori q, J, unione di forma con raccordo | 8.208 / 6.435 / 9.850 | 8.197 / 6.424 / 9.834 |
| Oltre L con raccordo | 17.178 | 17.058 |
| Fuori almeno una soglia nel BL | 25.570 | 25.446 |
| Tetraedri esterni dopo H8 | 249.611 | 249.541 |
| Esterni fuori forma, oltre L, unione | 652 / 6.591 / 6.784 | 656 / 6.570 / 6.769 |

R5. Il primo tetraedro respinto è 1000010140 sul pannello 275 al primo passo. q 0,120446, J 0,018165 e L 1,102243. Tutti i 2.083.291 tetraedri hanno la stessa classificazione nei due controlli. Minimi 0,0153443 e 0,00164867, massimo L 8,2327484. Le celle con solo lunghezza eccessiva sono 15.612, con sola forma 8.388 e con entrambe 1.446. Nessuna lunghezza assiale eccessiva. Nei primi 18 strati ci sono 191 superamenti di lunghezza su 6.734 respinti, fra gli strati 23 e 27 ce ne sono 8.568 su 9.335. La prima fila e la fascia di uscita richiedono interventi distinti. La crescita soddisfa i criteri di costruzione di questo passo. La qualità finale resta insufficiente su entrambi i lati. Non sommare a questa misura le riduzioni di 690022 e 690027 calcolate su altre connettività.

## CRM-HL, 690032

[SGE 0](../goal_integral2/account.log) in 1868 s. [Stesso eseguibile grow](../goal_integral2/program.sha256) del caso M6, [ingressi](../goal_integral2/bases.sha256), [script](../goal_integral2/integral.sge), [risultati](../goal_integral2/results.sha256), [misure](../goal_integral2/run.log), [rilettura](../goal_integral2/verify.log) e [strati](../goal_integral2/layers-step.csv). Per ripetere usare il ramo HLPW5 del programma con [verify_hlp.py](verify_hlp.py) come verify.py. Il verificatore stampa due volte la misura di H8. C'è una sola chiamata. Il tempo complessivo del programma è 1735,402 s. Il tempo esterno di verifica non è un costo del solver.

Riapertura della base 689905 con associazione completa per ciascun processo. Tutti e sei i controlli di estremi e intervalli superati. Rispetto a 689938 sono identici i 41.594 campioni di quota e la triangolazione, come pure i dati della prova continua salvo il tempo. Copertura STEP 27/27 e 865.253 tessere, zero superamenti o zone irrisolte sui due versi. I massimi globali in pollici sono 0,04872766 verso il CAD e 0,09818947 dal CAD. Si applica la tolleranza del rispettivo marker. Campioni equivalenti e quota imposta forniscono lo stesso piano. Con la legge variabile tutti gli 84.545 siti crescono. H9 passa su 168.649 facce con rapporto 0,914634–1,079980 e cinque suddivisioni di prima fila. La massima differenza ricostruendo gli spostamenti è 5e-324 in. La distribuzione di spessori va da 0,00131193 a 4 in. Il minimo relativo resta 0,03628. Una mediana pari a 1 non descrive le interruzioni locali.

| Verifica | 689938 | 690032 |
|---|---:|---:|
| Passi pianificati e realizzati | 2.862.901 / 2.851.504 | 2.866.502 / 2.862.709 |
| Arresti per validità e collisione | 5.013 / 104 | 991 / 122 |
| Colonne che perdono almeno un passo intero | 3.547 | 890 |
| Livelli p10 e p50, frazione di spessore p10 | 30 / 35 / 0,95882 | 31 / 35 / 0,96671 |
| Massima differenza di indice al fronte | 32 | 20 |
| Tetraedri protetti | 17.068.353 | 17.135.042 |
| Difetti di forma, lunghezza, unione prima del raccordo | 280.252 / 2.903.760 / 3.114.656 | 275.766 / 2.909.514 / 3.124.677 |
| Fuori q, J e unione di forma con raccordo | 234.646 / 210.451 / 269.321 | 231.649 / 206.895 / 266.212 |
| Fuori L con raccordo, unione e massimo L | 2.924.768 / 3.131.817 / 661,110 | 2.927.403 / 3.138.589 / 51,902 |
| Esterni in difetto prima di H8, su 2.652.241 | 659.369 | 676.115 |
| Tetraedri esterni dopo H8 | 3.257.622 | 2.897.814 |
| Esterni fuori forma, oltre L, unione | 357.714 / 233.055 / 446.139 | 44.256 / 124.744 / 131.120 |

R5. Il primo rifiuto è 5149914 sul pannello 0 con q 0,293902, J 0,103228 e L 1,937150. SU2 concorda con il controllo indipendente su ogni tetraedro. Per 689938 si usano le classificazioni ricalcolate dopo la correzione di [condizionamento](../condition/README.md). Lo strato presenta 2.872.377 celle fuori solo per L, 211.186 solo per forma e 55.026 per entrambe. Il numero di celle con uno spigolo assiale lungo passa da 3.910 a 7.637. I minimi con raccordo sono q 0,00118818 e J 0,0000146478 alla cella 17599569. Il massimo di L è alla 21628345. La riduzione in H8 è concentrata sui processi 4 e 5. Il massimo esterno prima di H8 passa da 1334,263 a 157,410. Su questa base sono cambiati insieme curvature, direzioni, gradazione e crescita. Evitare attribuzioni a una sola modifica.

| Strati | Fuori almeno una soglia in 689938 | Fuori almeno una in 690032 | Oltre L in 690032 |
|---|---:|---:|---:|
| 1–10 | 866.846 | 865.995 | 791.987 |
| 11–20 | 899.491 | 897.759 | 834.850 |
| 21–30 | 955.900 | 949.201 | 893.815 |
| 31–37 | 409.580 | 425.634 | 406.751 |

L'aumento netto nel BL proviene dagli ultimi sette strati, dove si generano 46.076 tetraedri in più. Sulla striscia di uscita di 227,76 in² non ci sono lati lunghi alla parete. Al termine della crescita sono interessati 2.280 pannelli su 2.281 prima del raccordo e tutti dopo. La verifica di quota alla parete non copre il problema di apertura delle colonne. Totale complessivo 3.269.709 fuori specifica. Costruzione verificata in questa fase e qualità finale respinta.
