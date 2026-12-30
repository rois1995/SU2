"""Produce a separate candidate tree. Verify the four whole inputs before applying changes."""
from hashlib import sha256
from pathlib import Path
import shutil
import sys
assert __debug__
root=Path(sys.argv[1])
target=Path(sys.argv[2])
local=Path('Common/src/adaptation/native_local')
h=Path('Common/include/adaptation/CNativeLocalBL3D.hpp')
b=local/'CNativeLocalBL3D.cpp'
r=local/'CNativeLocalBLRows.inc'
e=local.parent/'native_engine3d/NativeRemeshRun.inc'
def read(filename,key):
    text=(root/filename).read_text()
    assert sha256(text.encode()).hexdigest()==key,filename
    return text
def save(filename,text):
    path=target/filename
    path.parent.mkdir(parents=True,exist_ok=True)
    assert not path.is_symlink() and (root/filename).resolve()!=path.resolve()
    path.write_text(text)
def change(text,anchor,replacement):
    assert text.count(anchor)==1,anchor
    return text.replace(anchor,replacement)
def before(text,anchor,part):
    return change(text,anchor,part+'\n'+anchor)
def after(text,anchor,part):
    return change(text,anchor,anchor+'\n'+part)

hdr=read(h,'7e7fa9956b6eb1559df0dc86ca276d58a93e4b125d22f4b3f23633d12a93e0ba')
bl=read(b,'6677c6f7a818f8fa783f020ec73f06ffc63821a62b9abc8d91b8fd008901163b')
rows=read(r,'f5d19aaa65a35becac944ab760de97e5bbbb74d609112bd165bd9296ca90c8bc')
engine=read(e,'ec939dde7e2eff0348646cc0ed75596cf2fef7777b0b86b823acd5ec524ff20a')
hdr=after(hdr,'struct BLWallFrame {','''  std::vector<std::array<uint32_t, 4>> ridges;  ///< Directed convex edges with their left and right panels.
  std::vector<uint32_t> rim;                   ///< Sites on the open boundary of the wall mesh.''')
hdr=before(hdr,'  std::vector<BLRowCell> local_rows;', '''  struct Strip {
    BLRowCell cell;
    std::array<double, 3> normal;
  };
  std::vector<Strip> strips;
  std::unordered_map<uint64_t, std::array<double, 3>> panel_normal;
  std::vector<uint32_t> source;                 ///< Parent column of each site on a changed skin.
  std::vector<std::array<double, 3>> skin_normal;
  std::vector<uint8_t> released;                ///< First split station, zero for conventional columns.
  size_t extra_sites = 0;''')
hdr=change(hdr,'elastic volume displacement + 1-to-1 stitching','elastic volume displacement + conforming stitching')
hdr=change(hdr,'multi-layer BL stack 1-to-1 into working','adaptive multi-layer BL stack into working')
bl=after(bl,'#include "Eigen/Cholesky"','#include "Eigen/SparseCholesky"')
bl=change(bl,'''    if (ef.f1 == UINT32_MAX) continue;
    const uint32_t u = uint32_t(ek >> 32), v = uint32_t(ek & 0xffffffffULL);''',
'''    const uint32_t u = uint32_t(ek >> 32), v = uint32_t(ek & 0xffffffffULL);
    if (ef.f1 == UINT32_MAX) {
      frame.rim.push_back(u);
      frame.rim.push_back(v);
      continue;
    }''')
bl=after(bl,'    const uint8_t kind = concave ? 2 : 1;', '''    if (!concave) {
      const auto j = std::find(t0.begin(), t0.end(), u) - t0.begin();
      if (t0[(j + 1) % 3] == v)
        frame.ridges.push_back({u, v, ef.f0, ef.f1});
      else
        frame.ridges.push_back({v, u, ef.f0, ef.f1});
    }''')
bl=before(bl,'  // 3. Concave sharp-edge thickness limit:', '  std::sort(frame.ridges.begin(), frame.ridges.end());')
local_step=rows[rows.index('// A local failure'):rows.index('using Sides =')]
rows=change(rows,local_step,'')
bl=before(bl,'BLMultiStitchResult ExtrudeAndStitchBLMultiLayer(', 'namespace {\nnamespace rows {\n'+local_step.rstrip()+
          '\n}  // namespace rows\n}  // namespace\n\n'+
          '\n'.join('#include "CNativeLocalBL'+x+'.inc"' for x in ('Front','Sections','Stars'))+'\n')
