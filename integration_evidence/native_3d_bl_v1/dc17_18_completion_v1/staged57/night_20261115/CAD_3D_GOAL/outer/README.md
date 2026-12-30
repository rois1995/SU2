# Chiusura del volume esterno con la pelle BL invariata

## R4 sulla versione 917884d1bd

I [due stati dopo H8](../integral/README.md) hanno rispettivamente 6.769 e 131.120 scarti esterni. Al termine di ApplyBLTransition, NativeRemeshRun esegue un solo RunPass per proprietario. Manca l'equivalente della chiusura sui tetraedri che occupano partizioni diverse. Su un lato lungo che appartiene al fronte immobile o al contorno fisico, qualsiasi tetraedro incidente continua a violare il limite. Serve misurare anche quanti lati interni hanno una stella ripartita fra processi.

Verificati lo scorporo delle celle protette in RunLocalBL, l'azzeramento dei marker sulle facce dietro l'ultima sezione in Advance, il formato di WriteBLFreeBase e ReadBLFreeBase, Mesh::Check, Mesh::RunPass, Port1Splits, QualityWork, FocusBorders, LocalBorder e UnresolvedSurfacePoints. LocalBorder considera le facce a incidenza singola senza marker come frontiere MPI. Su un esterno scorporato includono anche il contatto con le celle protette. La ricerca di un proprietario remoto inesistente verrebbe respinta. [L'esperimento privato](build.py) riconosce le facce del fronte durante l'incontro MPI attraverso le terne ordinate dei suoi vertici. I vincoli usati dal remesher, i marker fisici delle celle e i sensori non cambiano. L'insieme nella copia compilata appartiene a un solo esperimento alla volta. Un'eventuale integrazione deve passare il fronte come ingresso esplicito, con il suo costo di memoria.

[Due bracci](closure.inc) sulla stessa partizione e gli stessi tetraedri firmati di 690030 e 690032. Ciascuno ricarica after.bin con i sei proprietari e svolge la chiusura già prevista per il nucleo condiviso, con divisioni sugli spigoli lunghi e miglioramento della forma. Solo il secondo esegue prima i due scambi FocusBorders con pull_long. Verificare che sia lo scambio a dare una riduzione ulteriore rispetto allo stesso lavoro aggiuntivo locale. Rispettare il limite locale di celle del passaggio e rendicontare trasferimenti, lavoro, tempi e picchi. Mantenere separati q, J e lunghezza, misurare i lati e i tetraedri incidenti su entrambe le superfici. Nessun giudizio favorevole in caso di modifica dell'interfaccia, dei marker, della conformità o della validità.

[Verifica dalle celle](audit.py). Si richiedono coppie di facce orientate in senso opposto e perfetta corrispondenza delle facce singole con marker o fronte, incluse coordinate, orientamento, sensori e autorità. Il volume è anche confrontato numericamente. I controlli di segno SU2 e il ricalcolo indipendente di q, J e lunghezza coprono tutti i tetraedri. Su una coppia con una faccia di pelle e cinque fisiche, il controllore ha restituito la stessa firma invertendo l'ordine delle celle e respinto la seconda cella a orientamento invertito. Il risultato privato non certifica l'assenza di contatti sulla mesh integrata.

## Riproduzione

Usare i file di questa cartella con [build_h8.py](../goal_crm1/build_h8.py), [stars.py](../goal_push1/stars.py) e [volume.py](../goal_push1/volume.py). Controllare i manifesti di programma, ingressi e basi, eseguire `bash try.sh build` su nodevg-a-1 e sottoporre outer.sge. I due casi sono serializzati, con sei processi per le sole fasi MPI. La sorgente generata da `python3 -B inputs-local.py /percorso/SU2` ha SHA256 64982f11be4375abd4342cb77387208e1f89e431e527051b1776cc1479180f74.

## 690084, esito negativo sul volume esterno bloccato

[Contabilità](../goal_outer1/account.log), SGE 0 in 100 s. I tre stati di ciascun caso hanno le stesse facce esterne orientate, le stesse coordinate e la stessa metrica di bordo. Le firme comprendono le facce dietro l'ultimo strato (20.420 e 168.649) e i triangoli fisici restanti (4.894 e 8.691). Scarto di volume relativo al più 7,41·10⁻²⁰. La verifica indipendente dalle celle coincide con le statistiche MPI. L'uscita 0 indica corretta esecuzione dell'esperimento privato.

| Dati e configurazione | Tetraedri | Forma | Lunghezza | Unione | Lati interni lunghi condivisi | Lati interni lunghi locali |
|---|---:|---:|---:|---:|---:|---:|
| [M6](../goal_outer1/audit-m6.log) dopo H8 | 249.541 | 656 | 6.570 | 6.769 | 846 | 739 |
| Solo chiusura locale | 250.184 | 614 | 6.106 | 6.289 | 846 | 607 |
| Scambio e chiusura | 256.001 | 336 | 2.896 | 3.028 | 16 | 459 |
| [CRM-HL](../goal_outer1/audit-hlp.log) dopo H8 | 2.897.814 | 44.256 | 124.744 | 131.120 | 2.594 | 41.733 |
| Solo chiusura locale | 2.926.651 | 47.455 | 120.689 | 130.024 | 2.594 | 39.941 |
| Scambio e chiusura | 2.955.027 | 45.997 | 110.779 | 120.154 | 141 | 38.961 |

Lo spostamento delle cavità lascia 16 e 141 lati interni lunghi a cavallo dei processi. Anche a proprietà perfetta persistono i lati lunghi sulle facce bloccate. Se ne contano 783 e 23.027 sul fronte BL, 181 e 737 sui marker fisici. Le categorie di lati possono sovrapporsi sulla giunzione. Insieme coinvolgono 1.293 e 28.492 facce fisse distinte. Sono almeno 324 e 7.123 tetraedri non conformi a L anche se ciascuno raccogliesse quattro di queste facce. Non è un'incompatibilità intrinseca della soglia. Il vincolo deriva dal blocco prematuro del bordo e dei suoi tensori. La crescita di 1.741 celle con difetti di forma su CRM-HL dopo lo scambio impedisce di adottare il passaggio come soluzione finale.

Contatori cumulati del processo 0 di [M6](../goal_outer1/m6.log) e [CRM-HL](../goal_outer1/hlp.log). Primo salvataggio a 0,278 e 23,047 s. Ricaricamento per il secondo braccio a 0,338 e 23,792 s, fine scambio a 0,578 e 26,260 s, chiusura a 0,865 e 50,724 s, salvataggio a 0,905 e 51,162 s. Somme dei picchi 1.779.640 e 8.406.180 KiB. Verifiche seriali successive 108.668 e 832.364 KiB.
