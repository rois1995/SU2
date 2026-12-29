# Remeshing CAD 3D di SU2

[Ordine](CAD_3D_GOAL_PROMPT.md) e [SHA256](order.sha256) del 28 dicembre 2026. Ramo `codex/native-3d-bl`, ingresso `a268cf21ca`, solver iniziale `6bd2a6e8b9`, candidata `a66c157d14` in verifica. [Prove precedenti](../HLPW5_CAD8/STATUS.md). L'autorizzazione dell'utente sostituisce R2. Un solo core in locale e un solo lavoro pesante fra PC e CFDHub. Invariati 5.400 s per evento e 19.073 MiB per somma dei picchi. Sviluppo limitato al 3D, con le regressioni obbligatorie del codice condiviso.

## Stato di accettazione

| Requisito | M6 IGES | HLPW5 STEP |
|---|---|---|
| Geometria nei due versi, copertura e angolo | Originale 10° [689564](transition.md) rifiutato, 6 e 19 violazioni su tre corde. 689568 peggiora il massimo a 0,195472 mm con 4 e 15 violazioni. Controllo 0° accettato dal solver in 689364 | 689469 pre-BL violato in entrambi i versi e copertura incompleta |
| Conformità, positività, contatti e qualità finale | 689400 a 0° fallisce su 178.467 celle esterne. 689550 rileva anche difetti interni su due metriche di prova | Base pre-BL positiva. Restano da verificare la mesh completa e tutti i criteri finali |
| H9, progressione, copertura e indipendenza da h₀ | [689547](heights.md) H9 superato, fissa e campioni equivalenti identici dopo H9 sulla base salvata. Restano aperti preparazione e progressione | H9 sul caso storico 688889 a 20 processi. Da verificare a sei processi |
| Trasferimento conservativo, prosecuzione, secondo evento e ripartenza | Controllo 0° continuo e isolato 689364 e 689375. Originale aperto | Non raggiunti |
| Ripetibilità e risorse della candidata | Da dimostrare | Da dimostrare |
| NativeMapped e regressioni condivise | Controlli 689390, 689395, 689397. Candidata da confrontare | GQ, G3 esatto, saved_current e G5 identità storicamente falliti. Nessuna deroga |

## HLPW5 689469, ingresso e preparazione diretta

CFDHub, directory di lavoro `/global-scratch/bulk_pool/arausa/SU2_native_3d_bl_study/cases/hlpw5_cad4e_2cyc/cad8_review_1a8dc00cc2/cad9`. [Contabilità](prebl1/account.log), [uscita richiesta](prebl1/hlpw5_prefix.o689469), [stadi](prebl1/stages.log), [ingressi](prebl1/inputs.sha256), [uscite](prebl1/outputs.sha256). SGE terminato in 2.206 s, codice 0 dello script dopo il rifiuto esplicito del solver con codice 1. Nessuna sostituzione di mesh. I sette file di uscita hanno superato la verifica sia su CFDHub sia nella copia locale. Il binario privato del precedente 689406 era già stato [ritirato per hash](../HLPW5_CAD8/cad9/retired14.sha256). Tutti gli altri ingressi e tutte le sue uscite sono [stati verificati](prebl1/verified.log).

Per riprodurre, usare `sha256sum -c outputs.sha256` nella cartella prebl1. Dalla stessa cartella, con HLPW5_CAD8 in PYTHONPATH, eseguire [check_prefix.py --prebl](../HLPW5_CAD8/cad9/check_prefix.py). [Lettura](prebl1/check.log) con tensori definiti positivi, vertici referenziati, proprietari validi e determinanti positivi. Il controllo passa alla formula razionale per determinanti vicini a zero. Non costituisce una prova completa di contatto, conformità e qualità.

| Confine | Punti | Tetraedri | Triangoli di parete | Minimo volume in³ |
|---|---:|---:|---:|---:|
| Ingresso composto | 219.472 | 1.224.216 | 77.264 | 1,50724e-4 |
| Prima e dopo FocusCADPatches | 505.014 | 2.746.940 | 214.050 | 3,46463e-8 |
| Prima del BL | 501.771 | 2.731.218 | 214.110 | 3,46463e-8 |

Migrano 7.105 celle. Coincidono ID, riferimenti, connettività, coordinate, metriche, flag e i 18.923.760 byte dei parametri. Il secondo gruppo di passaggi modifica la base. Il file prebl.csv ha 214.110 righe dati e 107.274 punti di parete. I checkpoint v1 delle partizioni precedenti restano separati.