bl=after(bl,'  auto& res = result.extrusion;', '  std::vector<std::vector<Id>> stations;')
bl=change(bl,'    res.layers_built = layer;\n  }\n\n  front.BuildIndex();\n  result.generated_tets',
          '    if (!frame.ridges.empty()) stations.push_back(front.vertex_ids);\n    res.layers_built = layer;\n  }\n\n  front.BuildIndex();\n  result.generated_tets')
bl=before(bl,'  for (Id id : wall.vertex_ids) st.protection.wall_vertices.insert(id);',Path('adapt.inc').read_text())
bl=change(bl,'  const auto& skin = extrusion.outer_skin;\n  const auto nv = wall.coords.size();',
'''  const auto& skin = extrusion.outer_skin;
  const auto nv = wall.coords.size();
  const auto ns = skin.coords.size();''')
bl=change(bl,'  for (size_t i = 0; i < nv; ++i) {\n    const Id id = skin.vertex_ids.at(i);',
'''  if (!extrusion.source.empty()) {
    height.resize(ns);
    normal.resize(ns);
    for (size_t i = 0; i < ns; ++i) {
      if (i >= nv) height[i] = height.at(extrusion.source.at(i));
      if (Norm(extrusion.skin_normal.at(i)) > 0.) normal[i] = extrusion.skin_normal[i];
    }
  }
  for (size_t i = 0; i < ns; ++i) {
    const Id id = skin.vertex_ids.at(i);''')
rows=change(rows,'const BLRowCell& source) {','const BLRowCell& source, const Vec3* strip = nullptr) {')
rows=change(rows,'''    if (!(Norm(area) > 0.)) throw std::runtime_error("Undefined BL row normal.");
    const auto normal = Scale(area, 1. / Norm(area));''',
'''    const auto key = (uint64_t(source.panel) << 8) | source.level;
    const auto plane = extrusion.panel_normal.find(key);
    if (!strip && plane == extrusion.panel_normal.end() && !(Norm(area) > 0.))
      throw std::runtime_error("Undefined BL row normal.");
    const auto normal = strip ? *strip : plane != extrusion.panel_normal.end() ? plane->second
                                                                              : Scale(area, 1. / Norm(area));''')
rows=change(rows,'layers.size() < extrusion.local_rows.size()', 'layers.size() < extrusion.local_rows.size() + extrusion.strips.size()')
rows=change(rows,'    changes.unmeasured = layers.size() - extrusion.local_rows.size();','''    changes.unmeasured = layers.size() - extrusion.local_rows.size() - extrusion.strips.size();
    for (const auto& strip : extrusion.strips) {
      const auto& source = strip.cell;
      const rows::RowMetric field(wall, frame, specs, extrusion, source, &strip.normal);
      auto measured = layers.at(source.id);
      for (unsigned j = 0; j < 4; ++j)
        measured.sensor[j] = field.At(rows::Column(source.corners, j), measured.sensor[j]);
      rows::Quality check;
      check.Count(measured);
      changes.before += check.any;
      changes.after += check.any;
    }''')
rows=after(rows,'    for (auto& vote : active) vote = (vote == 6 || vote == 10);','''    // An opened crease bounds an angular strip. Its two sides no longer
    // refer to the same edge and must not share a prism bisector.
    if (!extrusion.released.empty()) {
      const auto split = [&](uint32_t v) { return extrusion.released[v] && extrusion.released[v] <= k + 1; };
      for (const auto& edge : frame.ridges) {
        if (!split(edge[0]) && !split(edge[1])) continue;
        const auto f = edge[2];
        for (unsigned j = 0; j < 3; ++j)
          if (wall.triangles[f][j] == edge[0]) active[edges[f][j]] = 0;
      }
    }''')
engine=change(engine,'''      exact_bl_pts = 0;
      for (size_t v = 0; v < wall.coords.size(); ++v) {
        const auto& a = wall.coords[v];''','''      exact_bl_pts = ms.extrusion.extra_sites;
      for (size_t v = 0; v < ms.extrusion.outer_skin.coords.size(); ++v) {
        const auto source = v < wall.coords.size() ? v : ms.extrusion.source.at(v);
        const auto& a = wall.coords[source];''')
engine=change(engine,'        exact_bl_pts += 1u + nlay;', '        if (v < wall.coords.size()) exact_bl_pts += 1u + nlay;')
for name in ('Front','Sections','Stars'):
    name='CNativeLocalBL'+name+'.inc'
    save(local/name,Path(name).read_text())
for file,text in [(h,hdr),(b,bl),(r,rows),(e,engine)]:save(file,text)
