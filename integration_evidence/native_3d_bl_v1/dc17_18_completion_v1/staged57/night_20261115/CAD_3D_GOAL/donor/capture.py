"""Stop both steady drivers at the same handoff to the native remesher."""
from pathlib import Path
import json
import shlex
import subprocess
import sys

assert __debug__
home=Path.cwd()
label=sys.argv[1]
folder=home/label
study=home.parent/{"baseline":"goal_build3","candidate":"goal_life1"}[label]
build=study/"build"
key="SU2_CFD/src/drivers/CSinglezoneDriver.cpp"
cfg,=[v for v in json.loads((build/"compile_commands.json").read_text()) if v["file"].endswith(key)]
src=build/cfg["file"]
assert src.samefile(study/"src"/key)
raw=src.read_text()
stop="    const auto mesh = remesher->Remesh(*config, *geometry_container[ZONE_0][INST_0][MESH_0],"
sample="  native3d->SetBLWallH0Samples(std::move(samples));"
begin="    PopulateBLWallH0Samples(*config, *geometry_container[ZONE_0][INST_0][MESH_0],"
assert raw.count(sample)==1 and raw.count(stop)>=1
here=raw.index(begin,raw.index("    if (iCycle == nCycles) break;"))
end=raw.index(stop,here)
assert ("ReleaseHostValues();" in raw[here:end])==(label=="candidate")
probe=r"""
    const auto rss = []() {
      std::ifstream info("/proc/self/status");
      std::string key;
      while (info >> key) {
        if (key == "VmRSS:") {unsigned long amount=0; info >> amount; return amount;}
        info.ignore(std::numeric_limits<std::streamsize>::max(),'\n');
      }
      throw std::runtime_error("RSS unavailable");
    };
    const auto beforeRelease = rss();
"""
capture=r"""
    {
      const auto afterRelease = rss();
      auto* geo=geometry_container[ZONE_0][INST_0][MESH_0];
      auto** solvers=solver_container[ZONE_0][INST_0][MESH_0];
      auto* flow=solvers[FLOW_SOL];
      auto* turb=solvers[TURB_SOL];
      if (!flow || !turb || iCycle!=0 || nIter!=1) throw std::runtime_error("Wrong donor");
      std::ofstream state("state-"+std::to_string(rank)+".bin",std::ios::binary);
      state.exceptions(std::ios::badbit | std::ios::failbit);
      std::array<double,16> fields;
      for(unsigned long p=0;p<geo->GetnPoint();++p) {
        fields[0]=double(geo->nodes->GetGlobalIndex(p));
        for(unsigned j=0;j<3;++j) fields[j+1]=SU2_TYPE::GetValue(geo->nodes->GetCoord(p,j));
        for(unsigned j=0;j<5;++j) fields[j+4]=SU2_TYPE::GetValue(flow->GetNodes()->GetSolution(p,j));
        fields[9]=SU2_TYPE::GetValue(turb->GetNodes()->GetSolution(p,0));
        for(unsigned j=0;j<6;++j) fields[j+10]=SU2_TYPE::GetValue(flow->GetNodes()->GetMetric(p,j));
        state.write(reinterpret_cast<const char*>(fields.data()),sizeof(fields));
      }
      state.close();
      std::ofstream stats("donor-"+std::to_string(rank)+".txt");
      stats.exceptions(std::ios::badbit | std::ios::failbit);
      stats<<geo->GetnPoint()<<' '<<geo->GetnPointDomain()<<' '<<beforeRelease<<' '<<afterRelease
           <<' '<<flow->GetIterLinSolver()<<' '<<turb->GetIterLinSolver()<<' '<<std::setprecision(17)
           <<SU2_TYPE::GetValue(flow->GetResLinSolver())<<' '<<SU2_TYPE::GetValue(turb->GetResLinSolver())<<'\n';
      stats.close();
      break;
    }
"""
samples=r"""
  std::ofstream out("height-"+std::to_string(SU2_MPI::GetRank())+".bin",std::ios::binary);
  out.exceptions(std::ios::badbit | std::ios::failbit);
  for(const auto& row:samples) out.write(reinterpret_cast<const char*>(row.data()),sizeof(row));
  out.close();
"""
text=(raw[:here]+probe+raw[here:end]+capture+raw[end:]).replace(sample,samples+sample)
modified=folder/src.name
modified.write_text("#include <fstream>\n#include <iomanip>\n#include <limits>\n"+text)
flags=shlex.split(cfg["command"])
link=shlex.split(subprocess.check_output(
    ["../src/ninja","-f","candidate.ninja","-t","commands","SU2_CFD/src/SU2_CFD"],
    cwd=build,universal_newlines=True).splitlines()[-1])
assert link[1:3]==["-o","SU2_CFD/src/SU2_CFD"]
obj=str(modified.with_suffix(".o"))
subprocess.run(flags[:flags.index("-MD")]+["-iquote",str(src.parent),"-c",str(modified),"-o",obj],cwd=build,check=True)
subprocess.run([link[0],"-o",str(folder/"driver"),obj]+link[3:],cwd=build,check=True)
