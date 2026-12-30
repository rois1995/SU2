# M6 a 10°, cavità e quote di simmetria della prova 690410

I file event-N e affine-N identificano gli ingressi per evento della [prova sugli arresti](../front/termination/roof/README.md), del [controllo del piano](../front/published/plane/README.md) e della [valutazione fisica](../engineering/stations/README.md). Unione dei sei processi, prima e seconda mesh finali osservate dopo l'aggiornamento dei parametri. Stati del solver su CFDHub in goal_iges5. Nessuna modifica della mesh o delle soglie.

| Evento | Stelle | Tetraedri distinti | Facce | Rifiuti rimisurati | Decisioni cambiate |
|---|---:|---:|---:|---:|---:|
| [E1](m6-1/all-1.8.log) | 871 | 22.535 | 37.997 | 12.093 | 0 |
| [E2](m6-2/all-1.8.log) | 773 | 22.319 | 36.966 | 11.663 | 0 |

Riproduzione in una directory vuota, G percorso assoluto di CAD_3D_GOAL e D copia privata dei file elencati dai quattro manifesti. Usare Python 3.12 con NumPy e SciPy, un solo thread e i limiti di lavoro dell'ordine operativo. Mantenere i manifesti accanto ai dati. La prova negativa sulla cella mancante e sulla faccia fisica è in fixture.py.

```bash
set -eu
roof=$G/front/termination/roof
cp "$roof"/{fixture,advance,trials,stars_at_end,contour}.py "$roof/signed.sh" .
cp "$G/front/published/plane/affine.py" "$G/engineering/stations/"{shape.py,probe.py,sections_actual.py,measure.sh} .
cp "$G/front/termination/bridges.py" "$G/goal_iges4/"{regions,stars,volume}.py .
cp "$G/goal_cavity9/"{affine,event}-{1,2}.sha256 "$D/"
export MKL_NUM_THREADS=1 OMP_NUM_THREADS=1 OPENBLAS_NUM_THREADS=1
python3 -B fixture.py
for e in 1 2
do
  bash measure.sh "$D" "$e" "m6-$e"
  bash signed.sh "$D" "$e" "m6-$e" all 1.8
  bash signed.sh "$D" "$e" "m6-$e" single 4
  (cd "m6-$e" && sha256sum --quiet -c "$G/goal_cavity9/m6-$e/"{measure,all-1.8,single-4}.sha256)
done
```
