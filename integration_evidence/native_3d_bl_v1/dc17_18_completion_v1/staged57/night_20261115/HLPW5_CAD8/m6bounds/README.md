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

## Whole-tile check

[cover.cpp](cover.cpp) checks the nominal union of the eight trimmed faces against the single M6 wall. The two directions have the same threshold. They have different proof obligations at cuts. Job [689174](v2/account.log) ran both comparisons serially in 59 s. Solver geometry acceptance remains separate.

| Input | CAD source tiles left open | Mesh triangles left open | Independent result | Wall s / process peak KiB |
|---|---:|---:|---|---:|
| [Seven edits](v2/seven.log) | 0 / 216,862 | 0 / 15,833 | Both directions covered | [27.95 / 42,388](v2/seven.time) |
| [Six edits](v2/six.log) | 168 / 217,107 | 1 / 15,833 | 7380 and part of face 1 unresolved by the upper bound | [28.24 / 42,796](v2/six.time) |

The independent [rational check](control.py) proves a violation in the six-edit control. It locates a point near the earlier inverse observation, checks winding and trim separation, then evaluates the surface using the original knots and exact arithmetic. A triangle can be discarded only by separation along one coordinate exceeding twice the tolerance. Four triangles survive in each mesh and the remaining squared distances are compared as fractions. On face 1 at `u = −89383425/16777216`, `v = 117721147/33554432`, the nearest point of the six-edit mesh belongs to 7380. Its [distance](control.log) exceeds 0.1002 mm, approximately 0.100228591 mm. On the other mesh it is 0.082404800 mm. These are point values. The proof for the other mesh comes from covering every source region.

### Why the bound covers a continuum

- Coordinates come from the frozen binary64 import. Parametric boxes use the same integer grid in UV units. All distances in the decision are integer bounds on metre coordinates. A floating projection or BVH search only proposes triangle indices and weights.
- The four rectangular trims follow the four sides in order. The maximum endpoint discrepancy is 2.85 × 10⁻¹⁴ in UV. The derivative control differences in each direction bound each coordinate derivative by 0.01. The long planar face is represented by its convex straight quadrilateral, with endpoint discrepancies below 3 × 10⁻¹⁶ m. These errors fit well inside the arithmetic reserve.
- On the other three faces the nominal outer loop follows the exported p-curves with straight joins across the measured endpoint gaps. The difference between each p-curve piece and its chord lies in the convex hull of its control differences from the elevated chord. Each such piece is flattened to at most one quarter of the stated UV band. For a box whose expansion by the band and 128 grid units misses the polygon, winding is unchanged throughout the homotopy. The test uses exact orientation and axis separation. Outside boxes are dropped. Straddling boxes are kept in full for CAD → mesh and omitted from admissible targets for mesh → CAD. The planar box encloses the polygon plus its band. On the seven-edit case 111,693 of the source tiles touch the uncertain band.
- Each tensor tile has corners A, B, C, D in cyclic order. For each parameter direction, bound the difference from linear interpolation by the largest L1 difference of its polynomial controls from the elevated linear chord. Adding the two bounds covers bilinear interpolation by convexity. Replacing the bilinear surface by the two triangles on AC costs at most ‖A+C−B−D‖₁ / 4 because `min(u,v) − u v ≤ 1/4` on the unit square. Integer divisions round these bounds up. The full error is charged on the CAD side in either direction.
- A source subtriangle is accepted only when its three vertices have witnesses in **one** target triangle within the remaining radius. Integer barycentric weights are nonnegative and sum to 2²¹. Squared norms are compared in 128-bit arithmetic after checking each component. Convexity of the triangle plus a ball covers the entire subtriangle, including its boundary. Bisection partitions the source until this holds, or leaves an explicit open result.
- The radius starts at floor(2⁴⁰ / 10,000) less 2,048 grid units, about 1.86 nm reserved. A coordinate of a converted net or input vertex rounds by at most one unit. Each tensor halving adds at most five units per coordinate through the convex averages, for at most 54 levels. Each source bisection adds at most one unit per coordinate for 55 levels. Even adding the two inputs and both depths in L1 gives less than 1,000 grid units. Parameter bisection error is below 56 units, separately covered by the UV reserve. There is no tolerance increase.

### Reproduce the comparison

Use the single-slot [bounds.sge](bounds.sge) in a fresh child directory with the two code files, the inputs manifest from [v2](v2/inputs.sha256) and a link named `nets.txt` to the verified parent output. Preserve the parent file layout of [recover.sh](recover.sh). The batch script checks all inputs before and after the two runs. Use `python3 -B control.py` from the parent after verifying the same inputs and the chart digest. Assertions must stay enabled.

The [first invocation](v1/account.log) ended before reading mesh data because the synthetic test expected one rounding of 156.25. Intermediate integer truncations of the original 500-unit impulse give 155 after five halvings. The test now checks the stepwise value along both axes. The other self-checks exercise lack of coverage, the last allowed unit, a charged proxy error, inside, outside and uncertain trims, a plane and an interior bulge. In the first independent point check the printed distance to the ring was clipped at one UV unit by its initializer. The saved version starts above the full domain diameter and records 1.502137118. The inside test and both distances were unchanged.

The coverage result is conditional on the nominal domain of this imported geometry. It says nothing about whether two unsewn supports belong to the same body, preservation of a physical feature, solution validity, or the choice of a production operator. The solver's own certificate remains incomplete for this private reconstruction.

