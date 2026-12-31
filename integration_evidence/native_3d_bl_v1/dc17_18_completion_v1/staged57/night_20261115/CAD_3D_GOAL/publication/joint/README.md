# Confronto con i file pubblicati dopo il riallineamento alla simmetria

Preparazione per la coppia M6 e CRM-HL della candidata 3b07ead7e2. Usare [assemble.py](assemble.py) con una cartella vuota accanto a goal_build11. In quella cartella verificare il [manifesto](pin.sha256). Creare meshes.sha256 dalle quattro righe di results.sha256 corrispondenti alle mesh SU2 continue, con percorsi relativi alle cartelle accanto. Eseguire `bash publish.sh build` su nodevg-a-1 e inviare verify.sge a un singolo processo. I due cicli devono essere conclusi prima di avviare questa convalida.

[Il controllo](witness.inc) riceve i sei registri firmati di ciascun evento con lo stesso formato di census.inc. Leggere tutte le celle con q, J o L fuori soglia. Dopo il controllo indipendente di orientazione, facce e contatti del file SU2, esigere una corrispondenza biunivoca sulle coordinate osservate e un'unica cella incidente agli stessi quattro vertici. L'ordine di numerazione pubblicato non serve a ricostruire la relazione. [Controlli](control.py) su una coppia di tetraedri e su quattro alterazioni dei dati. Un movimento di 10⁻¹³ fa fallire la corrispondenza esatta. Nessuna tolleranza aggiuntiva. Sul file VTU di M6 rimane anche la verifica separata della [corrispondenza con i campi](../../goal_bind1/mapping.py). Su CRM-HL verificare la soluzione trasferita e i campi di superficie disponibili.

[Misura delle sezioni CRM-HL](layers.sh) nello stesso job, in coda agli altri controlli, su un solo processo. La misura riutilizza le stelle incidenti ai difetti gravi e ai collegamenti lunghi fra quote distanti. Vedere [definizione e risultati su M6](../../engineering/stations/README.md). Il controllo preliminare con i 14 file di 690424 E1 e i lettori della sua receipt.list riproduce byte per byte physical.csv e sweep.csv di E1 in 1,29 s su un core, 91.528 KiB. Per riprodurlo riunire i 14 file indicati da layers.sh, results.sha256 e i file della receipt.list sotto goal_iges6 e lanciare dalla cartella generata `bash layers.sh ../goal_iges6 1`. [Riepilogo](layers-M6.log) e [firme](layers-M6.sha256).

[Misura indipendente del gradiente](../../engineering/stencils/README.md) nello stesso programma dopo la conferma della corrispondenza delle celle. La ricostruzione del pacchetto con assemble.py ha modificato soltanto selfcheck.py e published.inc. Gli ingressi di stadio, il percorso CFD, le verifiche di geometria e gli eseguibili del solver sono invariati. Dopo aver archiviato la ricevuta delle quattro mesh usare `python3 -B engineering/stencils/summary.py goal_tets4` dalla cartella CAD_3D_GOAL.

## Verifica indipendente 690447 su 3b07ead7e2

[SGE 0](../../goal_tets4/account.log) in 989 s su ag1, un core. [Manifesto del pacchetto](../../goal_tets4/pin.sha256), [ingressi SU2](../../goal_tets4/meshes.sha256), [registri firmati](../../goal_tets4/receipt.list) e [controlli negativi](../../goal_tets4/controls.log). Gli undici processi misurati separatamente terminano con stato zero. Le mesh lette sono le uscite effettive di 690424 e 690434. R3, nel riepilogo di acquisizione la ricerca ancorata all'inizio della riga saltava il rientro di Exit status e terminava con codice 1 dopo l'archiviazione. Ripetuta la verifica delle firme, dei tempi e delle righe di esito includendo il rientro. Nessun rilancio del calcolo.

