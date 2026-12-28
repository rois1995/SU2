# Continuous distance check on the M6 reconstruction

This is an isolated comparison for the diagnostic in [the dossier](../README.md). Nothing is linked into SU2 or used by the remesher. The input of interest is the seven-region surface, with the six-region surface as a negative control. Both use the unchanged 0.0001 m threshold. No ownership, quality, transfer or restart claim follows.

## Frozen input and dependencies

Work under a fresh m6bounds directory in the study, with WP set to the parent of that directory. Use the same compiler, units and OCCT installation as the study. Run [recover.sh](recover.sh) after verifying the 688973 capture. The last two digests of [recovered.sha256](recovered.sha256) identify the exact two meshes. The second matches the stored contact replay and the third-last is the original wall CSV. Input IGES, large working files and executables stay outside Git.

```bash
bash recover.sh
sed 's/full_cert/charts/g' ../curve_probe.sh | bash -s -- charts
./charts ../AileM6_with_thick_TE.igs charts.txt
sha256sum -c charts.sha256
python3 -B nets.py
sha256sum -c nets.sha256
```

[charts.cpp](charts.cpp) uses the imported binary64 OCCT poles, knots, axes and p-curves after the same mm-to-m transform. [nets.py](nets.py) verifies the exact input digest, converts knots and poles to rational numbers with their binary64 values, inserts knots to degree multiplicity, and checks each span against independent de Boor evaluation at one third of the parameter interval. Quantization occurs only at export, with grid step 2⁻⁴⁰ m in space. The extraction has 100 tensor-product spans plus two planar charts, with one outer wire each. This is specific to the eight supported M6 charts. It does not repair IGES topology or certify the import against a different solid.

The first extraction needed complete TopoDS types, then explicit unwrapping of a trimmed 2D curve while keeping its interval. The local launcher was waiting for a shared slot and was withdrawn before Python ran. On CFDHub the first conversion passed a tuple to a list concatenation, then the end gap on plane 7 exceeded the preliminary enclosure. The final conversion uses a list and widens the uncertain band on plane 7 to 10⁻⁷ in that plane's units. The measured gap is 3.448 × 10⁻⁸. [nets.log](nets.log) records all eight results. Neither the CAD coordinates nor the physical tolerance changed.
