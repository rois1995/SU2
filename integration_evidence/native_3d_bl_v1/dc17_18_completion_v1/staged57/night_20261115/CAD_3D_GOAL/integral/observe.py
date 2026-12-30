"""Insert export labels at emission. Index only after the actual transition and the height audit."""
from pathlib import Path
assert __debug__

def compose(original,contact,step):
    def take(first,last):
        return ''.join(contact.splitlines(True)[first-1:last])
    def insert(text,needle,extra):
        assert text.count(needle)==1,needle
        return text.replace(needle,extra+needle)
    code=insert(original,"BLMultiStitchResult ExtrudeAndStitchBLMultiLayer(",take(1764,1821))
    code=insert(code,"  auto emit = [&](const BLExtrudedTet& et,",take(2294,2297))
    code=insert(code,"    staged.emplace_hint(staged.end(), et.cell.id, std::move(oc));",take(2337,2346))
    assert "interior.Add(" not in code and code.count('interior.labels.push_back')==1
    driver=''.join(step.splitlines(True)[5812:])
    assert driver.startswith('#include "../../../include/adaptation/CNativeCADReference3D.hpp"')
    def substitute(a,b,c):
        nonlocal driver
        assert driver.count(a)==1,a
        lo=driver.index(a)
        driver=driver[:lo]+c+driver[driver.index(b,lo+len(a)):]
    driver=driver.replace("19073*1024","6*24*1024*1024").replace("size_t(19073)","size_t(24*1024)")
    driver=driver.replace("Constrain(target[j],n,step[j])","ConstrainNormal(target[j],n,step[j])")
    driver=driver.replace("    {\n      SU2NativeGeometry::AtlasBudget verify;","    if (!metric) {\n      SU2NativeGeometry::AtlasBudget verify;")
    driver=insert(driver,'      if (workers.rank==0) {\n        const char* save_prebl_env=',"    if (!metric) {\n")
    driver=insert(driver,"    // CAD-3D / CAD-4A: populate","    }\n")
    assert driver.count('if (!metric) {')==2
    substitute('    const auto normal=bl::study::Normals','    receipt(workers,"frame"','')
    substitute("    std::unordered_map<Id,size_t> root_column;","    Owned outer_cells;","")
    audit=next(row for row in driver.splitlines(True) if 'const auto audit=bl::VerifyBLFirstHeights(' in row)
    driver=driver.replace(audit,'')
    substitute("      if (!outer_skin_h.empty()) {","    bl::study::CheckLayers",'''    bl::ApplyBLTransition(workers,wall,frame,specs,ms.extrusion,mopts.max_layers,outer_cells,working);
    receipt(workers,"transition",start);
'''+audit+'''    receipt(workers,"heights",start);
    auto label=records.labels.begin();
    for (auto it=working.begin(); it!=working.end();) {
      auto current=it++;
      if (label==records.labels.end()) throw std::runtime_error("Missing export label");
      bl::BLExtrudedTet et{};
      et.cell.id=current->first;
      et.wall_tri=label->face;
      et.layer_id=label->layer;
      ++label;
      if (records.Add(current->second,et,p_base+10)) working.erase(current);
    }
    if (label!=records.labels.end()) throw std::runtime_error("Excess export labels");
    decltype(records.slot)().swap(records.slot);
''')
    return code+"\n"+driver
