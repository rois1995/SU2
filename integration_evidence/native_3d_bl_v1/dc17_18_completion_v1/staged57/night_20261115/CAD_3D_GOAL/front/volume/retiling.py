"""Install a transactional change of exterior connectivity in the movement solve."""
from move import once

def install(s):
    head=s.index('BLMultiStitchResult ExtrudeAndStitchBLMultiLayer(')
    s=s[:head]+'#include "CNativeLocalBLVolume.inc"\n\n'+s[head:]
    start=s.index('  struct VolCellRef {',head)
    end=s.index('  std::vector<VolCellRef> vol_cells;',start)
    s=s[:start]+'''  bool all_sensors = true;
  Id reserved = 0;
'''+s[end:]
    s=once(s,'    VolCellRef vc;', '''    all_sensors = all_sensors && row.sensor_present;
    VolCellRef vc;''')
    s=once(s,'      std::vector<size_t> touched, rejected;', '''      std::vector<size_t> touched, rejected;
      uint64_t obstacles = 0;''')
    s=once(s,'      for (unsigned sweep = 0;; ++sweep) {','      for (unsigned sweep = 0;;) {')
    s=once(s,'        if (!bad || sweep == 12) break;', '''        obstacles = bad;
        if (!bad) break;
        // Preserve the regular advance whenever the exterior alone can
        // accommodate it. Carry its active constraints into the larger space.
        if (sweep == 12) {
          if (slide || layer == 1) break;
          slide = true;
          sweep = 0;
        }''')
    s=once(s,'        if (correction.empty()) break;', '''        if (correction.empty()) {
          if (slide || layer == 1) break;
          slide = true;
          sweep = 0;
          continue;
        }
        ++sweep;''')
    s=once(s,'      std::vector<uint8_t> stop_wall_local(nv, 0);','''      front::Retiling patch;
      const bool reconnect = layer > 1 && obstacles;
      if (reconnect) {
        rows::Local(world, [&] {
          if (all_sensors)
            patch.Propose(vol_cells, cur_pos, du, options.min_outer_tet_ratio, rejected);
        });
      }
      std::vector<uint8_t> stop_wall_local(nv, 0);''')
    s=once(s, '''        any_stopped = true;
      }
    }
    if (any_stopped) {''','''        any_stopped = true;
      } else if (reconnect) {
        // Unresolved obstacles on any owner discard the entire trial. Only an
        // accepted advance may change the stencil used at the next station.
        const Id width = world.reduce<uint64_t>(patch.fresh.size(), CPassiveComm::Op::MAX);
        if (!width || width > (std::numeric_limits<Id>::max() - next_cid) / world.size)
          throw std::overflow_error("Invalid BL exterior cell numbering.");
        rows::Local(world, [&] {
          std::sort(patch.old.rbegin(), patch.old.rend());
          for (auto i : patch.old) {
            vol_cells[i] = vol_cells.back();
            vol_cells.pop_back();
            min_vol_ratio[i] = min_vol_ratio.back();
            min_vol_ratio.pop_back();
          }
          for (size_t j = 0; j < patch.fresh.size(); ++j) {
            const Id cid = next_cid + 1 + width * world.rank + j;
            vol_cells.push_back({cid, patch.fresh[j]});
            min_vol_ratio.push_back(options.min_outer_tet_ratio);
          }
          gradients.resize(vol_cells.size());
        });
        next_cid += width * world.size;
        reserved += width * world.size;
      }
    }
    if (any_stopped) {''')
    s=once(s,'  result.generated_tets = size_t(next_cid - cell_id_base);',
             '  result.generated_tets = size_t(next_cid - cell_id_base - reserved);')
    start=s.index('  staged.insert(working.begin(), working.end());',head)
    end=s.index('    bool touches_outer_skin = false;',start)
    s=s[:start]+'''  // Keep the donor immutable until both the exterior and the BL are valid.
  std::unordered_map<FaceKey, SU2Native3D::FacetBinding, FaceKeyHash> bindings;
  if (reserved) {
    for (const auto& entry : working) {
      const auto& original = entry.second;
      for (unsigned j = 0; j < 4; ++j) {
        if (!original.physical[j].present) continue;
        const auto& v = original.cell.v;
        bindings.emplace(MakeFaceKey(v[(j + 1) % 4].id, v[(j + 2) % 4].id, v[(j + 3) % 4].id),
                         original.physical[j]);
      }
    }
  }
  size_t local_bad = 0;
  auto hint = staged.begin();
  for (const auto& vc : vol_cells) {
    const bool created = vc.cid > cell_id_base;
    const auto installed = staged.emplace_hint(hint, vc.cid, created ? OwnedCell{} : working.at(vc.cid));
    hint = std::next(installed);
    auto& row = installed->second;
    if (created) {
      row.cell.id = vc.cid;
      row.sensor_present = true;
      for (unsigned k = 0; k < 4; ++k) {
        row.cell.v[k].id = local_pids[vc.pts[k]];
        row.sensor[k] = local_sensor[vc.pts[k]];
      }
    }
'''+s[end:]
    prefix,s=s[:head],s[head:]
    s=once(s,'      const FaceKey fk = MakeFaceKey(orig.cell.v[fidx[f][0]].id, orig.cell.v[fidx[f][1]].id, orig.cell.v[fidx[f][2]].id);','''      const auto face = fidx[f];
      const auto fk = MakeFaceKey(local_pids[vc.pts[face[0]]], local_pids[vc.pts[face[1]]], local_pids[vc.pts[face[2]]]);
      if (created) {
        const auto it = bindings.find(fk);
        if (it != bindings.end()) row.physical[f] = it->second;
      }''')
    s=once(s,'  const uint64_t global_bad =\n      (world.size > 1) ? CPassiveComm::Allreduce(uint64_t(local_bad),',
      '''  if (staged.size() != vol_cells.size() + st.inserted_bl_tets) ++local_bad;
  const uint64_t global_bad =
      (world.size > 1) ? CPassiveComm::Allreduce(uint64_t(local_bad),''')
    return prefix+s
