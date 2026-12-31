# Nascita di una linea a quota già avanzata

## R4, obiettivo e confronto sulle cavità 690410

[Il tentativo precedente](../roof/README.md) fa scorrere una linea dal vertice di arresto A lungo il bordo terminale A–B. Una singola quota intermedia riduce di 13 e 7 le incidenze oltre 4 su E1 ed E2. L'inserimento a ogni quota crea celle sottili. [Il solo scambio](../link/README.md) vicino al bordo non può recuperare con le metriche attuali neppure un quarto dei collegamenti lunghi. Distinguere il contributo della lunghezza tangenziale e del salto di quota. Prova sulla stessa base, prima di decidere un intervento su AdvanceTriangle, Sections, RowMetric, ApplyBLTransition, protezione dei punti, H9, stima, numerazione e riconnessione su tutti i proprietari.

Al livello m dove si ferma A, suddividere la sezione A–B(m). Una nuova linea sale da quel punto fino alla sezione terminale A–B(n), con passo corrispondente al livello m+1. Raccordare le due suddivisioni a tutti gli strati intermedi, ai tetraedri sottostanti e a quelli del volume esterno. Lasciare intatte tutte le linee preesistenti e tutte le facce esterne alla cavità. Trattare insieme i pannelli adiacenti e le celle dei diversi proprietari MPI. Escludere cavità incomplete, punti fisici e raggi già suddivisi per i quali i dati non bastano a ricostruire la linea.

Se r è la frazione di suddivisione sui due segmenti, L è la proiezione della distanza di B fra le due sezioni nella direzione di avanzamento di B. Un arresto della nuova linea in j con m < j < n richiede

    r L = (1 − r) S_A(m,j) + r S_B(m,j)

S somma i passi prescritti dopo m lungo l'asse di ciascuna colonna, con la mitra limitata come nella legge di produzione. La nuova linea eredita la combinazione delle due leggi dalla quota m, indipendentemente da come sia stata determinata la prima altezza. Lo spostamento tangenziale di B viene ripartito in proporzione all'avanzamento. La prova non estende la colonna A oltre il limite di spessore. Confrontare i possibili j. Il raccordo inferiore e quello superiore sono suddivisioni di spigoli in tutte le celle incidenti. Nella parte centrale fare coincidere la diagonale comune ai due pannelli a ogni passo e conservare quella sugli altri lati. Usare le coordinate effettive, positività esatta e cancellazione delle facce orientate. Verificare su un caso piano e rifiutare i segni invertiti.

Mantenere gli stessi tensori di ogni incidenza preesistente. Interpolarli sui nuovi vertici per misurare la conseguenza della triangolazione nella metrica corrente. È una valutazione locale a campo congelato. Una costruzione in produzione deve rivalutare anche il vincolo sulla pelle e la propagazione esterna. Misurare separatamente i due lati con la stessa regola di non peggioramento della prova precedente. Nessuna modifica delle soglie. Non integrare la nuova strategia se la riduzione delle code gravi è trascurabile o si accompagna a un deterioramento delle forme. I risultati di questa prova non certificano la mesh.

## Risultati

Nella directory della [prova 690410](../../../goal_cavity9/README.md) aggiungere obstructions.py dal confronto di equilibrio e i due script di questa cartella. Mantenere il nome goal_iges5 per la copia dei dati. Verificare [i lettori e le firme](observed.sha256) in questa cartella. Eseguire prima `python3 -B project.py`, poi `python3 -B lines.py goal_iges5` con un solo core e le librerie a un thread. Tempo complessivo 3,39 s, picco 104.444 KiB.

[Componenti](../../../goal_cavity9/project.log) per i 390 e 73 collegamenti distinti tra stazioni non consecutive sopra 4. In ciascuna incidenza di massimo L, la proiezione normale in unità di passo medio supera 1,8 in 379 e 69 casi. La norma metrica della parte tangenziale supera 1,8 in 286 e 49. La sola proiezione della differenza fra i punti alla parete supera 1,8 soltanto in 5 e 4 casi. Le due misure non sono ortogonali nella metrica e non si sommano in quadratura. Su controprove che coinvolgono raggi o punti intermedi l'attribuzione della colonna dalla singola incidenza è approssimativa.

| Evento | Coppie di colonne | Ricostruzioni senza peggioramento | Variazione celle | Rifiuti strict | Forma | Forma grave | L > 4 |
|---|---:|---:|---:|---:|---:|---:|---:|
| [M6 E1](../../../goal_cavity9/lines-1.csv) | 177 | 14 | +305 | −47 | −5 | 0 | −34 |
| [M6 E2](../../../goal_cavity9/lines-2.csv) | 53 | 1 | +16 | −5 | 0 | 0 | −1 |

[Controllo](../../../goal_cavity9/lines.log) sull'insieme disgiunto di celle sostituite. Positività, interfacce orientate e crescita verificate sulle proposte. A E1 il guadagno supera quello dell'inserimento della sola quota terminale. Su E2 è quasi nullo. La coda di forma grave è invariata in entrambi i casi. Non adottare questa primitiva isolata. La proiezione non consente da sola di distinguere la pendenza dello spessore da un cambiamento di direzione. La perdita di aperture in 690424 modifica anche la direzione e la taglia tangenziale. Va trattata nel raccordo delle sezioni e delle stelle esterne, prima di queste eventuali riconnessioni.