## Audit of the two CAD imports

[The M6 topology probe](join.cpp) reads the same file three times using the OCCT version of the study. Results in [join.log](join.log) refer to independent, disposable shapes in memory. The import has 8 faces, 30 edges, zero shared pairs and zero shells. The two sewing checks use `Precision::Confusion()` in mm, once without and once with local OCCT tolerances, excluding non-manifold stitching. They give the same four pairs (0/3, 0/6, 2/5, 3/6), two shells and 22 free edges. All eight supports retain their original handles, which alone cannot establish trim equivalence. Neither trial joins 0/1, 1/4, 1/2 or 4/5 required by the experimental reconnections. No sewed file was written.

The [curve-on-surface diagnostic](discrepancy.cpp) compares each 3D edge at a fixed parameter with its image through the p-curve on the incident face. The edge precision in the table comes from the OCCT import. It is separate from remeshing tolerances. `BRepCheck_Analyzer` in exact mode is an OCCT diagnostic, not a mathematical global extremum proof. The code reevaluates both sides at the parameter returned by `BRepLib_CheckCurveOnSurface`. The loader maps only nondegenerate edges with a nonempty 3D curve interval.

| Import | Eligible incidences | Direct discrepancies above edge precision in mm import / after solver scaling | Sampled mode / exact mode |
|---|---:|---:|---|
| [M6 IGES](two/iges.log) | 30 | 6 / 6 | valid / invalid |
| [HLPW5 STEP](two/step.log) | 288 | 122 / 113 | valid / invalid |

On M6 the affected edges are 5, 6, 7 on face 1 and 17, 18, 19 on face 4. In both units the peak at the reported parameters is 0.000510 mm. Face-level checks include `InvalidCurveOnSurface` and `InvalidSameParameterFlag`. This discrepancy is small compared with the 0.1 mm wall tolerance and gives no authorization to join supports. The CAD model in the coverage test uses the surface p-curves at their exported parameters. It does not substitute the 3D curves for the trim.

On HLPW5 the first probe [689177](paired/account.log) counted all 151 raw STEP edges against 144 solver edges. Applying the same filter as `CADModel3D::Load` excluded exactly seven degenerate edges, retained all 144 usable edges and verified both uses of each in [689178](two/account.log). At solver scale the two largest discrepancies at the same parameter were 1.298614 mm on edge 75, face 18 and 0.520932 mm on edge 55, face 7. These comparisons do not measure the shortest distance between two curves.

### Same points with independently chosen parameters

The [second job](match/complete.log) uses the identical 3D source point on each curve and allows the parameter on the other curve to move over its own interval. It does this in both directions. Each returned position on the other curve gives an **upper bound at this point only**. A large bound cannot establish a separation. [summary.py](summary.py) verifies the two input sets and the identity of every original field on all 636 records before generating [summary.log](summary.log).

| Case at solver units | Edge / face | Same parameter, mm | 3D to surface trace, mm | Surface trace to 3D, mm |
|---|---|---:|---:|---:|
| STEP | 75 / 18 | 1.298614 | 0.001199 | 0.000982 |
| STEP | 55 / 7 | 0.520932 | 0.000286 | 0.000310 |
| STEP | 138 / 32 | 0.011624 | 0.011624 | 0.011624 |
| STEP | 142 / 32 | 0.002844 | 0.002843 | 0.002843 |

The largest of the two bounds among the original trial positions is 0.046837 mm for STEP and 0.000507 mm for IGES, below even the smallest applicable wall tolerance of 0.127 mm and 0.1 mm respectively. 45 of 288 STEP uses and 4 of 30 IGES uses still have at least one such bound larger than the edge's own precision. The data do not establish a geometric discontinuity of that size. The two large values in the first column are mainly parameter mismatch. Do not equate 3D edge and p-curve parameters without validation, enlarge geometry tolerances or infer smooth connectivity from distance alone.

The existing SU2 `ProjectOnEdgeInInterval` projects against a 3D curve. The trim samples in `CertifyHausdorff` start on a p-curve and evaluate its face. The difference at a shared numerical parameter does not establish that one of these paths causes the mesh defects. It is an input check relevant to any future cross-support mapping.

### Reproduction of the input checks

Use the prior compiler wrapper as for charts, with name `join`, followed by `./join ../AileM6_with_thick_TE.igs`. To reproduce the first paired run, take `check.sge` and `discrepancy.cpp` from c44a45de31 in a fresh subdirectory and use [this manifest](two/inputs.sha256). The second version also checks alternate parameters. The build in [689179](match/account.log) and the separate [wrapper retry](match/compile.time) hit the 120 s compile limit before running any test. The compiler was in disk wait during the retry. [Direct linkage](direct.sh) against the same OCCT installation took [66.39 s](match/direct.time) within that limit. [689186](match/complete.log) used [the verified binary](match/binary.sha256) for 57 s on a single slot. To reproduce it, put the current sources and [manifest](match/inputs.sha256) in the match subdirectory, use the compiler paths from [the script](match/prebuilt.sge), run `bash direct.sh`, then submit `prebuilt.sge`. Run `python3 -B summary.py` from the parent after verifying both output manifests.

The [cleanup receipt](retired.log) records the exact 17 generated files retired from this study after terminal checks. Inputs, proof logs, source and the pinned reconstruction state remain available.
