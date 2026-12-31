# Quota normale e piano di simmetria dopo il vincolo geometrico

## Prima differenza e verifica R4 e R5, 690410

M6 E1, al termine dell'estrusione il controllo della profondità cumulata rispetto alla legge locale passa su 275.668 quote ordinarie e 2.642 raggi del ventaglio. Dopo l'aggiornamento dei parametri e il miglioramento congiunto, nessuna quota manca. Superamento massimo del controllo di arrotondamento sulle quote ordinarie, 283,358378518 unità contro 128, con unità pari a ε (k+1) (‖p‖+‖origine‖+profondità). Errore assoluto massimo riportato 2,89005 × 10⁻¹⁵ m e relativo al passo al più 4,0041 × 10⁻¹⁰. H9 resta soddisfatto su 15.498 facce. La differenza è irrilevante alla scala della prima altezza e alla tolleranza CAD di 0,1 mm. Resta un errore riproducibile nel collegamento con il riferimento di simmetria.

Punto interno 152007, colonna 7262, prima quota, ID pubblicato 175801. Il piede ha ordinata −5,64468 × 10⁻¹⁷ m, la direzione di crescita componente y pari a −3,43811 × 10⁻¹¹. Il nuovo punto riceve la versione 18 della parametrizzazione del triangolo 7644 e ordinata −1,06253 × 10⁻¹³ m. Il riferimento persistente contiene già un piano per questa faccia, con errore massimo dichiarato 10⁻¹¹ m. Il legame diretto sul piano usa la versione 101.

Il [lettore](affine.py) deriva il bordo dalle incidenze della triangolazione di parete e ricostruisce le quote da h₀, progressione, profondità e mitra. Associa i punti alle facce del riferimento pubblicato con autorità piana. La separazione dal secondo vicino e la distanza rispetto a h₀ servono esclusivamente a escludere associazioni incerte. Richiede corrispondenze distinte. Riporta sia la proiezione quando si supera l'errore del piano sia il piede perpendicolare per tutte le quote. Il calcolo della legge dai dati esportati ha uno scarto di arrotondamento rispetto al cumulatore del codice. Il verdetto effettivo viene dal controllo sugli elementi nel solver.

## Sorgenti e scelta prima dell'intervento

NativeRemeshRun.inc ricostruisce le associazioni sui sei processi e chiama BindNewPoint senza spigolo. Entra nella proiezione diretta sull'affine solo dopo uno spostamento superiore a 10⁻⁶ in unità di mesh. Per spostamenti più piccoli arriva invece la proiezione sulla superficie triangolata dalla ricerca con suggerimenti. PlanarReference usa già il piano per gli split con associazione diretta di estremità. I chiamanti con spigolo in CNativeBoundary3D e CNativeBoundaryParameters3D devono conservarne la traccia. Esistono superfici mappate non piane, giunzioni e percorsi privi di geometria per entità. Non estendere loro una scorciatoia per la simmetria.

Usare per i punti BL senza spigolo che insistono interamente su una singola entità affine la proiezione esistente BoundaryParameterState::ProjectAffinePoint, prima di cercare il triangolo storico. Verificare identità di entità e di piano per tutti i supporti. Lasciare inalterate le verifiche di distanza, orientamento, binding, associazione, accordo collettivo e riavvio. AffineChart::Project preserva le coordinate entro l'errore dichiarato, altrimenti calcola il piede. Il preesistente blocco di proiezione dopo lo spostamento non deve assimilare piani incidenti differenti. CNativeReferenceIO3D, BoundaryParameterState::ContainsEntityFace e l'inserimento successivo gestiscono già l'associazione diretta. Verificare le prove di superficie, persistenza e proiezione presso lo spigolo e l'intero evento con il controllo a 128 invariato. Nessuna modifica ai sorgenti compilati mentre il job è attivo.

## Controllo indipendente sul secondo evento

| Evento 690410 | Colonne di bordo | Quote distinte | Triangolo / piano | Oltre errore del piano prima del vincolo | Fuori 128 pubblicate / previste sul piano | Massimo pubblicato / previsto |
|---|---:|---:|---:|---:|---:|---:|
| [E1](../../../goal_cavity9/m6-1/plane.log) | 234 | 7.923 | 7.870 / 53 | 2 | 5 / 0 | 283,358 / 0,249 |
| [E2](../../../goal_cavity9/m6-2/plane.log) | 237 | 5.948 | 5.912 / 36 | 1 | 5 / 0 | 282,082 / 0,1755 |

In E2 massimo sulla faccia 7644, colonna 9560 alla prima quota, ID interno 815765 e pubblicato 472299. Errore massimo della progressione nel solver 1,0374 × 10⁻¹⁵ m, al più 2,822 × 10⁻¹⁰ del passo. Massima distanza iniziale dal piano nei due eventi 1,566 e 1,231 × 10⁻¹¹ m. La proiezione esatta di tutte le quote e la procedura che rispetta l'errore del riferimento danno qui lo stesso conteggio. Valori offline, il vincolo finale del solver rimane fallito in entrambi gli eventi.

La prova diretta userà l'identità e la versione della stessa autorità piana e l'identità dell'entità su tutte le facce incidenti. L'inserimento deve essere validato nella vista privata. Conservare il limite di distanza già utilizzato per l'associazione e applicare l'errore effettivo del piano per la proiezione. Sulle partizioni prive di entità resta la verifica storica dello spostamento. Controllare due inserimenti in un interno comune alle facce del riquadro di simmetria, uno entro l'errore del piano ed uno esterno. Verificare anche la conservazione esatta delle componenti tangenziali, gli split su traccia, la persistenza e l'esito sulla mesh pubblicata.
