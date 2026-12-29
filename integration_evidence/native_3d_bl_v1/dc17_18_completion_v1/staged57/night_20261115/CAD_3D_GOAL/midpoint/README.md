# Riempimento di due righe consecutive a parete e fronte fissi

R4 del 29 dicembre, a234edfe80. Il [ricalcolo HLPW5](../recount/README.md) trova 74.221 tetraedri troppo lunghi nella prima fila sotto pannelli con spigoli tangenziali fra 1,497 e 1,8. Sulla parete più di 30.000 triangoli cadono in tale intervallo. Con passo normale unitario un'alternanza delle sole diagonali non può bastare. La [prova di parete](../contact_move/README.md) su M6 lascia 17.922 eccessi di lunghezza interni e nessun passo assiale troppo lungo. La lunghezza massima del [piano corretto](../shape_fit/README.md) resta 22,28 su HLPW5. Una soluzione che sposti solo i vertici vicini alle anomalie di curvatura non risponde al problema.

Esaminati l'emissione dei tetraedri, la condivisione delle diagonali in Advance, gli indici e le celle esplicite, il controllo dell'altezza H9 e delle associazioni fisiche, il campo prescritto di riga e il contributo di H8. In prima fila uno split del segmento fra vertice di parete e apice dimezza la distanza dell'apice e distrugge il vincolo fisico. Lo split sulla parete si ripercuote invece su ogni strato e su due certificazioni CAD. Non toccare né le superfici fisiche né il fronte già consegnato al volume esterno per risolvere le diagonali interne.

Per una coppia di righe complete mantenere tutti i punti e i passi delle colonne. Sul lato comune a due pannelli inserire, quando necessario, un punto ausiliario a metà del segmento trasversale sul livello fra le due righe. Alla metà di ogni segmento il tensore è interpolato linearmente fra gli stessi due valori assegnati. In ciascuna delle due righe collegare il punto ai due vertici di livello opposto, così che il collegamento obliquo utilizzi mezzo lato. I lati non marcati conservano l'esatta diagonale delle celle salvate. Se vi sono più lati marcati, scegliere fra i nuovi punti un solo apice per i due coni opposti. La triangolazione della sezione intermedia è quindi la stessa nei due coni. Tutti i vertici originali restano nella successione dello strato. Nessun movimento tangenziale attraverso una distanza grande rispetto ad h₀.

Prima prova sulle celle già disponibili di 689938 e 689952. Usare le posizioni effettive e i tensori prescritti. Riservare le terminazioni, le suddivisioni speciali di H9 e i lati fisici. Conservare solo i gruppi conformi con entrambi i lati ammessi. Verificare su modelli sintetici l'orientamento della superficie di ogni coppia, la suddivisione interna, le due scelte di diagonale e la combinazione di più punti. Verificare q/J/L prima e dopo sui volumi veri, H9 sul primo apice, camere inalterate ai confini della coppia, costo e aumento di dimensione. Una sostituzione di connettività nel solver richiederà inoltre i test esatti, assegnazione e trasferimento, prova di contatto, identificatori e certificazione finale. Scartare l'ipotesi se non tratta le diagonali a parità di quote o lascia incompatibile l'interfaccia. Non adottare una rappresentazione che renda impraticabile il solver.

## 689972, decisione sulla connettività

Nel [lettore](../goal_condition2/check.py) si usa [paired.py](paired.py) con [riempimento](pair.inc), [controlli](examples.inc) e [conformità](stacks.inc). Si sommano per ogni log le righe `PAIRED layer=` per coppie disgiunte di livelli. Ogni lato è unico alla sezione intermedia di quella coppia, lo stesso lato può tornare in altre coppie. I conteggi per motivo si sovrappongono e comprendono le rivalutazioni dopo il ritiro di un lato. 432 prove positive di volume, orientamento e cancellazione delle facce interne per caso. I controlli di segno sono esatti anche sulle posizioni reali.

| Misura sulla connettività proposta | [M6 689952](../goal_condition2/m6.log) | [HLPW5 689938](../goal_condition2/verify.log) |
|---|---:|---:|
| Coppie di livelli | 19 | 18 |
| Celle fuori specifica nelle coppie complete | 22.436 | 2.969.574 |
| Lati segnalati, interni a due coppie complete | 483, 363 | 361.246, 356.645 |
| Motivi di scarto per segno, forma, lunghezza, prima altezza | 0, 21, 166, 0 | 1, 6.087, 51.881, 4 |
| Passate massime per accordare i vicini | 4 | 15 |
| Pannelli su due righe modificati | 437 | 494.407 |
| Celle difettose rimosse | 1.518 | 2.429.050 |
| Celle BL ancora fuori specifica incluse quelle escluse | 36.158 | 702.767 |
| Punti, tetraedri e spigoli aggiuntivi | 225, 1.774, 1.999 | 305.591, 2.211.178, 2.516.769 |
| Rapporti di altezza del primo apice, estremi | 0,977643 e 1,01312 | 0,955414 e 1,075 |

Per interni conformi, a contorno fisso, la variazione del numero di facce è il doppio della variazione dei tetraedri. Dalla relazione di Eulero gli spigoli aggiuntivi sono quindi la somma di punti e tetraedri aggiuntivi. Con il [modello di memoria](../goal_qualified1/storage.log), 416 byte per punto più 832 byte per spigolo e altri 1.680 byte per punto se FGMRES usa tutta la capacità, l'incremento HLPW5 è di 2.118,18 e 489,61 MiB. Su M6 sono 1,68 e 0,36 MiB.

**Strategia generale scartata.** La prima coppia HLPW5 recupera 152.646 celle su 172.499 e dimostra che la lunghezza delle diagonali genera gran parte delle violazioni. Il costo in nuovi punti aggrava il vincolo di memoria. Su M6 le coppie trattano solo il 4% degli errori. La sostituzione lascia immutato il raccordo con H8. Non è stato formato un volume globale alternativo né provata l'assenza di contatti dopo la sostituzione. Proseguire con la distribuzione dei punti tangenziali e lo sviluppo delle colonne sulla stessa topologia di parete, misurando anche le variazioni di numerosità e i vincoli sui due lati.
