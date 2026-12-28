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