| Caso | Tetraedri positivi | Coppie di facce interne | Facce al bordo | Confronti di contatto | Contatti illegittimi | Rifiuti identificati nel file | Nodi coinvolti |
|---|---:|---:|---:|---:|---:|---:|---:|
| [M6 E1](../../goal_tets4/goal_iges6-adapted_mesh_adap_00001.log) | 1.998.991 | 3.979.752 | 36.460 | 13.959.702 | 0 | 22.744 | 12.994 |
| [M6 E2](../../goal_tets4/goal_iges6-adapted_mesh_adap_00002.log) | 3.234.595 | 6.447.835 | 42.710 | 12.427.543 | 0 | 40.415 | 28.773 |
| [CRM-HL E1](../../goal_tets4/goal_crm6-adapted_mesh_adap_00001.log) | 23.098.993 | 46.095.240 | 205.492 | 125.926.413 | 0 | 449.190 | 238.693 |
| [CRM-HL E2](../../goal_tets4/goal_crm6-adapted_mesh_adap_00002.log) | 30.676.272 | 61.202.280 | 300.528 | 152.793.605 | 0 | 379.341 | 240.773 |

I predicati filtrati risolvono tutti i segni senza richiedere il secondo stadio esatto. Le facce condivise hanno orientazioni opposte. Le [coordinate dello stato su CRM-HL](../../goal_tets4/state.log) coincidono esattamente, con volumi minimi 8,94925 × 10⁻⁸ e 6,31810 × 10⁻⁸ in³. Sulle [due uscite M6](../../goal_tets4/goal_iges6-2-nodal.log) confermate le connessioni e le posizioni sia nel VTU sia nella mesh SU2, con zero correzioni di coordinate sui punti osservati. Lo strict fallisce in tutti i casi.

### Possibilità di correggere la prima cella agendo sul solo apice

Applicando il [limite favorevole con H9](../adaptive/README.md) e le stesse sette scelte di tensore, anche il miglior valore possibile stimato per q o J resta sotto soglia su 2 e 13 pannelli M6, 448 e 78 pannelli CRM-HL. Sotto questi ultimi si trovano 43.947 dei 83.582 difetti di forma BL di [E1](../../goal_tets4/goal_crm6-1-foot.csv) e 4.704 dei 34.072 di [E2](../../goal_tets4/goal_crm6-2-foot.csv). In E1 la fusoliera comprende 436 dei 448 pannelli e 5.338 delle 5.416 celle gravi collegate. In E2 la parte superiore dell'ala comprende 17 dei 78 pannelli e 489 delle 771 celle gravi collegate. [Due pannelli alla tip M6](../../goal_tets4/goal_iges6-1-foot.csv) danno ancora 55 celle gravi in E1. Il limite vale per i vertici di base e i tensori congelati. I dati motivano un intervento sulla superficie prima della crescita.

### Esposizione della soluzione

Il primo indicatore è il percentile 99 del residuo di densità in valore assoluto diviso per il volume duale su M6. Il secondo è il percentile 99 di y+ sui vertici del pannello genitore su CRM-HL. Le coppie confrontano i nodi coinvolti e i loro vicini esterni al gruppo. La conclusione su una sola iterazione di CRM-HL è limitata alla prosecuzione CFD.

| Campo ed evento | q o J sotto ¼ della soglia | Sole diagonali BL lievi fra gli scarti incidenti |
|---|---:|---:|
| [M6 E1, residuo per volume](../../goal_tets4/goal_iges6-1-nodal.csv) | 38.380 e 73.267 | 53.600 e 35.630 |
| [M6 E2, residuo per volume](../../goal_tets4/goal_iges6-2-nodal.csv) | 3.631 e 2.220 | 248 e 236 |
| [CRM-HL E1, y+](../../goal_tets4/goal_crm6-1-nodal.csv) | 1,891 e 1,913 | 0,966 e 0,998 |
| [CRM-HL E2, y+](../../goal_tets4/goal_crm6-2-nodal.csv) | 1,353 e 1,350 | 1,110 e 1,171 |

Nessuna relazione monotona universale fra i rifiuti e l'indicatore. Il confronto non isola l'errore di discretizzazione. La [sensibilità del gradiente](../../engineering/stencils/README.md) e la [rotazione delle sezioni](../../engineering/stations/README.md) completano questi risultati. Nessuna revisione permanente dei criteri.
