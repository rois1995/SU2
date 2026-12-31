"""Small signed-volume and replacement accounting test for the full-cycle reader."""
import contextlib
import os
from pathlib import Path
import tempfile

import numpy as np
from check import grid, totals


assert __debug__
here = Path.cwd()
with tempfile.TemporaryDirectory() as temp:
    try:
        os.chdir(temp)
        points = np.vstack((np.zeros((1, 3)), np.eye(3)))
        tet = "NDIME= 3\nNELEM= 1\n10 0 1 2 3 0\nNPOIN= 4\n"
        tet += "".join(" ".join(map(str, [*p, i])) + "\n" for i, p in enumerate(points))
        tet += "NMARK= 1\nMARKER_TAG= Wall\nMARKER_ELEMS= 4\n5 0 1 2\n5 0 2 3\n5 0 3 1\n5 1 3 2\n"
        Path("test.su2").write_text(tet)
        assert grid("test.su2", points, 1) == {"Wall": 4}
        Path("test.su2").write_text(tet.replace("10 0 1", "10 1 0"))
        with contextlib.suppress(AssertionError):
            grid("test.su2", points, 1)
            raise RuntimeError("Missed inversion")
        for r in range(6):
            Path(f"layers-1-{r}.csv").write_text("1,6,1,1,2,1,2,3,1,1,1,1,1,5,0,0,0,0,0\n")
            Path(f"census-1-{r}.csv").write_text("1,8,0,0,0,0,0,1\n257,7,0,0,1,0,1,2\n")
            for tag in ("before", "after"):
                Path(f"outer-{tag}-1-{r}.csv").write_text("total,7,0,0,1,0,1,0.2,0.05,2\n")
        assert totals(1, dict(row_bad_before=12, row_removed=18, row_inserted=30, row_bad_after=6,
                              row_unmeasured="0", bl_tets=48, final_layers=48, final_layer_rejected=0,
                              final_cells=90, strict_shape=0, strict_large=6, strict_rejected=6)) == (6, 90)
    finally:
        os.chdir(here)
