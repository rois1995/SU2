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