[compare.py](compare.py) riceve il run.log di prebl1 e confronta i prefissi integri dei contatori prima di eventuali intercalazioni MPI. [Tutti i sei rank](prebl1/comparison.log) partono da input.bin e initial.native_ref identici. La mesh, il piano, lo STEP e le due configurazioni coincidono. A parità di primo passaggio, da 689406 a 689469 gli split per lunghezza restano 26.482. Gli split per distanza scendono da 195.391 a 56.680, i campioni senza convergenza da 70.539 su 3.746.732 a 457 su 1.535.976, i residui interni da 26.463 a 7.186. La prima differenza nelle celle in uscita sul rank 0 è 462.056 contro 460.720. Le facce conteggiate dal core includono i confini diversi dalla parete. Solo 689469 prosegue dopo il prefisso. I tempi delle due esecuzioni complete non sono confrontabili.

Il certificatore di 689469 trova 232 triangoli con violazioni verso lo STEP e 620 campioni inversi, massimi stampati 1,054763598 e 1,175458315 in. Il massimo inverso campionato è 0,658722556 in e quello stampato include la deflessione. Le 27 facce visitate lasciano 213.837 triangoli e 5.543.776 celle parametriche senza dimostrazione e 7.006.252 esaurimenti di profondità. La presenza di violazioni disabilita la prova finale a tessere. L'incertezza della copertura e i superamenti misurati sono distinti. Si mantengono le soglie per marker dello studio a 6° e Re 5,9 milioni.

## M6 689523, prova negativa sulla fascia di 689410

[Esperimento privato](m6_transition/front_split.cpp) e [launcher](m6_transition/front_split.sge) ripresi dalle modifiche locali presenti all'avvio senza alterarle. Con la stessa metrica P1, 283.647 celle iniziali, limite 930.880 e guardie della primitiva Split, la prova ordina insieme gli spigoli del fronte e i candidati esterni. Esclude le corde interne al volume con entrambi gli estremi sul fronte. Il primo giro porta gli spigoli lunghi sul fronte da 21.186 a 28.411. Al giro 14 restano 75.920 su un fronte di 96.766 triangoli, contro 74.030 nella [prova col solo fronte](../HLPW5_CAD8/cad9/quality_h8.md). Rimangono 187.094 candidati esterni lunghi. Dopo 131.532 split complessivi, 260.725 rifiuti dell'ultimo giro derivano da Fits prima di valutare il punto medio. Il limite è quello delle celle, con RSS di 1.371.068 KiB. I tetraedri esterni sotto q o J salgono da 4.942 su 215.405 a 51.649 su 763.478. Diciotto celle con tutti i vertici sul fronte restano a parte. [Registro](m6_transition/replay.log) e [SGE](m6_transition/account.log). La strategia è scartata. Nessuna modifica produttiva da ritirare.

## Risultati sui checkpoint e lavoro successivo

[Diagnosi regionale di HLPW5 e compatibilità del fronte M6](direct.md). 689525 riproduce il certificatore e 689538 verifica le stelle e la metrica. Il fronte M6 mostra 22 spigoli lunghi prima della crescita, 309 dopo lo spostamento e 21.186 dopo il limite isotropo. Su HLPW5 tutti i 170 spigoli peggiori al punto medio sono locali all'uscita, con almeno un figlio non positivo in 72 proposte ipotetiche. Le priorità sono le pieghe della fusoliera e della tip.

[Verifica dei sorgenti e criteri delle prove private](design.md). Il [confronto progressivo 689539](levels.md) sugli stessi ingressi fallisce la giunzione congelata prima dello scambio di proprietà. Strategia scartata. Il [confronto delle altezze su M6](heights.md) parte da 689410 e 689375. La riproduzione storica mostra differenze di mesh e la qualità esterna fallisce. [Prova di riconnessione su HLPW5](wall.md). Le due corde peggiori falliscono il controllo della normale dei figli. 689554 riduce le violazioni tracciate da 224 a 185, con massimo in avanti da 1,055 a 0,393 in. La tip resta a 29,08 volte la soglia e 14 facce nuove superano la tolleranza. Restano la costruzione coordinata e le verifiche integrate. Gli esperimenti sulle cavità restano privati. La prova 689560 non ha aggiunto punti. 689566 ha perso la corda interna protetta nel test CAD-9. Inserimento scartato. [689557](heights.md) verifica la previsione su M6 a 0° e supera H9 e CAD. I difetti esterni aumentano a 223.337 al secondo evento. [689559](transition.md) riduce i difetti della fascia del primo evento a 6.150 con la transizione direzionale ma peggiora i minimi di forma. Restano almeno 129.206 celle interne fuori soglia su quei punti. A 10° con previsione del fronte, 689564 supera H9 e lascia 7.226 celle esterne fuori soglia. Il termine di transizione porta i difetti interni da 44.451 a 50.518 sullo stesso insieme di punti. 689568 con BL15B iniziale lascia 3.365 spigoli lunghi già sulla parete, 20.560 difetti esterni e 302.314 interni nel modello delle righe.
