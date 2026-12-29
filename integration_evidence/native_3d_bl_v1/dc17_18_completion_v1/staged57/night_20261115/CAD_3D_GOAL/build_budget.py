"""Private first-event trial using the same wall and volume normalizer as the saved-base path."""
from hashlib import sha256
from pathlib import Path

source = Path("build_coordinate.py").read_bytes()
assert __debug__ and sha256(source).hexdigest()=="196b44a85277dbe4e2f460beb2e39ca0df941f0d9f06cb796584ce884f76858e"
exec(source.decode().rsplit("observer.main()",1)[0])


def normalized(unit, sha):
    text = coordinated(unit,sha)
    if unit == bl:
        # Keep the flow-column cap off the geometric part of the target.
        text = change(text, "const double h_floor = std::max(10.0 * eps, hmin_g);",
                      "const double h_floor = specs[frame_base.vertex_spec[v]].hmin;")
        return text
    if unit != run:
        return text
    i = text.index("        double max_rows = 1.0;",text.index("    if (!pre_has_bl) {"))
    j = text.index("        const char* prebl_load",i)
    start = text.index("          auto checkpoint = ",j)
    end = text.index('          checkpoint("input.bin");',start)
    capture = text[start:end]
    text = text[:start]+text[end:]
    # Recreate the legacy input to allow byte comparison, then restore exactly the same raw tensors.
    test = """
        {
          using Sensors = decltype(working.begin()->second.sensor);
          std::vector<Sensors> raw;
          raw.reserve(working.size());
          for (const auto& entry : working) raw.push_back(entry.second.sensor);
          checkpoint("raw.bin");
""" + text[i:j] + """
          checkpoint("control.bin");
          size_t p = 0;
          for (auto& entry : working) entry.second.sensor = raw.at(p++);
        }
        const double start_post = workers.seconds();
        const auto proj = bl::ProjectMetricOntoBLFreeBase(
            workers, working, working, *preparation.pending->state.original, marker_to_spec, specs,
            SU2_TYPE::GetValue(config.GetAdap_Complexity()), control.surface_tolerance,
            config.GetAdap_Hausd_Aniso(), 0., samples);
        if (!proj.valid) {
          trial.detail = "Fresh wall metric failed " + proj.reason;
          return false;
        }
        proj_alpha = proj.sensor_scale_alpha;
        proj_alpha_outer = proj.outer_scale_alpha;
        proj_p1_hits = proj.p1_hits;
        proj_fb_hits = proj.fallback_hits;
        proj_col_hits = proj.column_hits;
        t_proj = workers.seconds() - start_post;
"""
    return text[:i]+capture+test+text[j:]


observer.read = normalized
observer.main()
