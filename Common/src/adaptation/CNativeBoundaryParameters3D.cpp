/*!
 * \file CNativeBoundaryParameters3D.cpp
 * \brief Boundary-only parameter deltas with exact finite-facet boundary conservation.
 * SPDX-License-Identifier: LGPL-2.1-or-later
 */
#include "../../include/adaptation/CNativeBoundary3D.hpp"
#include "../../include/adaptation/CNativeCADReference3D.hpp"
#include "../../include/adaptation/CNativeDistributed2D.hpp"
#include "../../include/adaptation/CNativeCurvedAtlas3D.hpp"
#include "../../include/adaptation/CNativeGeometryBackend3D.hpp"
#include "../../include/adaptation/CNativeGeometryCertificates3D.hpp"
#include "../../include/adaptation/CNativeCurvedReference.hpp"
#include "../../include/adaptation/CNativeTimerTree3D.hpp"
#include "../../include/adaptation/CTransferMemory.hpp"
#include "CNativePredicates3D_internal.hpp"
#include <algorithm>
#include <atomic>
#include <cfenv>
#include <chrono>
#include <functional>
#include <cmath>
#include <cstdlib>
#include <cstring>
#include <iomanip>
#include <iostream>
#include <limits>
#include <mutex>
#include <new>
#include <optional>
#if defined(__SSE2__)
#include <xmmintrin.h>
#endif
namespace SU2Native3D {
namespace {
using State=BoundaryParameterState;
State::Coordinate PointKey(Point p){auto f=[](double v){return std::abs(v)<1e-300?0.0:v;};return {f(p.x),f(p.y),f(p.z)};}
Face FaceKey(Face f){std::sort(f.begin(),f.end());return f;}
Face FaceOrder(Face f){const auto first=std::min_element(f.begin(),f.end());std::rotate(f.begin(),first,f.end());return f;}
bool EqualDouble(double a,double b){uint64_t x,y;std::memcpy(&x,&a,8);std::memcpy(&y,&b,8);return x==y;}
bool Equal(const BoundaryPoint& a,const BoundaryPoint& b) {
  return a.node.id==b.node.id && EqualDouble(a.node.p.x,b.node.p.x)&&EqualDouble(a.node.p.y,b.node.p.y)&&EqualDouble(a.node.p.z,b.node.p.z)&&
    a.binding.dimension==b.binding.dimension&&a.binding.feature==b.binding.feature&&a.binding.version==b.binding.version&&
    EqualDouble(a.binding.u,b.binding.u)&&EqualDouble(a.binding.v,b.binding.v);
}
template<class M>size_t MapBytes(const M& m){return transfer_memory::Mul(m.size(),sizeof(typename M::value_type)+4*sizeof(void*));}
void BoundaryIds(const Patch& patch,std::set<Id>& used){for(const auto& f:patch.surface)used.insert(f.v.begin(),f.v.end());}
using namespace SU2NativeGeometry;
bool Equal(const ExactRatio& a,const ExactRatio& b){return a.negative==b.negative&&a.numerator==b.numerator&&a.denominator==b.denominator;}
bool Equal(const ExactBary& a,const ExactBary& b){return Equal(a.u,b.u)&&Equal(a.v,b.v);}
bool Equal(const EdgeTrace& a,const EdgeTrace& b) {
  return a.pieces.size()==b.pieces.size()&&std::equal(a.pieces.begin(),a.pieces.end(),b.pieces.begin(),[](const TracePiece& a,const TracePiece& b){
    return a.facet==b.facet&&Equal(a.first,b.first)&&Equal(a.last,b.last)&&Equal(a.end,b.end);});
}
bool Equal(const FaceCoverage& a,const FaceCoverage& b) {
  return a.pieces.size()==b.pieces.size()&&std::equal(a.pieces.begin(),a.pieces.end(),b.pieces.begin(),[](const CoveragePiece& a,const CoveragePiece& b){
    if(a.facet!=b.facet)return false;
    for(unsigned k=0;k<3;++k)if(!Equal(a.active[k],b.active[k])||!Equal(a.reference[k],b.reference[k]))return false;
    return true;});
}
constexpr uint64_t AtlasSchema=0x4e41544956454138ULL;
size_t RatioBytes(const ExactRatio& r){return transfer_memory::Add(transfer_memory::Bytes(r.numerator),transfer_memory::Bytes(r.denominator));}
size_t BaryBytes(const ExactBary& b){return transfer_memory::Add(RatioBytes(b.u),RatioBytes(b.v));}
bool AtlasActive(const State& s){return s.Mobility().identity || !s.Coverage().faces.empty() || !s.Coverage().traces.empty();}
void WriteRatio(SU2NativeBoundary2D::RecordStream& out,const ExactRatio& r) {
  uint64_t sign=r.negative,n=r.numerator.size(),d=r.denominator.size();out(sign,n,d);
  for(auto limb:r.numerator)out(limb);for(auto limb:r.denominator)out(limb);
}
void WriteBary(SU2NativeBoundary2D::RecordStream& out,const ExactBary& b){WriteRatio(out,b.u);WriteRatio(out,b.v);}
void WriteAtlas(SU2NativeBoundary2D::RecordStream& out,const BoundaryCoverage& c,const MobilityPolicy& p) {
  uint64_t schema=1,version=p.version,id=p.identity,nr=p.roles.size(),nf=p.features.size(),nc=p.corners.size(),nb=p.bodies.size(),ns=p.sheets.size(),nt=c.traces.size(),np=c.faces.size();
  double angle=p.angle;out(schema,version,id,angle,nr,nf,nc,nb,ns,nt,np);
  for(const auto& row:p.roles){auto key=row.first,value=row.second;out(key,value);}
  for(const auto& row:p.features){auto key=row.first;auto value=row.second;out(key,value);}
  for(auto value:p.corners)out(value);
  for(const auto& row:p.bodies){auto key=row.first,value=row.second;out(key,value);}
  for(const auto& row:p.sheets){auto key=row.first,value=row.second;out(key,value);}
  for(const auto& row:c.traces){auto key=row.first;uint64_t n=row.second.pieces.size();out(key,n);
    for(const auto& piece:row.second.pieces){auto facet=piece.facet;out(facet);WriteBary(out,piece.first);WriteBary(out,piece.last);WriteRatio(out,piece.end);}}
  for(const auto& row:c.faces){auto key=row.first;uint64_t n=row.second.pieces.size();out(key,n);
    for(const auto& piece:row.second.pieces){auto facet=piece.facet;out(facet);for(const auto& b:piece.reference)WriteBary(out,b);for(const auto& b:piece.active)WriteBary(out,b);}}
}
void CheckRatio(const ExactRatio& r,AtlasBudget& b){std::string why;if(!ExactValidate(r,b,why))throw std::invalid_argument(why);}
void CheckBary(const ExactBary& r,AtlasBudget& b){CheckRatio(r.u,b);CheckRatio(r.v,b);}
void ReadRatio(SU2NativeBoundary2D::RecordStream& in,size_t bytes,ExactRatio& r,AtlasBudget& b) {
  uint64_t sign,n,d;in(sign,n,d);
  const auto count=transfer_memory::Add(n,d);
  if(sign>1 || !d || count==SIZE_MAX || count>(bytes-in.Size())/8 ||
      n>(b.maximum_integer_bits+31)/32 || d>(b.maximum_integer_bits+31)/32)
    throw std::invalid_argument("Invalid bounded atlas rational lengths/sign.");
  const auto needed=transfer_memory::Add(b.caller_bytes,transfer_memory::Mul(count,sizeof(uint32_t)));
  if(needed==SIZE_MAX || needed>b.maximum_bytes)throw std::length_error("Atlas rational storage exceeds admission.");
  r.negative=sign;r.numerator.resize(n);r.denominator.resize(d);
  for(auto& limb:r.numerator)in(limb);for(auto& limb:r.denominator)in(limb);CheckRatio(r,b);
}
void ReadBary(SU2NativeBoundary2D::RecordStream& in,size_t bytes,ExactBary& r,AtlasBudget& b){ReadRatio(in,bytes,r.u,b);ReadRatio(in,bytes,r.v,b);}
EdgeTrace ReverseTrace(const EdgeTrace& t,AtlasBudget& budget) {
  ExactRatio one,previous;std::string why;int comparison=0;
  if(!ExactInteger(1,one,budget,why))throw std::invalid_argument(why);
  if(t.pieces.empty())throw std::invalid_argument("Empty curved trace before reversal.");
  for(const auto& piece:t.pieces) {
    if(!ExactCompare(previous,piece.end,comparison,budget,why))throw std::invalid_argument(why);
    if(comparison>=0)throw std::invalid_argument("Invalid curved trace interval before reversal.");
    if(!ExactCompare(piece.end,one,comparison,budget,why))throw std::invalid_argument(why);
    if(comparison>0)throw std::invalid_argument("Invalid curved trace interval before reversal.");
    previous=piece.end;
  }
  if(comparison)throw std::invalid_argument("Incomplete curved trace before reversal.");
  EdgeTrace out;out.pieces.reserve(t.pieces.size());
  for(size_t i=t.pieces.size();i;--i){auto p=t.pieces[i-1];std::swap(p.first,p.last);
    const ExactRatio begin=i==1?ExactRatio{}:t.pieces[i-2].end;
    if(!ExactSubtract(one,begin,p.end,budget,why))throw std::invalid_argument(why);out.pieces.push_back(std::move(p));}
  return out;
}
FaceCoverage RotateCoverage(FaceCoverage cover,unsigned rotation,AtlasBudget& budget) {
  if(!rotation)return cover;ExactRatio one;std::string why;if(!ExactInteger(1,one,budget,why))throw std::invalid_argument(why);
  for(auto& piece:cover.pieces)for(auto& b:piece.active){ExactRatio third,temp;
    if(!ExactSubtract(one,b.u,temp,budget,why)||!ExactSubtract(temp,b.v,third,budget,why))throw std::invalid_argument(why);
    const std::array<ExactRatio,3> weights{third,b.u,b.v};b.u=weights[(rotation+1)%3];b.v=weights[(rotation+2)%3];}
  return cover;
}
size_t FaceBytes(const FaceCoverage& cover){size_t n=transfer_memory::Bytes(cover.pieces);for(const auto& piece:cover.pieces)for(const auto* triangle:{&piece.reference,&piece.active})for(const auto& b:*triangle)n=transfer_memory::Add(n,BaryBytes(b));return n;}
size_t TraceBytes(const EdgeTrace& trace){size_t n=transfer_memory::Bytes(trace.pieces);for(const auto& p:trace.pieces)n=transfer_memory::Add(n,BaryBytes(p.first),BaryBytes(p.last),RatioBytes(p.end));return n;}
void CheckPolicyCoverage(Id anchor,const FaceCoverage& cover,const MobilityPolicy& policy,
    const MappedFacetReference& geometry,AtlasBudget& budget,std::string& reason) {
  auto zero=[](const ExactRatio& value){return !value.negative&&value.numerator.empty()&&value.denominator.size()==1&&value.denominator.front()==1;};
  auto zero_weight=[&](const ExactBary& point,unsigned weight){
    if(weight==1)return zero(point.u);if(weight==2)return zero(point.v);
    ExactRatio sum;if(!ExactAdd(point.u,point.v,sum,budget,reason))throw std::invalid_argument(reason);
    return !sum.negative&&sum.numerator.size()==1&&sum.numerator.front()==1&&sum.denominator.size()==1&&sum.denominator.front()==1;
  };
  for(const auto& piece:cover.pieces) {
    if(!policy.identity) {if(piece.facet!=anchor)throw std::invalid_argument("Inactive mobility policy forbids cross-chart coverage.");continue;}
    if(policy.bodies.at(piece.facet)!=policy.bodies.at(anchor)||policy.sheets.at(piece.facet)!=policy.sheets.at(anchor))
      throw std::invalid_argument("Atlas coverage crosses a physical feature, marker interface, or body.");
    const auto& facet=geometry.Reference().Get(piece.facet);
    for(unsigned opposite=0;opposite<3;++opposite) {
      Edge edge{facet.v[(opposite+1)%3].id,facet.v[(opposite+2)%3].id};std::sort(edge.begin(),edge.end());
      if(!policy.features.count(edge))continue;
      for(unsigned k=0;k<3;++k){const unsigned next=(k+1)%3;
        if(!zero_weight(piece.reference[k],opposite)||!zero_weight(piece.reference[next],opposite))continue;
        bool boundary=false;for(unsigned weight=0;weight<3&&!boundary;++weight)
          boundary=zero_weight(piece.active[k],weight)&&zero_weight(piece.active[next],weight);
        if(!boundary)throw std::invalid_argument("Protected original feature lies inside an active physical face.");
      }
    }
  }
}
size_t PolicyBytes(const MobilityPolicy& policy){return transfer_memory::Add(MapBytes(policy.roles),MapBytes(policy.features),MapBytes(policy.corners),MapBytes(policy.bodies),MapBytes(policy.sheets));}
struct AtlasStorage {
  AtlasBudget* budget;size_t caller=0,ceiling=0;
  AtlasStorage(AtlasBudget* value,size_t live,size_t limit):budget(value) {
    if(!budget)return;caller=budget->caller_bytes;ceiling=budget->maximum_bytes;
    if(caller>ceiling)throw std::length_error("Invalid atlas scratch reservation.");
    const auto next=std::max(caller,live),cap=transfer_memory::Add(next,ceiling-caller);
    // A capacity allowance may saturate for an unlimited caller; the actual live request must remain finite.
    if(next==SIZE_MAX||next>limit)throw std::length_error("Atlas reserved live/scratch storage exceeds admission.");
    budget->peak_bytes=std::max(budget->peak_bytes,next);budget->caller_bytes=next;budget->maximum_bytes=std::min(cap,limit);
  }
  ~AtlasStorage(){if(budget){budget->caller_bytes=caller;budget->maximum_bytes=ceiling;}}
};
void WritePayload(SU2NativeBoundary2D::RecordStream& out,const State& state) {
  auto version=state.Geometry().Version(),revision=state.Revision();
  uint64_t np=state.Records().size(),nf=state.Surface().size(),policy=state.Geometry().ReferenceComponents();
  if(AtlasActive(state)){uint64_t magic=AtlasSchema,schema=state.EntityGeometry()?9:8,atlas=BoundaryAtlasBytes(state.Coverage(),state.Mobility());out(magic,schema,version,revision,np,nf,policy,atlas);if(schema==9){auto tolerance=state.GeometryTolerance();out(tolerance);}}
  else out(version,revision,np,nf,policy);
  for(auto row:state.Records())out(row.second.point);
  for(auto row:state.Surface())out(row.second);
  if(AtlasActive(state))WriteAtlas(out,state.Coverage(),state.Mobility());
}
void WriteSnapshot(SU2NativeBoundary2D::RecordStream& out,const State& state) {
  auto version=state.Geometry().Version(),revision=state.Revision();const auto& g=state.Geometry();
  uint64_t nf=g.Reference().Facets().size(),ne=g.Errors().size(),na=g.Reference().Affine().size(),np=state.Records().size(),ns=state.Surface().size();
  uint64_t policy=g.ReferenceComponents(),nc=g.Curves().size();out(version,revision,nf,ne,na,np,ns,policy,nc);
  for(auto row:g.Reference().Facets())out(row.second);
  for(auto row:g.Errors()){auto id=row.first;out(id,row.second);}
  for(auto row:g.Reference().Affine()){auto id=row.first;out(id,row.second);}
  for(auto row:g.Curves()){auto id=row.first;out(id,row.second);}
  for(auto row:state.Records()){auto id=row.first;out(id,row.second);}
  for(auto row:state.Surface())out(row.second);
  if(AtlasActive(state))WriteAtlas(out,state.Coverage(),state.Mobility());
  if(state.EntityGeometry()){uint64_t schema=9;auto tolerance=state.GeometryTolerance();out(schema,tolerance);}
}
}
AtlasBudget BoundaryAtlasBudget(size_t encoded,size_t ceiling,size_t caller) {
  using transfer_memory::Mul;using transfer_memory::Add;
  AtlasBudget budget;const auto words=Add(encoded/8,1);
  // Cubic limb-work envelope for canonical GCD/division; saturate at SIZE_MAX/4 for large (>5 MiB) atlases
  // while keeping strict byte/bit storage admission unchanged.
  const auto cubic_work=Mul(Mul(words,words),Mul(words,64));
  budget.maximum_work=(cubic_work==SIZE_MAX)?(SIZE_MAX/4):cubic_work;
  budget.maximum_integer_bits=Mul(encoded,16);budget.caller_bytes=caller;
  // Decoded face/region proofs admit their own workspace, which need not be linear in wire bytes.
  budget.maximum_bytes=ceiling;
  if(budget.maximum_integer_bits==SIZE_MAX||caller>budget.maximum_bytes)
    throw std::length_error("Atlas archive certificate resources overflow admission.");
  return budget;
}
size_t BoundaryCoverageBytes(const BoundaryCoverage& c) {
  size_t n=transfer_memory::Add(MapBytes(c.faces),MapBytes(c.traces));
  for(const auto& row:c.faces){n=transfer_memory::Add(n,transfer_memory::Bytes(row.second.pieces));for(const auto& p:row.second.pieces)
    for(const auto* triangle:{&p.reference,&p.active})for(const auto& b:*triangle)n=transfer_memory::Add(n,BaryBytes(b));}
  for(const auto& row:c.traces){n=transfer_memory::Add(n,transfer_memory::Bytes(row.second.pieces));for(const auto& p:row.second.pieces)
    n=transfer_memory::Add(n,BaryBytes(p.first),BaryBytes(p.last),RatioBytes(p.end));}
  return n;
}
size_t EdgeTraceBytes(const EdgeTrace& trace){return TraceBytes(trace);}
size_t BoundaryAtlasBytes(const BoundaryCoverage& c,const MobilityPolicy& p) {SU2NativeBoundary2D::RecordStream out;WriteAtlas(out,c,p);return out.Size();}
std::vector<char> EncodeBoundaryAtlas(const BoundaryCoverage& c,const MobilityPolicy& p,size_t ceiling,size_t caller) {
  const auto size=BoundaryAtlasBytes(c,p),need=transfer_memory::Add(caller,BoundaryCoverageBytes(c),size);
  if(need==SIZE_MAX||need>ceiling)throw std::length_error("Atlas encoding exceeds storage admission.");
  auto budget=BoundaryAtlasBudget(size,ceiling,need);for(const auto& row:c.faces)for(const auto& piece:row.second.pieces)
    for(const auto* triangle:{&piece.reference,&piece.active})for(const auto& b:*triangle)CheckBary(b,budget);
  for(const auto& row:c.traces)for(const auto& piece:row.second.pieces){CheckBary(piece.first,budget);CheckBary(piece.last,budget);CheckRatio(piece.end,budget);}
  std::vector<char> bytes;bytes.reserve(size);SU2NativeBoundary2D::RecordStream out(bytes);WriteAtlas(out,c,p);return bytes;
}
void DecodeBoundaryAtlas(const std::vector<char>& bytes,BoundaryCoverage& coverage,MobilityPolicy& policy,size_t ceiling,size_t caller) {
  const auto need=transfer_memory::Add(caller,transfer_memory::Mul(bytes.size(),16));
  if(need==SIZE_MAX||need>ceiling)throw std::length_error("Atlas decoding exceeds storage admission.");
  SU2NativeBoundary2D::RecordStream in(bytes);uint64_t schema,nr,nf,nc,nb,ns,nt,np;MobilityPolicy p;BoundaryCoverage c;
  in(schema,p.version,p.identity,p.angle,nr,nf,nc,nb,ns,nt,np);
  if(schema!=1||(p.version!=1&&p.version!=2)||!std::isfinite(p.angle)||p.angle<0||p.angle>180||
      transfer_memory::Add(nr,nf,nc,nb,ns,nt,np)>bytes.size()/8)
    throw std::invalid_argument("Invalid atlas schema/policy/counts.");
  auto budget=BoundaryAtlasBudget(bytes.size(),ceiling,need);
  for(uint64_t i=0;i<nr;++i) {
    int marker, role; in(marker,role);
    if(marker<0 || role<0 || (RoleKind(role)!=0 && RoleKind(role)!=2) || !p.roles.emplace(marker,role).second)
      throw std::invalid_argument("Invalid atlas marker role.");
  }
  for(uint64_t i=0;i<nf;++i){Edge edge;Id chain;in(edge,chain);if(edge[0]>=edge[1]||!p.features.emplace(edge,chain).second)throw std::invalid_argument("Invalid atlas feature edge.");}
  for(uint64_t i=0;i<nc;++i){Id id;in(id);if(!p.corners.insert(id).second)throw std::invalid_argument("Duplicate atlas corner.");}
  for(auto* map:{&p.bodies,&p.sheets}){const auto n=map==&p.bodies?nb:ns;for(uint64_t i=0;i<n;++i){Id id,root;in(id,root);if(!map->emplace(id,root).second)throw std::invalid_argument("Duplicate atlas policy facet.");}}
  for(uint64_t i=0;i<nt;++i){Edge edge;uint64_t n;in(edge,n);
    if(edge[0]>=edge[1]||!n||n>(bytes.size()-in.Size())/128)throw std::invalid_argument("Invalid atlas trace key/count.");
    EdgeTrace trace;trace.pieces.reserve(n);for(uint64_t j=0;j<n;++j){TracePiece piece;in(piece.facet);ReadBary(in,bytes.size(),piece.first,budget);ReadBary(in,bytes.size(),piece.last,budget);ReadRatio(in,bytes.size(),piece.end,budget);trace.pieces.push_back(std::move(piece));}
    if(!c.traces.emplace(edge,std::move(trace)).second)throw std::invalid_argument("Duplicate atlas trace.");}
  for(uint64_t i=0;i<np;++i){Face face;uint64_t n;in(face,n);
    if(face!=FaceOrder(face)||face[0]==face[1]||face[1]==face[2]||face[0]==face[2]||!n||n>(bytes.size()-in.Size())/296)throw std::invalid_argument("Invalid atlas coverage key/count.");
    FaceCoverage cover;cover.pieces.reserve(n);for(uint64_t j=0;j<n;++j){CoveragePiece piece;in(piece.facet);for(auto& b:piece.reference)ReadBary(in,bytes.size(),b,budget);for(auto& b:piece.active)ReadBary(in,bytes.size(),b,budget);cover.pieces.push_back(std::move(piece));}
    if(!c.faces.emplace(face,std::move(cover)).second)throw std::invalid_argument("Duplicate atlas coverage.");}
  if(!in.End())throw std::invalid_argument("Trailing atlas descriptor bytes.");coverage=std::move(c);policy=std::move(p);
}

namespace {
// The floating-point controls that the policy predicates read: the rounding direction, the SSE control (MXCSR without
// its sticky flags) and, on x86, the x87 control word (precision and rounding control of the `long double` bounds;
// PREP1, Codex PREP1 pass 1 blocker 3). Two ranks or two memo entries share a policy only with equal controls.
struct PolicyEnvironment {
  int rounding;
  unsigned sse_control;
  unsigned x87_control;
};

unsigned X87Control() {
#if (defined(__x86_64__) || defined(__i386__)) && (defined(__GNUC__) || defined(__clang__))
  unsigned short word = 0;
  __asm__ __volatile__("fnstcw %0" : "=m"(word));
  return word;
#else
  return 0;
#endif
}

// The controls above are the complete floating-point environment of the policy predicates only on x86-64 (Codex PREP1
// pass 2, blocker 3). On any other target (ARM64 included: the FPCR flush-to-zero and default-NaN modes are not
// captured) the ranks never share a preparation and the policy memo is never reused: every policy is built alone.
#if defined(__x86_64__) && defined(__SSE2__) && (defined(__GNUC__) || defined(__clang__))
constexpr bool kPolicyEnvironmentComplete = true;
#else
constexpr bool kPolicyEnvironmentComplete = false;
#endif

PolicyEnvironment CurrentPolicyEnvironment() {
  unsigned sse_control = 0;
#if defined(__SSE2__)
  sse_control = _mm_getcsr() & 0xFFC0u;
#endif
  return {std::fegetround(), sse_control, X87Control()};
}

struct PolicyMemoEntry {
  const MappedFacetReference* object;
  double angle;
  std::map<int, int> roles;
  int rounding;
  unsigned sse_control;
  unsigned x87_control;
  std::vector<char> encoded;
  size_t work;

  bool Matches(const MappedFacetReference* authority, const MobilityPolicy& policy, PolicyEnvironment env) const {
    return object == authority && EqualDouble(angle, policy.angle) && roles == policy.roles &&
           rounding == env.rounding && sse_control == env.sse_control && x87_control == env.x87_control;
  }
};

struct PolicyMemo {
  std::mutex mutex;
  std::map<std::weak_ptr<const MappedFacetReference>, std::vector<PolicyMemoEntry>, std::owner_less<>> entries;
  size_t replays = 0;  // Constructions answered from the memo (tests only).

  void PruneExpired() {
    for (auto it = entries.begin(); it != entries.end();) {
      if (it->first.expired())
        it = entries.erase(it);
      else
        ++it;
    }
  }
};

PolicyMemo& MobilityPolicyMemo() {
  static PolicyMemo memo;
  return memo;
}

void RecordMobilityPolicy(const std::shared_ptr<const MappedFacetReference>& geometry,
                          const MobilityPolicy& policy, PolicyEnvironment env, size_t work) {
  if (policy.version != 1 || !kPolicyEnvironmentComplete || geometry.use_count() == 0) return;
  try {
    PolicyMemoEntry entry{geometry.get(),
                          policy.angle,
                          policy.roles,
                          env.rounding,
                          env.sse_control,
                          env.x87_control,
                          EncodeBoundaryAtlas({}, policy),
                          work};
    auto& memo = MobilityPolicyMemo();
    std::lock_guard<std::mutex> lock(memo.mutex);
    memo.PruneExpired();
    auto owner = memo.entries.find(geometry);
    if (owner == memo.entries.end()) {
      std::vector<PolicyMemoEntry> entries;
      entries.push_back(std::move(entry));
      memo.entries.emplace(geometry, std::move(entries));
      return;
    }
    for (auto& cached : owner->second) {
      if (cached.Matches(geometry.get(), policy, env)) {
        cached = std::move(entry);
        return;
      }
    }
    owner->second.push_back(std::move(entry));
  } catch (...) {
    // Memo population must not affect a successful build.
  }
}

struct PolicyReplay {
  size_t work;
  std::vector<char> encoded;
};

// PREP1: the live memo owner whose recorded object is source, when source has the same policy inputs as geometry.
// An authority decoded again from the same sidecar (the validation decode of the mesh output) is a new object; its
// policy is the recorded policy of the authority it was written from.
std::map<std::weak_ptr<const MappedFacetReference>, std::vector<PolicyMemoEntry>, std::owner_less<>>::iterator
FindPolicySource(PolicyMemo& memo, const MappedFacetReference& geometry, const MappedFacetReference* source) {
  if (!source || source == &geometry) return memo.entries.end();
  for (auto owner = memo.entries.begin(); owner != memo.entries.end(); ++owner) {
    const bool recorded = std::any_of(owner->second.begin(), owner->second.end(),
                                      [&](const PolicyMemoEntry& entry) { return entry.object == source; });
    if (recorded) return geometry.SameMobilityInputs(*source) ? owner : memo.entries.end();
  }
  return memo.entries.end();
}

// The policy is derived from the immutable authority, angle and roles in this FP environment.
// Replay charges the original build's storage and work. A budget that could stop the build
// takes the original path to preserve the failure and its accounting.
std::optional<PolicyReplay> FindMobilityPolicyReplay(const std::shared_ptr<const MappedFacetReference>& geometry,
                                                     const MobilityPolicy& policy, const AtlasBudget& budget,
                                                     const MappedFacetReference* source = nullptr) {
  if (policy.version != 1 || !kPolicyEnvironmentComplete) return std::nullopt;
  auto& memo = MobilityPolicyMemo();
  std::lock_guard<std::mutex> lock(memo.mutex);
  memo.PruneExpired();
  if (budget.within_time || budget.time_exhausted || budget.work_exhausted || budget.work > budget.maximum_work)
    return std::nullopt;
  const MappedFacetReference* recorded = geometry.get();
  auto owner = memo.entries.find(geometry);
  if (owner == memo.entries.end()) {
    owner = FindPolicySource(memo, *geometry, source);
    recorded = source;
  }
  if (owner == memo.entries.end()) return std::nullopt;
  const auto bytes = transfer_memory::Add(budget.caller_bytes, geometry->MobilityPolicyStorageBytes());
  if (bytes == SIZE_MAX || bytes > budget.maximum_bytes) return std::nullopt;
  const auto env = CurrentPolicyEnvironment();
  for (const auto& entry : owner->second) {
    if (entry.work <= budget.maximum_work - budget.work && entry.Matches(recorded, policy, env)) {
      try {
        auto replay = PolicyReplay{entry.work, entry.encoded};
        ++memo.replays;
        return replay;
      } catch (const std::bad_alloc&) {
        return std::nullopt;
      }
    }
  }
  return std::nullopt;
}

// ---- PREP1: the shared preparation over the ranks of one remesh job -----------------------------------------------
// The shared step (the policy edge loop) runs three collective stages that every rank reaches whatever happens on it
// (Codex PREP1 pass 1, blockers 1 and 2):
//   1. size election: one MIN reduction of {ready, ~record words, ~decoded bytes}. A rank whose own block threw (any
//      exception, std::bad_alloc included) is not ready; then every rank works alone;
//   2. readiness election: each rank admits the transport buffers (its live record, the send chunk, the receive chunk
//      and the temporaries that MPI allocates inside one reduction of a chunk, the gathered slots of every rank, the
//      decoded storage of every record) in its own budget window and ceiling, then allocates them; one MIN reduction
//      of the outcome. Then the payload: MAX reductions over fixed slots (each rank writes its record into its own
//      slot, zeros elsewhere), in rounds of at most one chunk (Codex PREP1 pass 5, blocker 2). The round count follows
//      from the slot size of the size election, so every rank runs the same rounds; the rounds allocate nothing in
//      this code;
//   3. outcome election: each rank decodes and checks every record; one MIN reduction of the outcome.
// Only a step that every rank completed is used; otherwise every rank runs the serial body, which gives the serial
// result, failure and accounting. Every reduction is communication.

// The payload of the shared step goes in rounds of at most this many words (64 KiB), so the temporaries that MPI
// allocates inside one reduction are bounded by chunks, which the readiness election admits (Codex PREP1 pass 5,
// blocker 2).
constexpr size_t kPayloadChunkWords = (size_t(64) << 10) / sizeof(uint64_t);
// The chunk-sized temporaries that one MPI_Allreduce of a chunk may hold on one rank (Codex PREP1 pass 6, blocker 1).
// Open MPI 4.1.6 allreduce algorithms checked: recursive doubling holds 1; nonoverlapping (reduce with an unsegmented
// binomial tree, then broadcast) holds up to 3 on a non-root tree rank with several children. The largest is admitted.
constexpr size_t kMpiAllreduceTemporaries = 3;
// Tests only (SetPreparationChunkWords): a smaller chunk, so that a small fixture runs several rounds; 0 = the default.
std::atomic<size_t> chunk_words_override{0};
size_t PayloadChunkWords() {
  const size_t words = chunk_words_override.load();
  return words ? words : kPayloadChunkWords;
}

// Tests only (InjectPreparationFault): the point and the rank where a test makes the shared preparation fail. No
// production path sets them; the default (None) never matches.
std::atomic<int> injected_point{int(PreparationFault::None)};
std::atomic<int> injected_rank{-1};
void Fault(PreparationFault point, const PreparationRanks& ranks) {
  if (point != PreparationFault::None && injected_point.load() == int(point) && injected_rank.load() == ranks.rank)
    throw std::bad_alloc();
}

// The byte record of one rank's block. Its storage is reserved once at the admitted size; the record never grows
// past it (Codex PREP1 pass 2, blocker 1).
struct RecordWriter {
  std::vector<char> bytes;
  explicit RecordWriter(size_t capacity) { bytes.reserve(capacity); }
  void Word(uint64_t value) { Raw(&value, sizeof(value)); }
  void Raw(const void* data, size_t n) {
    if (n > bytes.capacity() - bytes.size()) throw std::length_error("Shared preparation record exceeds its size.");
    const char* p = static_cast<const char*>(data);
    bytes.insert(bytes.end(), p, p + n);
  }
};

// Tests only (PreparationStagingRefusals): local records that did not fit their window.
std::atomic<size_t> staging_refusals{0};
// Tests only (MobilityDecisionsAtCopy): policy state copies that started while gathered decisions were allocated.
std::atomic<size_t> decisions_at_copy{0};
// The local staging of the shared step (its decisions and its record) must fit the window before it is allocated; a
// refusal makes this rank not ready (Codex PREP1 pass 2, blocker 1).
bool StagingAdmits(const AtlasBudget& budget, size_t live, size_t ceiling, size_t bytes);
// A view of one gathered record; a short or malformed record throws (the outcome election then refuses the step).
struct RecordReader {
  const char* data;
  size_t size;
  size_t at = 0;
  void Need(size_t n) const {
    if (n > size - at) throw std::length_error("Truncated shared preparation record.");
  }
  uint64_t Word() {
    uint64_t value;
    Raw(&value, sizeof(value));
    return value;
  }
  void Raw(void* out, size_t n) {
    Need(n);
    if (n) std::memcpy(out, data + at, n);
    at += n;
  }
  bool End() const { return at == size; }
};

// The records of one step on every rank: slot r (slot words) holds the byte count and the bytes of rank r.
struct Gathered {
  std::vector<uint64_t> words;
  size_t slot = 0;
  size_t decoded_bound = 0;  // The largest decoded storage that any rank declared for its record.
  RecordReader Record(int r) const {
    const uint64_t* base = words.data() + size_t(r) * slot;
    if (base[0] > (slot - 1) * sizeof(uint64_t)) throw std::length_error("Invalid shared preparation slot.");
    return {reinterpret_cast<const char*>(base + 1), size_t(base[0])};
  }
};

// Collective: true on every rank when every rank passed true (one MIN reduction).
bool AllRanks(bool ready, const PreparationRanks& ranks) {
  SU2NativeTiming3D::Scope communication_timer(SU2NativeTiming3D::Operation::Communication);
  const uint64_t local = ready ? 1 : 0;
  uint64_t agreed = 0;
  CPassiveComm::Allreduce(&local, &agreed, 1, CPassiveComm::Op::MIN, ranks.comm);
  return agreed != 0;
}

// Writes the words [first, first + count) of the slot image of a record into `out` (zeroed by the caller): word 0 is
// the record's byte count, the next words hold its bytes (the last one zero-padded).
void CopySlotWords(const RecordWriter& record, size_t first, size_t count, uint64_t* out) {
  const uint64_t header = record.bytes.size();
  const size_t begin = first * sizeof(uint64_t), end = (first + count) * sizeof(uint64_t);
  char* destination = reinterpret_cast<char*>(out);
  if (begin < sizeof(header))
    std::memcpy(destination, reinterpret_cast<const char*>(&header) + begin, std::min(end, sizeof(header)) - begin);
  const size_t body_begin = std::max(begin, sizeof(header));
  const size_t body_end = std::min(end, sizeof(header) + record.bytes.size());
  if (body_begin < body_end)
    std::memcpy(destination + (body_begin - begin), record.bytes.data() + (body_begin - sizeof(header)),
                body_end - body_begin);
}

// The payload: every rank's record lands in its slot of gathered.words on every rank, in rounds of `chunk` words. Each
// round reduces the words [first, first + count) of all slots; this rank contributes the part of its own slot that the
// round covers, zeros elsewhere. Every rank runs the same rounds (the slot size is the agreed one). One communication
// scope for all rounds.
void ReduceSlotsInRounds(const RecordWriter& mine, size_t own_words, std::vector<uint64_t>& send,
                         std::vector<uint64_t>& receive, Gathered& gathered, const PreparationRanks& ranks) {
  SU2NativeTiming3D::Scope communication_timer(SU2NativeTiming3D::Operation::Communication);
  const size_t total = gathered.words.size(), chunk = send.size();
  const size_t own_first = size_t(ranks.rank) * gathered.slot, own_end = own_first + own_words;
  for (size_t first = 0; first < total; first += chunk) {
    const size_t count = std::min(chunk, total - first);
    std::fill(send.begin(), send.begin() + count, 0);
    const size_t lo = std::max(first, own_first), hi = std::min(first + count, own_end);
    if (lo < hi) CopySlotWords(mine, lo - own_first, hi - lo, send.data() + (lo - first));
    CPassiveComm::Allreduce(send.data(), receive.data(), count, CPassiveComm::Op::MAX, ranks.comm);
    std::copy(receive.begin(), receive.begin() + count, gathered.words.begin() + first);
  }
}

// Stages 1 and 2 and the payload. mine: this rank's record (nullptr: its block failed); decoded: the storage that
// decoding this record allocates; admit(bytes): this rank's budget window takes `bytes` more. Empty on every rank, or
// the records of every rank on every rank. Admit is a callable (a template, so that passing it allocates nothing
// before the first election).
template <class Admit>
std::optional<Gathered> ExchangeRecords(const RecordWriter* mine, size_t decoded, const Admit& admit,
                                        PreparationFault buffers, const PreparationRanks& ranks) {
  using transfer_memory::Add;
  using transfer_memory::Mul;
  const size_t own_words = mine ? Add(transfer_memory::CeilDiv(mine->bytes.size(), sizeof(uint64_t)), 1) : 0;
  const uint64_t local[3] = {mine ? 1u : 0u, UINT64_MAX - own_words, UINT64_MAX - (mine ? decoded : 0)};
  uint64_t agreed[3] = {0, 0, 0};
  {
    SU2NativeTiming3D::Scope communication_timer(SU2NativeTiming3D::Operation::Communication);
    CPassiveComm::Allreduce(local, agreed, 3, CPassiveComm::Op::MIN, ranks.comm);
  }
  if (!agreed[0]) return std::nullopt;  // Some rank has no record: every rank stops here.
  Gathered gathered;
  gathered.slot = UINT64_MAX - agreed[1];
  gathered.decoded_bound = UINT64_MAX - agreed[2];
  std::vector<uint64_t> send, receive;
  bool ready = false;
  try {
    const size_t total = Mul(gathered.slot, size_t(ranks.size));
    const size_t chunk = std::min(total, PayloadChunkWords());
    // The live record, the send and receive chunks and the MPI temporaries of one round, the gathered slots and the
    // decoded storage of every record.
    const size_t transport =
        Add(Mul(own_words, sizeof(uint64_t)), Mul(chunk, (2 + kMpiAllreduceTemporaries) * sizeof(uint64_t)),
            Mul(total, sizeof(uint64_t)), Mul(gathered.decoded_bound, size_t(ranks.size)));
    ready = total != SIZE_MAX && chunk <= size_t(std::numeric_limits<int>::max()) && transport != SIZE_MAX &&
            admit(transport);
    if (ready) {
      Fault(buffers, ranks);
      send.assign(chunk, 0);
      receive.assign(chunk, 0);
      gathered.words.assign(total, 0);
    }
  } catch (...) {
    ready = false;
  }
  if (!AllRanks(ready, ranks)) return std::nullopt;
  ReduceSlotsInRounds(*mine, own_words, send, receive, gathered, ranks);
  return std::optional<Gathered>(std::move(gathered));  // A move: nothing may throw between two elections.
}

// True when `bytes` more fit in the window that a step opens over `live` with this budget and ceiling (the AtlasStorage
// rule: the scratch room above max(caller, live), up to the budget's limit and the ceiling). Nothing is charged: the
// transport is checked against the serial limits, and the modeled peak stays the serial one.
bool WindowAdmits(const AtlasBudget& budget, size_t live, size_t ceiling, size_t bytes) {
  if (budget.caller_bytes > budget.maximum_bytes) return false;
  const auto next = std::max(budget.caller_bytes, live);
  const auto cap = std::min(transfer_memory::Add(next, budget.maximum_bytes - budget.caller_bytes), ceiling);
  const auto need = transfer_memory::Add(next, bytes);
  return next != SIZE_MAX && need != SIZE_MAX && need <= cap;
}

void WriteEnvironment(RecordWriter& out, PolicyEnvironment env) {
  out.Word(uint64_t(int64_t(env.rounding)));
  out.Word(env.sse_control);
  out.Word(env.x87_control);
}
bool SameEnvironment(RecordReader& in, PolicyEnvironment env) {
  const auto rounding = in.Word();
  const auto sse_control = in.Word();
  const auto x87_control = in.Word();
  return rounding == uint64_t(int64_t(env.rounding)) && sse_control == env.sse_control &&
         x87_control == env.x87_control;
}

bool StagingAdmits(const AtlasBudget& budget, size_t live, size_t ceiling, size_t bytes) {
  if (bytes != SIZE_MAX && WindowAdmits(budget, live, ceiling, bytes)) return true;
  ++staging_refusals;
  return false;
}

// The signature of a shared step's record: the floating-point environment and the inputs that its predicates read
// (Codex PREP1 pass 2, blocker 2). A rank uses another rank's record only when both signatures are equal.
struct StepSignature {
  PolicyEnvironment env;
  std::array<uint64_t, 2> inputs;  // The angle bits and the authority digest.
  static constexpr size_t kBytes = 5 * sizeof(uint64_t);
};
void WriteSignature(RecordWriter& out, const StepSignature& signature) {
  WriteEnvironment(out, signature.env);
  for (const auto input : signature.inputs) out.Word(input);
}
bool SameSignature(RecordReader& in, const StepSignature& signature) {
  bool same = SameEnvironment(in, signature.env);
  for (const auto input : signature.inputs) same = in.Word() == input && same;
  return same;
}
uint64_t Bits(double value) {
  uint64_t bits = 0;
  std::memcpy(&bits, &value, sizeof(bits));
  return bits;
}

}  // namespace

void InjectPreparationFault(PreparationFault point, int rank) {
  injected_rank.store(rank);
  injected_point.store(int(point));
}

void SetPreparationChunkWords(size_t words) { chunk_words_override.store(words); }

uint64_t MarkerInputsDigest(const std::map<int, int>& roles, const MarkerTolerance3D* tolerances) {
  SU2NativeGeometry::PreparationDigest digest;
  digest.Add(uint64_t(roles.size()));
  for (const auto& role : roles) {
    digest.Add(uint64_t(int64_t(role.first)));
    digest.Add(uint64_t(int64_t(role.second)));
  }
  digest.Add(uint64_t(tolerances ? 1 : 0));
  if (tolerances) {
    digest.Add(tolerances->Strict());
    for (const auto& role : roles) digest.Add(tolerances->Marker(role.first));
  }
  return digest.word;
}

PreparationInputs PreparationInputsOf(const MappedFacetReference& authority, double angle, double tolerance,
                                      const std::map<int, int>& roles, const MarkerTolerance3D* tolerances) {
  return {authority.MobilityInputsDigest(), Bits(angle), Bits(tolerance), MarkerInputsDigest(roles, tolerances)};
}

int AgreedPreparation(int code, const PreparationInputs& inputs, const PreparationRanks& ranks) {
  if (!ranks.Shared()) return code;
  if (!kPolicyEnvironmentComplete) return 0;  // The same on every rank of one build: nothing is communicated.
  SU2NativeTiming3D::Scope communication_timer(SU2NativeTiming3D::Operation::Communication);
  // The minima of every word and of its complement give the smallest and the largest proposal in one reduction.
  const uint64_t words[5] = {uint64_t(std::max(code, 0)), inputs.authority, inputs.angle, inputs.tolerance,
                             inputs.markers};
  uint64_t local[10], agreed[10];
  for (size_t i = 0; i < 5; ++i) {
    local[2 * i] = words[i];
    local[2 * i + 1] = ~words[i];
  }
  CPassiveComm::Allreduce(local, agreed, 10, CPassiveComm::Op::MIN, ranks.comm);
  for (size_t i = 0; i < 5; ++i)
    if (agreed[2 * i] != ~agreed[2 * i + 1]) return 0;
  return int(agreed[0]);
}

namespace {
// This rank's block of the policy edge loop as a record: the signature (environment, angle bits, authority digest),
// the block length, the protect decisions and the work units (one byte per edge). Empty when the block's decisions
// and record do not fit the window, or when an edge of the block failed (the serial loop then gives the failure and
// its charges). The staging is admitted before the decisions are allocated (Codex PREP1 pass 2, blocker 1).
std::optional<RecordWriter> EdgeBlockRecord(const MappedFacetReference& geometry, const StepSignature& signature,
                                            double angle, const AtlasBudget& budget, size_t live, size_t ceiling,
                                            const PreparationRanks& ranks) {
  using transfer_memory::Add;
  using transfer_memory::Mul;
  Fault(PreparationFault::EdgeBlock, ranks);
  const auto block = ranks.Block(geometry.MobilityEdgeCount());
  const size_t n = block.second - block.first;
  const size_t record = Add(StepSignature::kBytes, sizeof(uint64_t), Mul(n, 2));
  // The decisions, the bisection scratch and the record (Codex PREP1 pass 4, blocker 1), beside the policy storage.
  const size_t staging = Add(Mul(n, 2), MappedFacetReference::MobilityEdgeScratchBytes(), record);
  if (!StagingAdmits(budget, live, ceiling, Add(geometry.MobilityPolicyStorageBytes(), staging))) return std::nullopt;
  const auto decided = geometry.DecideMobilityEdges(angle, block.first, block.second);
  if (decided.failed) return std::nullopt;
  RecordWriter out(record);
  WriteSignature(out, signature);
  out.Word(n);
  out.Raw(decided.protect.data(), n);
  out.Raw(decided.units.data(), n);
  return out;
}

// Every rank assembles the blocks of all ranks in rank order; false when a record has another signature or length.
bool AssembleEdgeBlocks(const Gathered& gathered, const StepSignature& signature, size_t edges,
                        const PreparationRanks& ranks, MobilityEdgeDecisions& all) {
  Fault(PreparationFault::EdgeAssembly, ranks);
  all.protect.resize(edges);
  all.units.resize(edges);
  for (int r = 0; r < ranks.size; ++r) {
    auto in = gathered.Record(r);
    const auto block = PreparationRanks{ranks.comm, r, ranks.size}.Block(edges);
    const size_t n = block.second - block.first;
    if (!SameSignature(in, signature) || in.Word() != n) return false;
    in.Raw(all.protect.data() + block.first, n);
    in.Raw(all.units.data() + block.first, n);
    if (!in.End()) return false;
  }
  return true;
}
}  // namespace

std::optional<MobilityEdgeDecisions> SharedMobilityEdges(const MappedFacetReference& geometry, double angle,
                                                         const AtlasBudget& budget, size_t live, size_t ceiling,
                                                         const PreparationRanks& ranks) {
  using transfer_memory::Add;
  const StepSignature signature{CurrentPolicyEnvironment(), {Bits(angle), geometry.MobilityInputsDigest()}};
  const size_t edges = geometry.MobilityEdgeCount();
  std::optional<RecordWriter> mine;
  try {
    mine = EdgeBlockRecord(geometry, signature, angle, budget, live, ceiling, ranks);
  } catch (...) {
    mine.reset();
  }
  // The transport and the assembled decisions sit beside the policy build's own storage in its window.
  const auto admit = [&](size_t bytes) {
    return WindowAdmits(budget, live, ceiling, Add(geometry.MobilityPolicyStorageBytes(), bytes));
  };
  const auto block = ranks.Block(edges);
  const size_t decoded = transfer_memory::Mul(block.second - block.first, 2);  // This block's assembled decisions.
  auto gathered = ExchangeRecords(mine ? &*mine : nullptr, decoded, admit, PreparationFault::EdgeBuffers, ranks);
  mine.reset();
  if (!gathered) return std::nullopt;
  MobilityEdgeDecisions all;
  bool assembled = false;
  try {
    assembled = AssembleEdgeBlocks(*gathered, signature, edges, ranks, all);
  } catch (...) {
    assembled = false;
  }
  gathered.reset();
  if (!AllRanks(assembled, ranks)) return std::nullopt;
  // A move (no allocation): no rank may fail between the outcome election and the next step's first election.
  return std::optional<MobilityEdgeDecisions>(std::move(all));
}

size_t PreparationStagingRefusals() { return staging_refusals.load(); }
size_t MobilityDecisionsAtCopy() { return decisions_at_copy.load(); }

size_t MobilityPolicyReplays() {
  auto& memo = MobilityPolicyMemo();
  std::lock_guard<std::mutex> lock(memo.mutex);
  return memo.replays;
}

namespace {
bool BindingAdmissible(const std::shared_ptr<const SU2NativeGeometry::MappedFacetReference>& geometry,
                       const std::shared_ptr<const SU2NativeCAD::CADReferenceAttachment>& cad_att,
                       const SU2NativeGeometry::SurfaceBinding& b, Point p,
                       bool allow_deferred_cad = false, double geom_tol = 0.0) {
  if (SU2NativeGeometry::IsAffinePlaneBinding(b)) {
    if (!std::isfinite(p.x) || !std::isfinite(p.y) || !std::isfinite(p.z) ||
        !std::isfinite(b.u) || !std::isfinite(b.v))
      return false;
    const auto ait = geometry->Reference().Affine().find(b.feature);
    if (ait == geometry->Reference().Affine().end()) return false;
    const SU2NativeGeometry::AffineChart chart(ait->second);
    if (chart.ErrorBound(p) > std::max(ait->second.maximum_error, 1e-6)) return false;
    const Point eval = chart.Lift({b.u, b.v, 0.0});
    const double tol = std::max({1e-6, geom_tol, ait->second.maximum_error});
    return std::hypot(p.x - eval.x, p.y - eval.y, p.z - eval.z) <= tol;
  }
  if (!SU2NativeGeometry::IsCADBinding(b)) return geometry->Admissible(b, p);
  if (!std::isfinite(p.x) || !std::isfinite(p.y) || !std::isfinite(p.z) ||
      !std::isfinite(b.u) || !std::isfinite(b.v) || b.dimension > 2 || b.feature > std::numeric_limits<int>::max())
    return false;
  if (!cad_att || !cad_att->model) return allow_deferred_cad;
  const auto& cad = *cad_att->model;
  const double tol = std::max({1e-6, 1e-8 * cad.Diagonal(), geom_tol});
  Point eval{};
  if (b.dimension == 0) {
    if (!cad.EvaluateVertex(int(b.feature), eval)) return false;
  } else if (b.dimension == 1) {
    Point tan{};
    if (!cad.EvaluateEdge(int(b.feature), b.u, eval, tan)) return false;
  } else if (b.dimension == 2) {
    const auto pr = cad.EvaluateFace(int(b.feature), b.u, b.v, false, false);
    if (!pr.valid || !pr.in_trim) return false;
    eval = pr.point;
  } else {
    return false;
  }
  return std::hypot(p.x - eval.x, p.y - eval.y, p.z - eval.z) <= tol;
}

bool AffineFacetPlane(const SU2NativeGeometry::MappedFacetReference& geometry, Id facet, Point& plane_p,
                      Point& plane_n) {
  if (!geometry.Reference().Affine().count(facet)) return false;
  const auto& f = geometry.Reference().Get(facet);
  const Point a = f.v[0].p, b = f.v[1].p, c = f.v[2].p;
  const Point e1{b.x - a.x, b.y - a.y, b.z - a.z};
  const Point e2{c.x - a.x, c.y - a.y, c.z - a.z};
  const Point cr{e1.y * e2.z - e1.z * e2.y, e1.z * e2.x - e1.x * e2.z, e1.x * e2.y - e1.y * e2.x};
  const double l = std::hypot(cr.x, cr.y, cr.z);
  if (!(l > 1e-30) || !std::isfinite(l)) return false;
  plane_p = a;
  plane_n = {cr.x / l, cr.y / l, cr.z / l};
  return true;
}

double PlaneSignedDist(Point p, Point plane_p, Point plane_n) {
  return (p.x - plane_p.x) * plane_n.x + (p.y - plane_p.y) * plane_n.y + (p.z - plane_p.z) * plane_n.z;
}

// A reference wall edge can straddle a smooth chart seam on an affine boundary.
// Clip both B-Rep segments to the immutable endpoints, independently of live point numbering.
struct AffineContour {
  Id key{}, plane{};
  std::array<Id, 2> endpoints;
  std::array<SU2NativeCAD::CADCurveChainSegment, 2> segments;

  std::optional<double> Position(const SurfaceBinding& b) const {
    if (!IsCADBinding(b) || b.dimension != 1) return std::nullopt;
    for (unsigned i = 0; i < 2; ++i) {
      const auto& s = segments[i];
      if (b.feature == Id(s.edge_id) && b.u >= s.t_lo && b.u <= s.t_hi)
        return i + (s.dir > 0 ? b.u - s.t_lo : s.t_hi - b.u) / (s.t_hi - s.t_lo);
    }
    return std::nullopt;
  }
};

std::optional<AffineContour> JoinedContour(const MappedFacetReference& geometry,
                                           const SU2NativeCAD::CADReferenceAttachment& cad,
                                           Id wall, int cf, double tolerance) {
  const auto& ref = geometry.Reference();
  const auto& assoc = cad.ref_vertex_associations;
  if (assoc.empty() || ref.Affine().empty() || cf < 0 || !(tolerance > 0)) return std::nullopt;
  const auto& model = *cad.model;
  const auto& v = ref.Get(wall).v;
  std::array<const SU2NativeCAD::CADEntityAssociation*, 3> supports{};
  for (unsigned k = 0; k < 3; ++k) {
    const auto it = assoc.find(v[k].id);
    if (it != assoc.end() && it->second.dim == 1 && it->second.Valid() && it->second.in_trim)
      supports[k] = &it->second;
  }
  std::optional<AffineContour> found;
  for (unsigned k = 0; k < 3; ++k) {
    unsigned i = k, j = (k + 1) % 3;
    if (!supports[i] || !supports[j] || supports[i]->entity_id == supports[j]->entity_id) continue;
    if (supports[i]->entity_id > supports[j]->entity_id) std::swap(i, j);
    const int a = supports[i]->entity_id, b = supports[j]->entity_id;
    if (model.EdgeIsSmoothSeam(a) || model.EdgeIsSmoothSeam(b)) continue;

    const auto [af, ag] = model.EdgeFaces(a);
    const auto [bf, bg] = model.EdgeFaces(b);
    const int cap = (af == bf || af == bg) ? af : (ag == bf || ag == bg) ? ag : -1;
    const int fa = af == cap ? ag : af, fb = bf == cap ? bg : bf;
    if (cap < 0 || fa < 0 || fb < 0 || fa == fb || (cf != fa && cf != fb)) continue;
    const auto [a0, a1] = model.EdgeVertices(a);
    const auto [b0, b1] = model.EdgeVertices(b);
    const int vertex = (a0 == b0 || a0 == b1) ? a0 : (a1 == b0 || a1 == b1) ? a1 : -1;
    if (vertex < 0 || a0 == a1 || b0 == b1) continue;
    const auto incident = model.VertexIncidentEdges(vertex);
    if (incident.size() != 3) continue;
    bool smooth = false;
    for (int id : incident) {
      if (id == a || id == b || !model.EdgeIsSmoothSeam(id)) continue;
      const auto [p, q] = model.EdgeFaces(id);
      smooth = (p == fa && q == fb) || (p == fb && q == fa);
    }
    if (!smooth) continue;

    const auto edge = geometry.EdgePoint({std::min(v[i].id, v[j].id), std::max(v[i].id, v[j].id)}, .5);
    std::optional<Id> plane;
    geometry.ForFacets(edge, [&](Id side) {
      if (ref.Affine().count(side)) plane = side;
    });
    if (!plane || edge.feature > UINT64_MAX - model.NumEdges()) continue;
    const auto& authority = ref.Affine().at(*plane);
    const AffineChart chart(authority);
    const auto close = [](Point p, Point q, double limit) {
      return std::hypot(p.x - q.x, p.y - q.y, p.z - q.z) <= limit;
    };
    Point junction{};
    if (!model.EvaluateVertex(vertex, junction)) continue;
    const double join_tol = std::min(tolerance, std::max(1e-4, .1 * tolerance));
    const auto segment = [&](unsigned n, bool first, SU2NativeCAD::CADCurveChainSegment& s, Point& tangent) {
      const auto& ep = *supports[n];
      const auto [lo, hi] = model.EdgeParamBounds(ep.entity_id);
      Point start{}, end{}, at{}, mid{}, tmp{};
      if (!(lo <= ep.u && ep.u <= hi) || !model.EvaluateEdge(ep.entity_id, lo, start, tmp) ||
          !model.EvaluateEdge(ep.entity_id, hi, end, tmp)) return false;
      const bool at_lo = close(start, junction, join_tol);
      if (at_lo == close(end, junction, join_tol)) return false;
      const double joint = at_lo ? lo : hi;
      if (!(std::abs(joint - ep.u) > 1e-12) || !model.EvaluateEdge(ep.entity_id, joint, at, tangent) ||
          !model.EvaluateEdge(ep.entity_id, ep.u, start, tmp) || !close(start, v[n].p, tolerance) ||
          !model.EvaluateEdge(ep.entity_id, .5 * (joint + ep.u), mid, tmp)) return false;
      for (Point p : {start, mid, at})
        if (!(chart.ErrorBound(p) <= authority.maximum_error)) return false;
      s = {ep.entity_id, first != at_lo ? 1 : -1, std::min(ep.u, joint), std::max(ep.u, joint)};
      return true;
    };
    AffineContour contour{Id(model.NumEdges()) + edge.feature, *plane, {v[i].id, v[j].id}, {}};
    Point t0{}, t1{};
    if (!segment(i, true, contour.segments[0], t0) || !segment(j, false, contour.segments[1], t1)) continue;
    const double dot = t0.x * t1.x + t0.y * t1.y + t0.z * t1.z;
    if (!(contour.segments[0].dir * contour.segments[1].dir * dot > 0.9659258262890683)) continue;
    if (found) return std::nullopt;
    found = contour;
  }
  return found;
}

// CAD-7C.4: Strict validation of a persistent CAD binding as a feature-trace endpoint.
// Distinguishes truly affine facets from missing CAD associations and requires exact B-Rep incidence.
bool CADFeatureEndpointValid(const std::shared_ptr<const SU2NativeGeometry::MappedFacetReference>& geometry,
                             const std::shared_ptr<const SU2NativeCAD::CADReferenceAttachment>& cad_att,
                             double geom_tol, Id piece_facet, const BoundaryPoint& bp) {
  if (!SU2NativeGeometry::IsCADBinding(bp.binding) || bp.binding.dimension > 2) return false;
  if (!cad_att || !cad_att->model) return false;
  if (!BindingAdmissible(geometry, cad_att, bp.binding, bp.node.p, /*allow_deferred_cad=*/false, geom_tol))
    return false;
  // Truly affine/planar facet (e.g. symmetry plane): must be dim<=1 and lie on the affine plane.
  Point pp{}, pn{};
  if (AffineFacetPlane(*geometry, piece_facet, pp, pn)) {
    if (bp.binding.dimension > 1) return false;
    const double ptol = std::max(1e-4, geom_tol);
    return std::abs(PlaneSignedDist(bp.node.p, pp, pn)) <= ptol;
  }
  // Non-affine facet MUST have a valid CAD face association (missing association is rejected, never silently accepted).
  const auto fit = cad_att->facet_to_cad_face.find(piece_facet);
  if (fit == cad_att->facet_to_cad_face.end() || fit->second < 0) return false;
  const int cf = fit->second;
  if (bp.binding.dimension == 2) return int(bp.binding.feature) == cf;
  const auto& model = *cad_att->model;
  if (bp.binding.dimension == 1) {
    const auto [ef0, ef1] = model.EdgeFaces(int(bp.binding.feature));
    if (ef0 == cf || ef1 == cf) return true;
    const auto joined = JoinedContour(*geometry, *cad_att, piece_facet, cf, geom_tol);
    if (!joined || !joined->Position(bp.binding)) return false;
    const auto& plane = geometry->Reference().Affine().at(joined->plane);
    return AffineChart(plane).ErrorBound(bp.node.p) <= plane.maximum_error;
  }
  const auto vfaces = model.VertexIncidentFaces(int(bp.binding.feature));
  return std::find(vfaces.begin(), vfaces.end(), cf) != vfaces.end();
}
}  // namespace

namespace {
/* Use the original reference endpoints even after the active boundary has changed or been renumbered. */
MappedFacetReference::FeatureTest CADCreaseTest(const BoundaryParameterState& state) {
  const auto* cad = state.CADAttachment().get();
  if (!cad || !cad->model) throw std::invalid_argument("CAD mobility requires a loaded model.");
  return [cad, &state](const Edge& edge, const std::vector<Id>& faces) {
    if (faces.size() != 2) return false;
    const auto& owners = cad->facet_to_cad_face;
    const auto left = owners.find(faces[0]), right = owners.find(faces[1]);
    if (left == owners.end() || right == owners.end() || left->second < 0 || right->second < 0 ||
        left->second == right->second || !cad->model->FacesAdjacent(left->second,right->second) ||
        cad->model->FacesSmoothAdjacent(left->second,right->second)) return false;
    const auto& geometry = state.Geometry();
    const auto& a = geometry.Reference().Get(faces[0]);
    const auto& b = geometry.Reference().Get(faces[1]);
    if (a.marker != b.marker) return false;
    auto vertex = [&](Id id) -> BoundaryPoint {
      for (const auto& node : a.v)
        if (node.id == id) return {node, geometry.Vertex(id)};
      throw std::logic_error("Missing endpoint of original edge.");
    };
    std::vector<SU2NativeCAD::CADCurveChainSegment> chain;
    const auto interval = state.ResolveCADCurveInterval(vertex(edge[0]), vertex(edge[1]), faces[0], faces[1],
                                                       nullptr, nullptr, nullptr, &chain);
    if (!interval || !interval->is_cad) return false;
    if (chain.empty()) return !cad->model->EdgeIsSmoothSeam(int(interval->edge));
    // The interval key names the first segment, which need not intersect this mesh edge.
    const auto range = std::minmax(interval->first, interval->last);
    for (size_t j = 0; j < chain.size(); ++j)
      if (range.first < double(j + 1) && double(j) < range.second && !cad->model->EdgeIsSmoothSeam(chain[j].edge_id))
        return true;
    return false;
  };
}

}  // namespace

std::shared_ptr<BoundaryParameterState> BoundaryParameterState::WithCADAttachment(
    std::shared_ptr<const SU2NativeCAD::CADReferenceAttachment> attachment) const {
  auto next = std::make_shared<BoundaryParameterState>(*this);
  next->cad_attachment = std::move(attachment);
  if (mobility.version == 2) {
    MobilityPolicy expected;
    std::string reason;
    auto budget = BoundaryAtlasBudget(BoundaryAtlasBytes({},mobility), geometry->MobilityPolicyStorageBytes(), 0);
    if (!geometry->BuildMobilityPolicy(mobility.angle, mobility.roles, expected, budget, reason, nullptr,
                                       CADCreaseTest(*next)) ||
        EncodeBoundaryAtlas({},expected) != EncodeBoundaryAtlas({},mobility))
      throw std::invalid_argument("Stored surface curves differ from CAD mobility. " + reason);
  }
  // Disk decoding can check the topology before OCCT is loaded. Finish the geometric checks before publication.
  bool direct = false;
  for (const auto& row : records) {
    const auto& p = row.second.point;
    if (!SU2NativeGeometry::IsCADBinding(p.binding)) continue;
    direct = true;
    if (!BindingAdmissible(geometry, next->cad_attachment, p.binding, p.node.p, false, geometry_tolerance))
      throw std::invalid_argument("Invalid boundary parameter point/geometry contract.");
  }
  if (direct && EntityGeometry()) {
    next->ValidateCADTraceEndpoints();
    for (const auto& row : surface) {
      const auto& face = row.second;
      std::array<BoundaryPoint, 3> points;
      bool check = false;
      for (unsigned k = 0; k < 3; ++k) {
        points[k] = records.at(face.v[k]).point;
        check |= SU2NativeGeometry::IsCADBinding(points[k].binding);
      }
      if (check && !next->ContainsEntityFace(face.facet, points))
        throw std::invalid_argument("Physical face violates its model entity/orientation.");
    }
  }
  return next;
}

BoundaryParameterState::BoundaryParameterState(std::shared_ptr<const SU2NativeGeometry::MappedFacetReference> authority,
                                               const BoundaryPoints& points, const std::vector<SurfaceFace>& surface,
                                               uint64_t epoch, size_t ceiling, size_t caller,
                                               const BoundaryCoverage& descriptors, const MobilityPolicy& policy,
                                               AtlasBudget* reservation, double tolerance,
                                               const MappedFacetReference* policy_source,
                                               std::shared_ptr<const SU2NativeCAD::CADReferenceAttachment> cad_att,
                                               bool defer_cad)
    : geometry(std::move(authority)), geometry_tolerance(tolerance), revision(epoch),
      cad_attachment(std::move(cad_att)) {
  if(!geometry || !revision || !std::isfinite(tolerance) || tolerance<0 || (tolerance>0&&tolerance<std::numeric_limits<double>::min()))throw std::invalid_argument("Invalid boundary parameter authority/revision/tolerance.");
  if((policy.identity||!descriptors.faces.empty()||!descriptors.traces.empty())&&!reservation)
    throw std::invalid_argument("Active atlas initialization requires an admitted geometry reservation.");
  size_t descriptor_pieces=0;for(const auto& row:descriptors.faces)descriptor_pieces=transfer_memory::Add(descriptor_pieces,row.second.pieces.size());
  const auto index_bytes=transfer_memory::Add(transfer_memory::Mul(transfer_memory::Mul(surface.size(),3),sizeof(std::pair<Edge,Face>)+4*sizeof(void*)),
      transfer_memory::Mul(transfer_memory::Add(transfer_memory::Mul(surface.size(),3),transfer_memory::Add(surface.size(),descriptor_pieces)),sizeof(std::pair<Id,Face>)+4*sizeof(void*)));
  const size_t bound=transfer_memory::Add(caller,geometry->ResidentBytes(),transfer_memory::Mul(points.size(),2048),transfer_memory::Mul(surface.size(),8192),transfer_memory::Mul(BoundaryCoverageBytes(descriptors),4),
      transfer_memory::Mul(BoundaryAtlasBytes(descriptors,policy),4),index_bytes);
  if(bound==SIZE_MAX || bound>ceiling)throw std::length_error("Boundary parameter initialization exceeds storage admission.");
  AtlasStorage reservation_storage(reservation,bound,ceiling);
  std::map<Id,SU2NativeGeometry::SurfaceBinding> bindings;std::map<Id,Point> actual;
  for(const auto& row:points) {
    const auto& p=row.second;
    if(row.first!=p.node.id || !BindingAdmissible(geometry,cad_attachment,p.binding,p.node.p,cad_attachment==nullptr,tolerance))throw std::invalid_argument("Invalid boundary parameter point/geometry contract.");
    if(!coordinates.emplace(PointKey(p.node.p),p.node.id).second || !supports.emplace(BindingKey(p),p.node.id).second)
      throw std::invalid_argument("Boundary parameter coordinates/support are not unique.");
    records.emplace(row.first,Entry{p,0});bindings.emplace(row.first,p.binding);actual.emplace(row.first,p.node.p);
  }
  coverage=descriptors;mobility=policy;
  if(mobility.identity)for(Id corner:mobility.corners)if(!supports.count(Support{0,corner,0,0}))
    throw std::invalid_argument("Atlas boundary omits a genuine physical corner/branch.");
  SU2NativeGeometry::MappedSurfaceAudit audit;std::string reason;
  if(mobility.identity) {
    auto& budget = *reservation;
    bool mismatch;
    if (const auto replay = FindMobilityPolicyReplay(geometry, mobility, budget, policy_source)) {
      mismatch = !geometry->ChargeMobilityPolicy(replay->work, budget, reason) ||
                 replay->encoded != EncodeBoundaryAtlas({}, mobility);
    } else {
      MobilityPolicy expected;
      const auto env = CurrentPolicyEnvironment();
      const size_t before = budget.work;
      MappedFacetReference::FeatureTest crease;
      if (mobility.version == 2) {
        if (defer_cad && !cad_attachment) {
          // Recompute sheets, chains and corners here. WithCADAttachment verifies the additional edges on the B-Rep.
          crease = [&](const Edge& e, const std::vector<Id>&) { return mobility.features.count(e) != 0; };
        } else {
          crease = CADCreaseTest(*this);
        }
      }
      const bool built = geometry->BuildMobilityPolicy(mobility.angle, mobility.roles, expected, budget, reason,
                                                       nullptr, crease);
      if (built && !budget.within_time) RecordMobilityPolicy(geometry, expected, env, budget.work - before);
      mismatch = !built || EncodeBoundaryAtlas({}, expected) != EncodeBoundaryAtlas({}, mobility);
    }
    if (mismatch) throw std::invalid_argument("Boundary mobility policy differs from immutable geometry/configuration.");
  } else if(!mobility.roles.empty()||!mobility.features.empty()||!mobility.corners.empty()||!mobility.bodies.empty()||!mobility.sheets.empty())
    throw std::invalid_argument("Inactive mobility policy retains nonlegacy declarations.");
  if(EntityGeometry()) {
    if(!mobility.identity||!coverage.faces.empty())throw std::invalid_argument("Entity geometry cannot retain face partitions.");
    std::vector<Face> skin;std::set<Id> used;
    for(const auto& face:surface){std::array<BoundaryPoint,3> points;for(unsigned k=0;k<3;++k){points[k]=records.at(face.v[k]).point;used.insert(face.v[k]);}
      if(!ContainsEntityFace(face.facet,points))throw std::invalid_argument("Physical face violates its model entity/orientation.");skin.push_back(face.v);}
    if(used.size()!=records.size())throw std::invalid_argument("Entity geometry contains unused associations.");
    ValidateDomainSurfaceTopology(skin);
    for(const auto& row:coverage.traces){auto trace=row.second;std::optional<Id> chain;
      if(!NormalizeFeatureTrace(*geometry,mobility,trace,chain,*reservation,reason)||!chain)throw std::invalid_argument("Entity geometry retains a nonfeature path: "+reason);}
  } else if(!AtlasActive(*this)) {
    if(!geometry->ValidateSurface(surface,bindings,actual,audit,reason,surface.size(),ceiling))throw std::invalid_argument(reason);
  } else {
    if(geometry->ReferenceComponents())throw std::invalid_argument("Curved atlas records cannot reinterpret planar component policy.");
    auto& budget=*reservation;std::vector<Face> skin;std::set<Id> used;std::vector<FaceCoverage> covers,original;
    for(const auto& face:surface) {
      FaceCoverage cover;if(!ResolveCoverage(face,cover,budget,reason))throw std::invalid_argument(reason);
      std::array<EdgeTrace,3> traces;std::array<SurfaceBinding,3> binding;std::array<Point,3> realized;
      for(unsigned k=0;k<3;++k){binding[k]=bindings.at(face.v[k]);realized[k]=actual.at(face.v[k]);used.insert(face.v[k]);
        Edge edge{face.v[k],face.v[(k+1)%3]};if(!ResolveTrace(edge,face,traces[k],budget,reason))throw std::invalid_argument(reason);
        if(edge[0]>edge[1])traces[k]=ReverseTrace(traces[k],budget);}
      CheckPolicyCoverage(face.facet,cover,mobility,*geometry,budget,reason);
      if(!geometry->ValidateCoverage(face.facet,binding,realized,cover,traces,budget,reason))throw std::invalid_argument(reason);
      skin.push_back(face.v);covers.push_back(std::move(cover));
    }
    if(used.size()!=records.size())throw std::invalid_argument("Atlas parameter table contains unused boundary points.");
    ValidateDomainSurfaceTopology(skin);
    for(const auto& row:geometry->Reference().Facets()) {
      std::array<SurfaceBinding,3> binding;for(unsigned k=0;k<3;++k)binding[k]=geometry->Vertex(row.second.v[k].id);
      FaceCoverage cover;if(!geometry->ResolveSingleChart(row.first,binding,cover,budget,reason))throw std::invalid_argument(reason);original.push_back(std::move(cover));
    }
    if(!geometry->ValidateCoverageReplacement(original,covers,budget,reason))throw std::invalid_argument(reason);
  }
  for(const auto& face:surface) {
    const auto key=FaceKey(face.v);for(unsigned k=0;k<3;++k){Edge edge{face.v[k],face.v[(k+1)%3]};std::sort(edge.begin(),edge.end());edge_faces.emplace(edge,key);vertex_faces.emplace(face.v[k],key);}
    const auto found=coverage.faces.find(FaceOrder(face.v));
    if(found==coverage.faces.end())facet_faces.emplace(EntityGeometry()?std::get<1>(Entity(face.facet)):geometry->Canonical(face.facet),key);
    else for(const auto& piece:found->second.pieces)facet_faces.emplace(piece.facet,key);
  }
  for(auto face:surface){face.facet=geometry->Canonical(face.facet);face.v=FaceOrder(face.v);if(!this->surface.emplace(FaceKey(face.v),face).second)throw std::invalid_argument("Duplicate accepted parameter face.");
    for(Id id:face.v)++records.at(id).faces;
    for(unsigned k=0;k<3;++k){Edge edge{face.v[k],face.v[(k+1)%3]};std::sort(edge.begin(),edge.end());++edge_counts[edge];edge_incident.emplace(edge,face);}}
  for(const auto& row:coverage.faces)if(!this->surface.count(FaceKey(row.first)) || this->surface.at(FaceKey(row.first)).v!=row.first)
    throw std::invalid_argument("Atlas cover has no accepted oriented physical face.");
  for(const auto& row:coverage.traces)if(!edge_counts.count(row.first))throw std::invalid_argument("Atlas trace has no accepted physical edge.");
  if (EntityGeometry()) ValidateEntityFeatures(*reservation, defer_cad && !cad_attachment);
}
BoundaryParameterState::EntityKey BoundaryParameterState::Entity(Id facet)const {
  return {geometry->Body(facet),mobility.identity?mobility.sheets.at(facet):geometry->Canonical(facet),geometry->Reference().Get(facet).marker};
}
BoundaryPoint BoundaryParameterState::ProjectAffinePoint(Id facet, Node point) const {
  const auto& planes = geometry->Reference().Affine();
  const auto plane = planes.find(facet);
  if (plane == planes.end()) throw std::invalid_argument("Affine point lost its prescribed plane.");
  const SU2NativeGeometry::AffineChart chart(plane->second);
  point.p = chart.Project(point.p);
  const Point flat = chart.Coordinates(point.p);
  return {point, {facet, SU2NativeGeometry::kAffinePlaneBindingVersion, 2, flat.x, flat.y}};
}
bool BoundaryParameterState::ContainsEntityFace(Id facet,const std::array<BoundaryPoint,3>& points)const {
  const auto entity=Entity(facet);std::array<Point,3> actual;for(unsigned k=0;k<3;++k)actual[k]=points[k].node.p;
  auto log_cad2_fail=[&](const char* cause,int bad_k,int n_sides,int n_ent,int n_ori){
    const char* d=std::getenv("SU2_NATIVE_CAD2_DIAG");
    if(!d||d[0]=='\0')return;
    static bool logged=false;
    if(logged)return;
    logged=true;
    std::cerr<<std::setprecision(std::numeric_limits<double>::max_digits10)
             <<"CAD2_CONTAINS_ENTITY_FAIL cause="<<cause<<" facet="<<facet
             <<" entity=("<<std::get<0>(entity)<<","<<std::get<1>(entity)<<","<<std::get<2>(entity)<<")"
             <<" bad_k="<<bad_k<<" sides="<<n_sides<<" ent_match="<<n_ent<<" ori_match="<<n_ori
             <<" v=("<<points[0].node.id<<","<<points[1].node.id<<","<<points[2].node.id<<")"
             <<" p0=("<<actual[0].x<<","<<actual[0].y<<","<<actual[0].z<<")"
             <<" p1=("<<actual[1].x<<","<<actual[1].y<<","<<actual[1].z<<")"
             <<" p2=("<<actual[2].x<<","<<actual[2].y<<","<<actual[2].z<<")"<<std::endl;
  };
  if(SurfaceOrientationSign(actual,actual,nullptr)<=0){log_cad2_fail("surface_orientation_nonpositive",-1,0,0,0);return false;}
  for(unsigned k=0;k<3;++k) {
    const auto& point=points[k];
    if(!BindingAdmissible(geometry,cad_attachment,point.binding,point.node.p,cad_attachment==nullptr,geometry_tolerance)){log_cad2_fail("binding_not_admissible",int(k),0,0,0);return false;}
    if (SU2NativeGeometry::IsAffinePlaneBinding(point.binding)) {
      // CAD-8A.1: Prescribed affine plane interior vertex (e.g., symmetry plane where adjacent CAD wall shifted
      // beyond the legacy triangulated polyline). Enforce exact plane entity match and strict outward orientation
      // (never std::abs, never wall CAD normal).
      if (!geometry->Reference().Affine().count(facet) || Entity(point.binding.feature) != entity) {
        log_cad2_fail("affine_entity_mismatch", int(k), 0, 0, 0);
        return false;
      }
      const auto& ref_f = geometry->Reference().Get(facet);
      const Point e1{actual[1].x - actual[0].x, actual[1].y - actual[0].y, actual[1].z - actual[0].z};
      const Point e2{actual[2].x - actual[0].x, actual[2].y - actual[0].y, actual[2].z - actual[0].z};
      const Point tn{e1.y * e2.z - e1.z * e2.y, e1.z * e2.x - e1.x * e2.z, e1.x * e2.y - e1.y * e2.x};
      const double tn_len = std::hypot(tn.x, tn.y, tn.z);
      if (!(tn_len > 0.0 && std::isfinite(tn_len))) {
        log_cad2_fail("affine_degenerate_face", int(k), 0, 0, 0);
        return false;
      }
      const Point r1{ref_f.v[1].p.x - ref_f.v[0].p.x, ref_f.v[1].p.y - ref_f.v[0].p.y, ref_f.v[1].p.z - ref_f.v[0].p.z};
      const Point r2{ref_f.v[2].p.x - ref_f.v[0].p.x, ref_f.v[2].p.y - ref_f.v[0].p.y, ref_f.v[2].p.z - ref_f.v[0].p.z};
      const Point rn{r1.y * r2.z - r1.z * r2.y, r1.z * r2.x - r1.x * r2.z, r1.x * r2.y - r1.y * r2.x};
      if (!(tn.x * rn.x + tn.y * rn.y + tn.z * rn.z > 0.0)) {
        log_cad2_fail("affine_orientation_violation", int(k), 1, 1, 0);
        return false;
      }
      continue;
    }
    if (SU2NativeGeometry::IsCADBinding(point.binding)) {
      // CAD-3B / CAD-8A.1: persistent CAD vertex on a CAD face/edge/vertex. Verify orientation consistency with the
      // reference facet normal (triangle must not be inverted relative to the CAD sheet or affine plane).
      const auto& ref_f = geometry->Reference().Get(facet);
      const Point e1{actual[1].x - actual[0].x, actual[1].y - actual[0].y, actual[1].z - actual[0].z};
      const Point e2{actual[2].x - actual[0].x, actual[2].y - actual[0].y, actual[2].z - actual[0].z};
      const Point tn{e1.y * e2.z - e1.z * e2.y, e1.z * e2.x - e1.x * e2.z, e1.x * e2.y - e1.y * e2.x};
      const double tn_len = std::hypot(tn.x, tn.y, tn.z);
      if (!(tn_len > 0.0 && std::isfinite(tn_len))) {
        log_cad2_fail("cad_degenerate_face", int(k), 0, 0, 0);
        return false;
      }
      const Point r1{ref_f.v[1].p.x - ref_f.v[0].p.x, ref_f.v[1].p.y - ref_f.v[0].p.y, ref_f.v[1].p.z - ref_f.v[0].p.z};
      const Point r2{ref_f.v[2].p.x - ref_f.v[0].p.x, ref_f.v[2].p.y - ref_f.v[0].p.y, ref_f.v[2].p.z - ref_f.v[0].p.z};
      const Point rn{r1.y * r2.z - r1.z * r2.y, r1.z * r2.x - r1.x * r2.z, r1.x * r2.y - r1.y * r2.x};
      if (tn.x * rn.x + tn.y * rn.y + tn.z * rn.z <= 0.0) {
        // On a prescribed affine plane (e.g., symmetry), the reference normal is exact and constant:
        // never use a wall CAD normal to override a negative dot product on an affine plane!
        const bool is_affine_facet = (geometry->Reference().Affine().count(facet) != 0);
        // P1.4 / CAD-8A.1: On strongly curved CAD patches, check signed orientation against the fluid-oriented OCCT
        // normal on the prescribed CAD face for dim=0/1/2 (never std::abs, requires B-Rep incidence for dim<=1).
        bool ok_cad_normal = (!is_affine_facet && (!cad_attachment || !cad_attachment->model));
        if (!is_affine_facet && cad_attachment && cad_attachment->model) {
          int cf = -1;
          SU2NativeCAD::CADProjection pr{};
          if (point.binding.dimension == 2) {
            cf = int(point.binding.feature);
            pr = cad_attachment->model->EvaluateFace(cf, point.binding.u, point.binding.v, false, true);
          } else if (CADFeatureEndpointValid(geometry, cad_attachment, geometry_tolerance, facet, point)) {
            const auto fit = cad_attachment->facet_to_cad_face.find(facet);
            if (fit != cad_attachment->facet_to_cad_face.end() && fit->second >= 0) {
              cf = fit->second;
              const Point tri_c{(actual[0].x + actual[1].x + actual[2].x) / 3.0,
                                (actual[0].y + actual[1].y + actual[2].y) / 3.0,
                                (actual[0].z + actual[1].z + actual[2].z) / 3.0};
              pr = cad_attachment->model->ProjectOnSpecificFace(tri_c, cf, false, true);
            }
          }
          const double nl = std::hypot(pr.normal.x, pr.normal.y, pr.normal.z);
          if (cf >= 0 && pr.valid && pr.in_trim && nl > 0.5) {
            // Determine the CAD sheet's fluid-side sign from the reference facet centroid on the same CAD face.
            const Point ref_c{(ref_f.v[0].p.x + ref_f.v[1].p.x + ref_f.v[2].p.x) / 3.0,
                              (ref_f.v[0].p.y + ref_f.v[1].p.y + ref_f.v[2].p.y) / 3.0,
                              (ref_f.v[0].p.z + ref_f.v[1].p.z + ref_f.v[2].p.z) / 3.0};
            const auto pr_ref = cad_attachment->model->ProjectOnSpecificFace(ref_c, cf, false, true);
            double sheet_sign = 0.0;
            if (pr_ref.valid && pr_ref.in_trim &&
                std::hypot(pr_ref.normal.x, pr_ref.normal.y, pr_ref.normal.z) > 0.5) {
              const double rdot = rn.x * pr_ref.normal.x + rn.y * pr_ref.normal.y + rn.z * pr_ref.normal.z;
              if (rdot > 0.0) sheet_sign = 1.0;
              else if (rdot < 0.0) sheet_sign = -1.0;
            }
            if (sheet_sign != 0.0) {
              const double dot_signed =
                  sheet_sign * (tn.x * pr.normal.x + tn.y * pr.normal.y + tn.z * pr.normal.z) / (tn_len * nl);
              ok_cad_normal = (dot_signed > 0.05);
            }
          }
        }
        if (!ok_cad_normal) {
          log_cad2_fail("cad_orientation_violation", int(k), 1, 1, 0);
          return false;
        }
      }
      continue;
    }
    bool incident=false;int n_sides=0,n_ent=0,n_ori=0;
    geometry->ForFacets(point.binding,[&](Id side){
      ++n_sides;
      if(Entity(side)==entity){++n_ent;if(geometry->OrientedFace(side,point.binding,actual)){++n_ori;incident=true;}}});
    if(!incident){log_cad2_fail(n_ent>0?"orientation_violation":(n_sides>0?"entity_mismatch":"no_incident_facets"),int(k),n_sides,n_ent,n_ori);return false;}
  }
  return true;
}
void BoundaryParameterState::BindCADTraceEnds(Edge edge, EdgeTrace& trace, const BoundaryPoints& points,
                                              AtlasBudget& budget) const {
  if (trace.pieces.empty()) throw std::invalid_argument("Missing child CAD trace.");
  for (unsigned end = 0; end < 2; ++end) {
    auto& piece = end ? trace.pieces.back() : trace.pieces.front();
    if (end && trace.pieces.size() == 1) break;
    const auto incident = [&](Id facet) {
      for (unsigned i = 0; i < 2; ++i) {
        if (trace.pieces.size() > 1 && end != i) continue;
        const auto& point = points.at(edge[i]);
        if (IsCADBinding(point.binding) &&
            !CADFeatureEndpointValid(geometry, cad_attachment, geometry_tolerance, facet, point))
          return false;
      }
      return true;
    };
    if (incident(piece.facet)) continue;

    // The canonical atlas chart can lose incidence when a CAD curve changes one of its two sides.
    AtlasStorage storage(&budget, transfer_memory::Add(budget.caller_bytes, transfer_memory::Mul(3, TraceBytes(trace))),
                         budget.maximum_bytes);
    std::vector<uint64_t> a, b;
    std::string reason;
    if (!geometry->ReferencePointKey(piece.facet, piece.first, a, budget, reason) ||
        !geometry->ReferencePointKey(piece.facet, piece.last, b, budget, reason))
      throw std::invalid_argument(reason);
    if (a.at(0) > 1 || b.at(0) > 1) throw std::invalid_argument("CAD trace leaves its original edge.");
    const auto& key = a[0] == 1 ? a : b;
    Edge original = key[0] == 1 ? Edge{key.at(1), key.at(2)} : Edge{a.at(1), b.at(1)};
    std::sort(original.begin(), original.end());
    const Id inherited = piece.facet;
    geometry->ForFacets(geometry->EdgePoint(original, .5), [&](Id facet) {
      if (facet == inherited || !incident(facet)) return;
      ExactBary first, last;
      if (!geometry->ReferenceParameters(facet, a, first, budget, reason) ||
          !geometry->ReferenceParameters(facet, b, last, budget, reason))
        throw std::invalid_argument("Cannot express child CAD trace on its incident chart. " + reason);
      if (piece.facet != inherited) throw std::invalid_argument("Ambiguous CAD trace incidence.");
      piece.facet = facet;
      piece.first = std::move(first);
      piece.last = std::move(last);
    });
    if (piece.facet == inherited) throw std::invalid_argument("No incident chart for child CAD trace.");
  }
}

void BoundaryParameterState::ValidateCADTraceEndpoints() const {
  for (const auto& row : coverage.traces) {
    for (unsigned end = 0; end < 2; ++end) {
      const auto& point = records.at(row.first[end]).point;
      if (!SU2NativeGeometry::IsCADBinding(point.binding)) continue;
      const auto& piece = end ? row.second.pieces.back() : row.second.pieces.front();
      if (!CADFeatureEndpointValid(geometry, cad_attachment, geometry_tolerance, piece.facet, point))
        throw std::invalid_argument("Entity feature trace CAD endpoint fails curve/incidence validation. Edge " +
                                    std::to_string(row.first[0]) + "-" + std::to_string(row.first[1]) +
                                    " endpoint " + std::to_string(end) + " facet " + std::to_string(piece.facet) +
                                    " dimension " + std::to_string(point.binding.dimension) + " entity " +
                                    std::to_string(point.binding.feature));
    }
  }
}

void BoundaryParameterState::ValidateEntityFeatures(AtlasBudget& budget, bool defer_cad) const {
  const auto scratch=transfer_memory::Add(budget.caller_bytes,transfer_memory::Mul(mobility.features.size(),2048),
      transfer_memory::Mul(coverage.traces.size(),256));AtlasStorage storage(&budget,scratch,budget.maximum_bytes);
  std::vector<EdgeTrace> original;original.reserve(mobility.features.size());std::string reason;
  for(const auto& row:mobility.features) {
    const auto binding=geometry->EdgePoint(row.first,.5);Id facet=UINT64_MAX;
    geometry->ForFacets(binding,[&](Id side){facet=std::min(facet,side);});
    ExactBary first,last;ExactRatio one;
    if(!geometry->BindingParameters(facet,geometry->Vertex(row.first[0]),first,budget,reason)||
       !geometry->BindingParameters(facet,geometry->Vertex(row.first[1]),last,budget,reason)||!ExactInteger(1,one,budget,reason))throw std::invalid_argument(reason);
    original.push_back({{{facet,std::move(first),std::move(last),std::move(one)}}});
  }
  std::vector<std::pair<const EdgeTrace*,int>> uses;uses.reserve(original.size()+coverage.traces.size());
  for(const auto& trace:original)uses.push_back({&trace,-1});
  bool cad_endpoints = false;
  for(const auto& row:coverage.traces) {
    if(!edge_counts.count(row.first)||row.first[0]>=row.first[1]||row.second.pieces.empty())throw std::invalid_argument("Entity curve has no physical edge.");
    auto normalized=row.second;std::optional<Id> chain;
    if(!NormalizeFeatureTrace(*geometry,mobility,normalized,chain,budget,reason)||!chain)throw std::invalid_argument("Invalid entity feature trace: "+reason);
    bool equal=false;if(row.second.pieces.size()!=normalized.pieces.size() || !geometry->CompareTraces(row.second,normalized,equal,budget,reason)||!equal)throw std::invalid_argument("Entity feature trace is not canonical.");
    for(unsigned endpoint=0;endpoint<2;++endpoint) {
      const auto& piece=endpoint?row.second.pieces.back():row.second.pieces.front();const auto& parameter=endpoint?piece.last:piece.first;
      const auto& ep_bp = records.at(row.first[endpoint]).point;
      if (SU2NativeGeometry::IsCADBinding(ep_bp.binding)) {
        cad_endpoints = true;
        continue;
      }
      ExactBary binding;std::vector<uint64_t> actual,expected;
      if(!geometry->BindingParameters(piece.facet,ep_bp.binding,binding,budget,reason)||
         !geometry->ReferencePointKey(piece.facet,binding,actual,budget,reason)||
         !geometry->ReferencePointKey(piece.facet,parameter,expected,budget,reason)||actual!=expected)
        throw std::invalid_argument("Entity feature trace endpoints differ from persistent associations.");
    }
    uses.push_back({&row.second,1});
  }
  if (cad_endpoints && !defer_cad) ValidateCADTraceEndpoints();
  if(!geometry->ValidateFeatureReplacement(uses,mobility,false,budget,reason))throw std::invalid_argument(reason);
}
std::shared_ptr<BoundaryParameterState> BoundaryParameterState::WithEntityGeometry(double tolerance,
    AtlasBudget& budget,size_t ceiling,size_t caller)const {
  SU2NativeTiming3D::Scope timer(SU2NativeTiming3D::Operation::GeometryPreparation);
  if(!(std::isfinite(tolerance)&&tolerance>=std::numeric_limits<double>::min())||!mobility.identity)
    throw std::invalid_argument("Entity geometry requires a physical mobility policy and absolute tolerance.");
  const auto live=transfer_memory::Add(caller,geometry->ResidentBytes(),transfer_memory::Mul(ResidentBytes(),3));
  if(live==SIZE_MAX||live>ceiling)throw std::length_error("Entity geometry migration exceeds storage admission.");
  AtlasStorage storage(&budget,live,ceiling);auto next=std::make_shared<BoundaryParameterState>(*this);
  next->geometry_tolerance=tolerance;next->certificate_revision=0;next->geometry_certificates.clear();
  BoundaryCoverage fresh;std::string reason;
  if (!EntityGeometry() && cad_attachment && cad_attachment->model) {
    // At this point the actual tolerance is available. Reuse the plane/cubic decisions made by the ranks.
    MobilityEdgeDecisions base;
    const size_t count = geometry->MobilityEdgeCount();
    const auto bytes = transfer_memory::Add(live,transfer_memory::Mul(count,2));
    if (bytes == SIZE_MAX || bytes > ceiling) throw std::length_error("CAD mobility decisions exceed storage.");
    AtlasStorage scratch(&budget,bytes,ceiling);
    base.protect.reserve(count);
    base.units.resize(count,1);
    for (size_t e=0; e<count; ++e) base.protect.push_back(mobility.features.count(geometry->OriginalEdge(e)) != 0);
    if (!geometry->BuildMobilityPolicy(mobility.angle, mobility.roles, next->mobility, budget, reason,
                                       &base, CADCreaseTest(*next))) throw std::invalid_argument(reason);
    for (Id corner : next->mobility.corners)
      if (!supports.count(Support{0,corner,0,0})) throw std::invalid_argument("Missing original CAD corner.");
  }
  if(EntityGeometry())fresh=coverage;
  else for(const auto& row:edge_incident) {
    EdgeTrace trace;
    if (!ResolveTrace(row.first, row.second, trace, budget, reason)) throw std::invalid_argument(reason);
    std::optional<Id> chain;if(!NormalizeFeatureTrace(*geometry,next->mobility,trace,chain,budget,reason))throw std::invalid_argument(reason);
    if(chain)fresh.traces.emplace(row.first,std::move(trace));
  }
  next->coverage=std::move(fresh);next->facet_faces.clear();
  for(const auto& row:surface){std::array<BoundaryPoint,3> p;for(unsigned k=0;k<3;++k)p[k]=records.at(row.second.v[k]).point;
    if(!next->ContainsEntityFace(row.second.facet,p))throw std::invalid_argument("Legacy face fails entity association/orientation migration.");
    next->facet_faces.emplace(std::get<1>(next->Entity(row.second.facet)),row.first);}
  next->ValidateEntityFeatures(budget);return next;
}
double BoundaryParameterState::EntityFaceError(Id facet,const std::array<SurfaceBinding,3>& binding,
    const std::array<Point,3>& p,AtlasBudget* budget,SurfaceQueryNeed need,double maximum)const {
  if(!EntityGeometry())throw std::invalid_argument("Entity face error requires an absolute geometry tolerance.");
  if(budget)budget->CheckTime();
  const auto& state=*this;const auto& g=*geometry;
  const double accuracy = state.GeometryTolerance();
  const double limit = need.marker_tolerance && active_marker_tolerance ?
      active_marker_tolerance->Marker(g.Reference().Get(facet).marker) : accuracy;
  if(need.kind==SurfaceQueryNeed::Kind::Limit&&
      (!std::isfinite(need.stop_above)||need.stop_above<limit))
    throw std::invalid_argument("Invalid entity face error cutoff.");
  if (cad_attachment && cad_attachment->model && !g.Reference().Affine().count(facet)) {
    const auto cfit = cad_attachment->facet_to_cad_face.find(facet);
    const bool any_cad = std::any_of(binding.begin(), binding.end(),
                                     [](const SurfaceBinding& b) { return SU2NativeGeometry::IsCADBinding(b); });
    if ((cfit != cad_attachment->facet_to_cad_face.end() && cfit->second >= 0) || any_cad) {
      const auto& cad = *cad_attachment->model;
      const double max_d = (cad.Diagonal() > 0.0) ? 0.05 * cad.Diagonal() : 1e30;
      // Build persistent (face_id, u, v) seed from CAD bindings or vertex_associations (avoiding (0,0) fallback).
      SU2NativeCAD::CADEntityAssociation hint;
      std::array<SU2NativeCAD::CADEntityAssociation, 3> vhints;
      for (unsigned k = 0; k < 3; ++k) {
        if (SU2NativeGeometry::IsCADBinding(binding[k])) {
          vhints[k].dim = uint8_t(binding[k].dimension);
          vhints[k].entity_id = int(binding[k].feature);
          vhints[k].u = binding[k].u;
          vhints[k].v = binding[k].v;
          vhints[k].in_trim = true;
        } else if (binding[k].dimension == 0) {
          // P1.3: binding[k].feature is the immutable original PlanarReference vertex ID (not a renumbered node.id).
          const auto& ref_map = cad_attachment->ref_vertex_associations.empty()
                                    ? cad_attachment->vertex_associations
                                    : cad_attachment->ref_vertex_associations;
          const auto vit = ref_map.find(binding[k].feature);
          if (vit != ref_map.end() && vit->second.Valid()) vhints[k] = vit->second;
        }
      }
      int common_cf = -1;
      double su = 0.0, sv = 0.0;
      int n_dim2 = 0;
      for (unsigned k = 0; k < 3; ++k) {
        if (vhints[k].dim == 2 && vhints[k].Valid()) {
          if (common_cf < 0) common_cf = vhints[k].entity_id;
          if (vhints[k].entity_id == common_cf) {
            su += vhints[k].u;
            sv += vhints[k].v;
            ++n_dim2;
          }
        }
      }
      if (n_dim2 > 0 && common_cf >= 0) {
        hint.dim = 2;
        hint.entity_id = common_cf;
        hint.u = su / double(n_dim2);
        hint.v = sv / double(n_dim2);
        hint.in_trim = true;
      } else {
        for (unsigned k = 0; k < 3; ++k) {
          if (vhints[k].Valid()) {
            hint = vhints[k];
            break;
          }
        }
      }
      if (!hint.Valid() && cfit != cad_attachment->facet_to_cad_face.end() && cfit->second >= 0) {
        hint.dim = 2;
        hint.entity_id = cfit->second;
        hint.in_trim = true;
      }
      const std::array<std::array<double, 3>, 4> weights{
          {{1.0 / 3.0, 1.0 / 3.0, 1.0 / 3.0}, {0.5, 0.5, 0.0}, {0.0, 0.5, 0.5}, {0.5, 0.0, 0.5}}};
      double max_err = maximum;
      for (const auto& w : weights) {
        const Point q{w[0] * p[0].x + w[1] * p[1].x + w[2] * p[2].x,
                      w[0] * p[0].y + w[1] * p[1].y + w[2] * p[2].y,
                      w[0] * p[0].z + w[1] * p[1].z + w[2] * p[2].z};
        const auto pr = hint.Valid() ? cad.ProjectLocal(q, hint, max_d, nullptr, true)
                                     : cad.ProjectToFace(q, -1, nullptr, max_d, true);
        if (pr.valid && pr.in_trim) {
          max_err = std::max(max_err, pr.distance);
        } else {
          if (cfit == cad_attachment->facet_to_cad_face.end()) return std::numeric_limits<double>::infinity();
          const double d = cad.TrimDistance(q, cfit->second, std::min(limit, max_d), budget);
          if (!std::isfinite(d)) return d;
          max_err = std::max(max_err, d);
        }
      }
      return max_err;
    }
  }
  auto query=[&](const std::vector<Id>& support) {
    const auto classification=MappedFacetReference::SurfaceBoundPurpose::Classification;
    const double upper=g.BoundPhysicalSurface(support,{p},{limit, accuracy},*budget,classification);
    if(need.kind==SurfaceQueryNeed::Kind::Classify||upper<=limit)return upper;
    const auto purpose=need.kind==SurfaceQueryNeed::Kind::Limit ? MappedFacetReference::SurfaceBoundPurpose::ErrorLimit :
        MappedFacetReference::SurfaceBoundPurpose::ErrorMagnitude;
    return std::min(upper,g.BoundPhysicalSurface(support,{p},{limit, accuracy},*budget,purpose,need.stop_above));
  };
  bool direct=true;for(const auto& b:binding)direct=direct&&!SU2NativeGeometry::IsDirectSurfaceBinding(b)&&g.Supports(facet,b);
  if(direct){const auto start=std::chrono::steady_clock::now();double result;
    try{result=std::max(maximum,g.SurfaceError(facet,binding,p));}
    catch(...){g.RecordDirectQuery(std::chrono::duration<double>(std::chrono::steady_clock::now()-start).count(),0,true);throw;}
    g.RecordDirectQuery(std::chrono::duration<double>(std::chrono::steady_clock::now()-start).count(),0,false);
    if(result>limit&&maximum<=limit&&budget) {
      // A failed correspondence upper bound need not imply a distance violation.
      const auto scratch=transfer_memory::Add(budget->caller_bytes,256,2*sizeof(Id),2*sizeof(std::array<Point,3>));
      AtlasStorage storage(budget,scratch,budget->maximum_bytes);
      const std::vector<Id> support{facet};
      result=std::max(maximum,std::min(result,query(support)));
    }
    return result;}

  if(!budget)throw std::invalid_argument("Entity surface query lacks a geometry reservation.");
  const auto support_start=std::chrono::steady_clock::now();
  Point lo=p[0],hi=p[0];const auto model=SU2NativeGeometry::IsDirectSurfaceBinding(binding[0])?p[0]:g.Realize(binding[0]);double radius=0;
  for(auto q:p){lo={std::min(lo.x,q.x),std::min(lo.y,q.y),std::min(lo.z,q.z)};hi={std::max(hi.x,q.x),std::max(hi.y,q.y),std::max(hi.z,q.z)};
    radius=std::max(radius,std::hypot(q.x-model.x,q.y-model.y,q.z-model.z));}
  radius=std::nextafter(radius+limit,INFINITY);
  lo={std::nextafter(lo.x-radius,-INFINITY),std::nextafter(lo.y-radius,-INFINITY),std::nextafter(lo.z-radius,-INFINITY)};
  hi={std::nextafter(hi.x+radius,INFINITY),std::nextafter(hi.y+radius,INFINITY),std::nextafter(hi.z+radius,INFINITY)};
  auto candidates=g.NearbySurfaceFacets(facet,{lo,hi},budget);const auto entity=state.Entity(facet);
  candidates.erase(std::remove_if(candidates.begin(),candidates.end(),[&](Id id){return state.Entity(id)!=entity;}),candidates.end());
  g.RecordSupportQuery(std::chrono::duration<double>(std::chrono::steady_clock::now()-support_start).count(),candidates.size());
  if(candidates.empty())throw std::invalid_argument("Entity surface query lost its supporting geometry.");
  return std::max(maximum,query(candidates));
}
std::vector<double> BoundaryParameterState::OwnedFaceReverseBounds(const std::vector<SurfaceFace>& owned_faces,
                                                                   AtlasBudget& budget,
                                                                   const std::vector<double>* held) const {
  if (!EntityGeometry()) throw std::invalid_argument("Owned face proof requires entity geometry.");
  if (held && held->size() != owned_faces.size())
    throw std::invalid_argument("Held face bounds do not match the faces.");
  AtlasStorage storage(
      &budget,
      transfer_memory::Add(budget.caller_bytes, transfer_memory::Mul(geometry->Reference().Facets().size(), 256)),
      budget.maximum_bytes);
  namespace cert = ::SU2Native3D::geometry_certificates;
  auto* certificates = cert::active;
  if (certificates && (!certificates->eligible || !certificates->SameStage(*this) || geometry->ReferenceComponents()))
    certificates = nullptr;
  std::optional<AtlasStorage> certificate_storage;
  if (certificates) {
    const auto old_bytes = transfer_memory::Bytes(certificates->proof);
    const auto count = transfer_memory::Add(certificates->proof.size(), owned_faces.size());
    const auto live = transfer_memory::Add(budget.caller_bytes,
        certificates->Bytes() - certificates->atlas_charged_bytes);
    certificates->Reserve(certificates->proof, count, live, budget.maximum_bytes);
    const auto growth = transfer_memory::Bytes(certificates->proof) - old_bytes;
    certificate_storage.emplace(&budget, transfer_memory::Add(live, growth), budget.maximum_bytes);
  }
  std::map<EntityKey, double> bounds;
  for (const auto& row : geometry->Reference().Facets()) bounds.emplace(Entity(row.first), 0);
  for (size_t index = 0; index < owned_faces.size(); ++index) {
    const auto& owned = owned_faces[index];
    budget.CheckTime();
    // Use the accepted canonical ordering so partitioning cannot change query inputs.
    const auto& face = surface.at(FaceKey(owned.v));
    const auto entity = Entity(face.facet);
    if (entity != Entity(owned.facet)) throw std::invalid_argument("Owned face entity differs from state.");
    auto& reverse = bounds.at(entity);
    const double limit = MarkerTolerance(std::get<2>(entity), geometry_tolerance);
    if (geometry->ReferenceComponents() || reverse > limit) continue;
    std::array<Point, 3> points;
    std::array<SurfaceBinding, 3> bindings;
    for (unsigned k = 0; k < 3; ++k) {
      const auto& point = records.at(face.v[k]).point;
      points[k] = point.node.p;
      bindings[k] = point.binding;
    }
    // A previous accepted proof of the identical face on this authority and policy supplies its bound (design FP4).
    std::optional<cert::Key> key;
    const cert::Record* reused = nullptr;
    if (certificates) {
      key = cert::FaceKey(*this, face.facet, bindings, points);
      reused = certificates->ReusableProof(*key, limit);
    }
    // Design F1: otherwise a step-C bound of this exact query from this event, held on some rank.
    const bool step_c = certificates && !reused && held && cert::Qualified((*held)[index], limit);
    const double bound =
        reused   ? reused->bound
        : step_c ? (*held)[index]
                 : EntityFaceError(face.facet, bindings, points, &budget, SurfaceQueryNeed::Magnitude().ForMarker());
    if (certificates) {
      if (reused || step_c) {
        ++certificates->proof_reused;
        if (limit > geometry_tolerance) ++certificates->proof_reused_loose;
      } else {
        ++certificates->proof_computed;
      }
    }
    if (certificates && cert::Qualified(bound, limit)) {
      const auto* first = certificates->Find(*key);
      certificates->proof.push_back({*key, first ? first->origin : cert::Origin::Proof, bound});
    }
    reverse = std::isfinite(bound) && bound >= 0 ? std::max(reverse, bound) : INFINITY;
  }
  std::vector<double> result;
  result.reserve(bounds.size());
  for (const auto& row : bounds) result.push_back(row.second);
  return result;
}
size_t BoundaryParameterState::CertificateLiveBytes(const AtlasBudget& budget) const {
  const auto temporary = transfer_memory::Add(transfer_memory::Mul(surface.size(), 160),
                                              transfer_memory::Mul(geometry->Reference().Facets().size(), 256));
  return transfer_memory::Add(budget.caller_bytes, temporary);
}

std::map<BoundaryParameterState::EntityKey, BoundaryParameterState::EntitySurface>
BoundaryParameterState::CertificateSurfaces(AtlasBudget& budget, bool complete,
                                            const std::vector<double>* reverse_bounds) const {
  // Per-entity metadata remains inside the admitted 256 bytes per reference facet.
  std::map<EntityKey, EntitySurface> physical;
  const bool facewise = complete && !geometry->ReferenceComponents();
  for (const auto& row : geometry->Reference().Facets()) {
    budget.CheckTime();
    ++physical[Entity(row.first)].roots;
  }
  if (reverse_bounds) {
    if (!complete || reverse_bounds->size() != physical.size())
      throw std::invalid_argument("Incomplete reduced entity bounds.");
    size_t i = 0;
    for (auto& row : physical) {
      const double bound = reverse_bounds->at(i++);
      row.second.reverse = std::isfinite(bound) && bound >= 0 ? bound : INFINITY;
    }
  }
  for (const auto& row : surface) {
    budget.CheckTime();
    std::array<Point, 3> points;
    std::array<SurfaceBinding, 3> binding;
    for (unsigned k = 0; k < 3; ++k) {
      const auto& point = records.at(row.second.v[k]).point;
      points[k] = point.node.p;
      binding[k] = point.binding;
    }
    const auto key = Entity(row.second.facet);
    auto& entity = physical.at(key);
    entity.faces.push_back(points);
    if (facewise && !reverse_bounds && entity.reverse <= MarkerTolerance(std::get<2>(key), geometry_tolerance)) {
      const double bound = EntityFaceError(row.second.facet, binding, points, &budget,
                                         SurfaceQueryNeed::Magnitude().ForMarker());
      entity.reverse = std::isfinite(bound) && bound >= 0 ? std::max(entity.reverse, bound) : INFINITY;
    }
  }
  return physical;
}

namespace {
MappedFacetReference::SurfaceUnionBounds QueryEntityCertificate(const NativeMappedGeometryBackend3D& backend,
    const State::EntityKey& entity, const std::vector<std::array<Point, 3>>& faces, SurfaceQueryTolerance tolerance,
    AtlasBudget& budget, GeometryErrorDirection direction, ProofShare share = {}) {
  GeometrySupport scope;
  std::tie(scope.body, scope.sheet, scope.marker) = entity;
  MappedFacetReference::SurfaceUnionBounds result;
  std::string reason;
  if (!backend.PatchErrorBounds(scope, faces, tolerance, result, budget, reason, direction, share))
    throw std::invalid_argument(reason);
  return result;
}

void CompleteEntityCertificate(MappedFacetReference::SurfaceUnionBounds& result, double reverse,
                               size_t faces, double tolerance) {
  result.mesh_to_model = reverse;
  result.physical_pieces = faces;
  result.within_tolerance =
      !result.outside_tolerance && result.model_to_mesh <= tolerance && result.mesh_to_model <= tolerance;
}
}  // namespace

const BoundaryParameterState::Certificates& BoundaryParameterState::GeometryCertificates(
    AtlasBudget& budget, bool complete, const std::vector<double>* reverse_bounds, Certificates* complete_proof) const {
  SU2NativeTiming3D::Scope certificate_timer(SU2NativeTiming3D::Operation::Certification);
  budget.CheckTime();
  if (!EntityGeometry()) throw std::invalid_argument("Entity geometry certificate requested from a legacy face partition.");
  // List-mode complete proof uses separate storage and never replaces the strict donor enclosure.
  if (complete && active_marker_tolerance && !complete_proof)
    throw std::invalid_argument("List-mode geometry proof requires separate result storage.");
  // A source enclosure alone never substitutes for both directed proofs.
  if (!complete && certificate_revision == revision) return geometry_certificates;
  AtlasStorage storage(&budget, CertificateLiveBytes(budget), budget.maximum_bytes);
  const auto physical = CertificateSurfaces(budget, complete, reverse_bounds);
  const bool facewise = complete && !geometry->ReferenceComponents();
  NativeMappedGeometryBackend3D backend(geometry, mobility);
  Certificates fresh;
  for (const auto& row : physical) {
    const auto& entity = row.second;
    const double limit = complete ? MarkerTolerance(std::get<2>(row.first), geometry_tolerance) : geometry_tolerance;
    const bool reverse_known = facewise && entity.reverse <= limit;
    const auto direction = complete && !reverse_known ? GeometryErrorDirection::Both : GeometryErrorDirection::ModelToMesh;
    auto result = QueryEntityCertificate(backend, row.first, entity.faces, {limit, geometry_tolerance}, budget, direction);
    if (reverse_known) CompleteEntityCertificate(result, entity.reverse, entity.faces.size(), limit);
    fresh.emplace(row.first, result);
  }
  if (complete && complete_proof) {
    *complete_proof = std::move(fresh);
    return *complete_proof;
  }
  geometry_certificates = std::move(fresh);
  certificate_revision = revision;
  return geometry_certificates;
}

bool BoundaryParameterState::ReverseProofComplete(const std::vector<double>& reverse_bounds) const {
  if (!EntityGeometry() || geometry->ReferenceComponents()) return false;
  if (!active_marker_tolerance)
    for (const auto bound : reverse_bounds)
      if (!std::isfinite(bound) || bound < 0 || bound > geometry_tolerance) return false;
  std::set<EntityKey> entities;
  for (const auto& row : geometry->Reference().Facets()) entities.insert(Entity(row.first));
  if (reverse_bounds.size() != entities.size()) return false;
  if (active_marker_tolerance) {
    size_t i = 0;
    for (const auto& entity : entities) {
      const double bound = reverse_bounds[i++];
      if (!std::isfinite(bound) || bound < 0 || bound > MarkerTolerance(std::get<2>(entity), geometry_tolerance))
        return false;
    }
  }
  return true;
}

std::vector<ModelShareBound> BoundaryParameterState::ModelProofShare(
    AtlasBudget& budget, const std::vector<double>& reverse_bounds, ProofShare share) const {
  if (!ReverseProofComplete(reverse_bounds)) throw std::invalid_argument("Incomplete reduced entity bounds.");
  SU2NativeTiming3D::Scope certificate_timer(SU2NativeTiming3D::Operation::Certification);
  budget.CheckTime();
  AtlasStorage storage(&budget, CertificateLiveBytes(budget), budget.maximum_bytes);
  const auto physical = CertificateSurfaces(budget, true, &reverse_bounds);
  NativeMappedGeometryBackend3D backend(geometry, mobility);
  std::vector<ModelShareBound> result;
  result.reserve(physical.size());
  for (const auto& row : physical) {
    const auto& entity = row.second;
    const double limit = MarkerTolerance(std::get<2>(row.first), geometry_tolerance);
    const auto bound = QueryEntityCertificate(backend, row.first, entity.faces, {limit, geometry_tolerance}, budget,
                                              GeometryErrorDirection::ModelToMesh, share);
    const size_t kept = share.part < entity.roots ? 1 + (entity.roots - 1 - share.part) / share.parts : 0;
    result.push_back({bound.model_to_mesh, bound.outside_tolerance, kept});
  }
  return result;
}

const BoundaryParameterState::Certificates& BoundaryParameterState::AdoptModelProof(
    const std::vector<double>& reverse_bounds, const std::vector<ModelShareBound>& joined,
    Certificates* complete_proof) const {
  if (active_marker_tolerance && !complete_proof)
    throw std::invalid_argument("List-mode geometry proof requires separate result storage.");
  Certificates fresh;
  for (const auto& row : geometry->Reference().Facets()) fresh.try_emplace(Entity(row.first));
  if (joined.size() != fresh.size() || reverse_bounds.size() != fresh.size())
    throw std::invalid_argument("Incomplete joined entity proof.");
  for (const auto& row : surface) ++fresh.at(Entity(row.second.facet)).physical_pieces;
  size_t i = 0;
  for (auto& row : fresh) {
    auto& result = row.second;
    result.model_to_mesh = joined[i].model_to_mesh;
    result.outside_tolerance = joined[i].outside;
    CompleteEntityCertificate(result, reverse_bounds[i], result.physical_pieces,
                              MarkerTolerance(std::get<2>(row.first), geometry_tolerance));
    ++i;
  }
  if (complete_proof) {
    *complete_proof = std::move(fresh);
    return *complete_proof;
  }
  geometry_certificates = std::move(fresh);
  certificate_revision = revision;
  return geometry_certificates;
}

std::shared_ptr<BoundaryParameterState> BoundaryParameterState::WithMobilityPolicy(
    double angle, const std::map<int, int>& roles, AtlasBudget& reservation, size_t ceiling, size_t caller,
    std::optional<MobilityEdgeDecisions> decided) const {
  if(geometry->ReferenceComponents())throw std::invalid_argument("Curved mobility policy cannot reinterpret planar components.");
  if(mobility.identity&&(angle!=mobility.angle||roles!=mobility.roles))
    throw std::invalid_argument("Accepted boundary mobility policy differs from requested configuration.");
  const auto live=transfer_memory::Add(caller,geometry->ResidentBytes(),ResidentBytes());
  if(live==SIZE_MAX||live>ceiling)throw std::length_error("Boundary mobility policy setup exceeds storage admission.");
  AtlasStorage scope(&reservation,live,ceiling);MobilityPolicy policy;std::string reason;
  const auto env = CurrentPolicyEnvironment();
  const size_t before = reservation.work;
  if (!geometry->BuildMobilityPolicy(angle, roles, policy, reservation, reason, decided ? &*decided : nullptr))
    throw std::invalid_argument(reason);
  decided.reset();  // The gathered decisions are released before the state copy (Codex PREP1 pass 3, blocker 2).
  if (!reservation.within_time) RecordMobilityPolicy(geometry, policy, env, reservation.work - before);
  if(mobility.identity&&(mobility.version!=policy.version||mobility.identity!=policy.identity||
      !EqualDouble(mobility.angle,policy.angle)||mobility.roles!=policy.roles||mobility.features!=policy.features||
      mobility.corners!=policy.corners||mobility.bodies!=policy.bodies||mobility.sheets!=policy.sheets))
    throw std::invalid_argument("Accepted boundary mobility policy differs from immutable geometry/configuration.");
  for(Id corner:policy.corners)if(!supports.count(Support{0,corner,0,0}))
    throw std::invalid_argument("Boundary mobility policy requires a missing genuine physical corner/branch.");
  if(!mobility.identity)for(const auto& row:surface) {
    const auto& face=row.second;const auto& original=geometry->Reference().Get(face.facet);
    std::array<SurfaceBinding,3> binding;std::array<Point,3> actual;Face features,original_ids;
    bool original_face=!coverage.faces.count(FaceOrder(face.v));
    for(unsigned k=0;k<3;++k) {
      const auto& point=records.at(face.v[k]).point;binding[k]=point.binding;actual[k]=point.node.p;
      features[k]=binding[k].feature;original_ids[k]=original.v[k].id;
      original_face=original_face&&binding[k].dimension==0&&binding[k].version==geometry->Version();
      bool exact=false;for(const auto& n:original.v)if(n.id==binding[k].feature)
        exact=EqualDouble(n.p.x,actual[k].x)&&EqualDouble(n.p.y,actual[k].y)&&EqualDouble(n.p.z,actual[k].z);
      original_face=original_face&&exact;
      Edge edge{face.v[k],face.v[(k+1)%3]};std::sort(edge.begin(),edge.end());
      original_face=original_face&&!coverage.traces.count(edge);
    }
    // Original corners inherit the authority's positive cubic Jacobian against this exact chord normal.
    if(original_face&&FaceOrder(features)==FaceOrder(original_ids))continue;
    FaceCoverage cover;std::array<EdgeTrace,3> traces;
    if(!ResolveCoverage(face,cover,reservation,reason))throw std::invalid_argument(reason);
    for(unsigned k=0;k<3;++k){Edge edge{face.v[k],face.v[(k+1)%3]};
      if(!ResolveTrace(edge,face,traces[k],reservation,reason))throw std::invalid_argument(reason);
      if(edge[0]>edge[1])traces[k]=ReverseTrace(traces[k],reservation);}
    CheckPolicyCoverage(face.facet,cover,policy,*geometry,reservation,reason);
    if(!geometry->ValidateCoverage(face.facet,binding,actual,cover,traces,reservation,reason))throw std::invalid_argument(reason);
  }
  const auto peak=transfer_memory::Add(live,PolicyBytes(policy),ResidentBytes());
  if(peak==SIZE_MAX||peak>ceiling)throw std::length_error("Boundary mobility policy copy exceeds storage admission.");
  reservation.peak_bytes=std::max(reservation.peak_bytes,peak);
  // Tests only (MobilityDecisionsAtCopy; Codex PREP1 pass 4, blocker 2): decision arrays still allocated here.
  if (decided && (decided->protect.capacity() || decided->units.capacity())) ++decisions_at_copy;
  auto migrated=std::make_shared<BoundaryParameterState>(*this);migrated->mobility=std::move(policy);return migrated;
}
bool BoundaryParameterState::ResolveCoverage(const SurfaceFace& face,FaceCoverage& out,AtlasBudget& budget,std::string& reason)const {
  try {
    const auto found=coverage.faces.find(FaceOrder(face.v));
    if(found!=coverage.faces.end()) {
      const auto key=found->first;unsigned rotation=0;while(key[rotation]!=face.v[0])++rotation;
      AtlasStorage copy(&budget,transfer_memory::Add(budget.caller_bytes,transfer_memory::Mul(FaceBytes(found->second),2),FaceBytes(out)),budget.maximum_bytes);
      out=RotateCoverage(found->second,rotation,budget);return true;
    }
    std::array<SurfaceBinding,3> binding;for(unsigned k=0;k<3;++k){const auto p=Find(face.v[k]);if(!p)throw std::invalid_argument("Coverage face lacks a forward binding.");binding[k]=p->binding;}
    return geometry->ResolveSingleChart(face.facet,binding,out,budget,reason);
  }catch(const std::exception& e){reason=e.what();return false;}
}
bool BoundaryParameterState::ResolveTrace(Edge edge,const SurfaceFace& face,EdgeTrace& out,AtlasBudget& budget,std::string& reason)const {
  try {
    std::sort(edge.begin(),edge.end());const auto found=coverage.traces.find(edge);
    if(found!=coverage.traces.end()){AtlasStorage copy(&budget,transfer_memory::Add(budget.caller_bytes,TraceBytes(found->second),TraceBytes(out)),budget.maximum_bytes);out=found->second;return true;}
    std::array<SurfaceBinding,3> binding;for(unsigned k=0;k<3;++k){const auto p=Find(face.v[k]);if(!p)throw std::invalid_argument("Trace face lacks a forward binding.");binding[k]=p->binding;}
    FaceCoverage single;std::array<EdgeTrace,3> traces;
    if(!geometry->ResolveSingleChart(face.facet,binding,single,budget,reason))return false;
    AtlasStorage cover_memory(&budget,transfer_memory::Add(budget.caller_bytes,FaceBytes(single)),budget.maximum_bytes);
    if(!geometry->CoverageTraces(single,traces,budget,reason))return false;
    size_t trace_bytes=TraceBytes(out);for(const auto& trace:traces)trace_bytes=transfer_memory::Add(trace_bytes,TraceBytes(trace));
    AtlasStorage trace_memory(&budget,transfer_memory::Add(budget.caller_bytes,transfer_memory::Mul(trace_bytes,2)),budget.maximum_bytes);
    for(unsigned k=0;k<3;++k){Edge candidate{face.v[k],face.v[(k+1)%3]},key=candidate;std::sort(key.begin(),key.end());
      if(key==edge){out=candidate[0]<candidate[1]?traces[k]:ReverseTrace(traces[k],budget);return true;}}
    throw std::invalid_argument("Trace is not incident to its physical face.");
  }catch(const std::exception& e){reason=e.what();return false;}
}
const SurfaceFace* BoundaryParameterState::IncidentFace(Edge edge)const {std::sort(edge.begin(),edge.end());const auto face=edge_incident.find(edge);return face==edge_incident.end()?nullptr:&face->second;}
std::array<const SurfaceFace*,2> BoundaryParameterState::IncidentFaces(Edge edge)const {
  std::sort(edge.begin(),edge.end());if(edge[0]==edge[1])throw std::invalid_argument("Degenerate boundary edge query.");
  std::array<const SurfaceFace*,2> result{{nullptr,nullptr}};size_t count=0;
  for(auto it=edge_faces.lower_bound({edge,Face{}});it!=edge_faces.end()&&it->first==edge;++it){
    if(count==result.size())throw std::logic_error("Boundary edge incidence index is nonmanifold.");result[count++]=&surface.at(it->second);}
  return result;
}
BoundaryParameterState::FacetFaceRange BoundaryParameterState::FacesOnOriginalFacet(Id facet)const {
  facet=EntityGeometry()?std::get<1>(Entity(facet)):geometry->Canonical(facet);geometry->Reference().Get(facet);return {facet_faces.lower_bound({facet,Face{0,0,0}}),
      facet_faces.upper_bound({facet,Face{UINT64_MAX,UINT64_MAX,UINT64_MAX}})};
}
const BoundaryPoint* BoundaryParameterState::Find(Id id)const {const auto p=records.find(id);return p==records.end()?nullptr:&p->second.point;}
bool BoundaryParameterState::FrozenSeamPoint(Id id) const {
  if (!MixedRoleClasses(mobility)) return false;
  const auto* point = Find(id);
  if (!point) return false;
  if (!SU2NativeGeometry::IsDirectSurfaceBinding(point->binding))
    return geometry->FrozenSeamPoint(point->binding, mobility);
  if (SU2NativeGeometry::IsAffinePlaneBinding(point->binding)) return false;
  // CAD-7C.5: A CAD dim<=1 vertex is a frozen seam point iff its incident surface faces span mixed role classes.
  if (point->binding.dimension > 1) return false;
  const auto range = FacesOnVertex(id);
  if (range.first == range.second) return false;
  const Id first_facet = surface.at(range.first->second).facet;
  for (auto it = range.first; it != range.second; ++it) {
    if (MixedSeamFaces(first_facet, surface.at(it->second).facet)) return true;
  }
  return false;
}
bool BoundaryParameterState::MixedSeamFaces(Id first, Id second) const {
  const auto a = geometry->Reference().Get(first).marker;
  const auto b = geometry->Reference().Get(second).marker;
  return a != b && RoleClass(mobility.roles.at(a)) != RoleClass(mobility.roles.at(b));
}

bool BoundaryParameterState::FrozenSeamEdge(Edge edge) const {
  if (!MixedRoleClasses(mobility)) return false;
  const auto faces = IncidentFaces(edge);
  return faces[0] && faces[1] && MixedSeamFaces(faces[0]->facet, faces[1]->facet);
}

std::optional<SU2NativeGeometry::SeamInterval> BoundaryParameterState::ResolveCADCurveInterval(
    const BoundaryPoint& bp0, const BoundaryPoint& bp1, Id facet0, Id facet1,
    Point* out_affine_p, Point* out_affine_n, bool* out_has_affine,
    std::vector<CADCurveChainEntry>* out_chain) const {
  if (out_has_affine) *out_has_affine = false;
  if (out_chain) out_chain->clear();
  if (!cad_attachment || !cad_attachment->model) return std::nullopt;
  const auto& model = *cad_attachment->model;

  Point plane_p{}, plane_n{};
  const bool aff0 = AffineFacetPlane(*geometry, facet0, plane_p, plane_n);
  Point plane_p1{}, plane_n1{};
  const bool aff1 = AffineFacetPlane(*geometry, facet1, plane_p1, plane_n1);
  if (aff0 && aff1) return std::nullopt;  // pure affine-affine edge (no CAD curve)
  const bool has_affine = aff0 || aff1;
  if (!aff0 && aff1) {
    plane_p = plane_p1;
    plane_n = plane_n1;
  }
  if (out_has_affine) *out_has_affine = has_affine;
  if (has_affine && out_affine_p) *out_affine_p = plane_p;
  if (has_affine && out_affine_n) *out_affine_n = plane_n;

  auto cad_face_of = [&](Id facet, bool is_aff) -> int {
    if (is_aff) return -1;
    const auto it = cad_attachment->facet_to_cad_face.find(facet);
    return (it != cad_attachment->facet_to_cad_face.end() && it->second >= 0) ? it->second : -1;
  };
  const int cf0 = cad_face_of(facet0, aff0);
  const int cf1 = cad_face_of(facet1, aff1);
  if (cf0 < 0 && cf1 < 0) return std::nullopt;
  if ((!aff0 && cf0 < 0) || (!aff1 && cf1 < 0)) return std::nullopt;

  const double edge_len =
      std::hypot(bp1.node.p.x - bp0.node.p.x, bp1.node.p.y - bp0.node.p.y, bp1.node.p.z - bp0.node.p.z);
  if (!(edge_len > 1e-12) || !std::isfinite(edge_len)) return std::nullopt;

  // Local geometric tolerance (never global diagonal!).
  const double base_tol = (geometry_tolerance > 0.0) ? geometry_tolerance : 0.05;
  const double local_tol = std::max(1e-4, std::min(base_tol, 0.1 * edge_len));
  const double plane_tol = std::max(1e-4, 1e-3 * edge_len);
  // Invariant plane tolerance for multi-segment B-Rep chain membership (independent of edge_len so parent & children
  // always construct the exact same canonical chain).
  const double chain_plane_tol = std::max(1e-4, 0.1 * base_tol);

  const bool c0 = SU2NativeGeometry::IsCADBinding(bp0.binding);
  const bool c1 = SU2NativeGeometry::IsCADBinding(bp1.binding);

  if (has_affine && !cad_attachment->ref_vertex_associations.empty()) {
    const Id wall = aff0 ? facet1 : facet0;
    const auto joined = JoinedContour(*geometry, *cad_attachment, wall, aff0 ? cf1 : cf0, geometry_tolerance);
    if (joined) {
      const auto& planes = geometry->Reference().Affine();
      const auto& plane = planes.at(joined->plane);
      const auto& target = planes.at(aff0 ? facet0 : facet1);
      if (plane.identity != target.identity || plane.version != target.version) return std::nullopt;
      const auto position = [&](const BoundaryPoint& bp) -> std::optional<double> {
        if (SU2NativeGeometry::IsCADBinding(bp.binding)) return joined->Position(bp.binding);
        if (SU2NativeGeometry::IsDirectSurfaceBinding(bp.binding)) return std::nullopt;
        if (bp.binding.dimension == 0) {
          if (bp.binding.feature == joined->endpoints[0]) return 0.;
          if (bp.binding.feature == joined->endpoints[1]) return 2.;
          return std::nullopt;
        }
        double best = std::numeric_limits<double>::infinity();
        std::optional<double> result;
        for (const auto& seg : joined->segments) {
          Point q{};
          double t = 0, distance = 0;
          if (!model.ProjectOnSpecificEdgeParam(bp.node.p, seg.edge_id, q, t, distance) ||
              !(distance <= local_tol && distance < best && t >= seg.t_lo && t <= seg.t_hi)) continue;
          best = distance;
          result = joined->Position({Id(seg.edge_id), SU2NativeGeometry::kCADBindingVersion, 1, t, 0.});
        }
        return result;
      };
      const auto a = position(bp0), b = position(bp1);
      if (!a || !b || !(std::abs(*a - *b) > 1e-12)) return std::nullopt;
      if (out_chain) out_chain->assign(joined->segments.begin(), joined->segments.end());
      return SU2NativeGeometry::SeamInterval{joined->key, *a, *b, true};
    }
  }

  // CAD-7C / CAD-8B: Multi-segment B-Rep curve chain support for (cf, affine plane P) or (cf0, cf1),
  // using the immutable per-CADModel3D memoized topology cache (strictly mesh-independent).
  if (has_affine || (cf0 >= 0 && cf1 >= 0 && cf0 != cf1)) {
    const auto chains = model.CurveChains(cf0, cf1, has_affine, plane_p, plane_n, chain_plane_tol);
    for (const auto& chain : chains) {
      auto locate_on_chain = [&](const BoundaryPoint& bp) -> std::optional<double> {
        // Projecting an atlas vertex onto the curve can move it across a trim it already represents.
        int vertex = -1;
        if (bp.binding.dimension == 0) {
          if (SU2NativeGeometry::IsCADBinding(bp.binding)) {
            vertex = int(bp.binding.feature);
          } else {
            const auto& original = cad_attachment->ref_vertex_associations;
            const auto it = original.find(bp.binding.feature);
            if (it != original.end() && it->second.Valid() && it->second.in_trim && it->second.dim == 0 &&
                it->second.distance <= local_tol)
              vertex = it->second.entity_id;
          }
        }
        if (vertex >= 0) {
          for (size_t k = 0; k < chain.size(); ++k) {
            const auto ends = model.EdgeVertices(chain[k].edge_id);
            if ((chain[k].dir > 0 ? ends.first : ends.second) == vertex) return double(k);
            if ((chain[k].dir > 0 ? ends.second : ends.first) == vertex) return double(k + 1);
          }
          return std::nullopt;
        }
        if (SU2NativeGeometry::IsCADBinding(bp.binding) && bp.binding.dimension == 1) {
          const int eid = int(bp.binding.feature);
          for (size_t k = 0; k < chain.size(); ++k) {
            if (chain[k].edge_id == eid) {
              const double span = chain[k].t_hi - chain[k].t_lo;
              const double frac = (chain[k].dir > 0) ? (bp.binding.u - chain[k].t_lo) / span
                                                     : (chain[k].t_hi - bp.binding.u) / span;
              return double(k) + std::clamp(frac, 0.0, 1.0);
            }
          }
          return std::nullopt;
        }
        double best_ed = std::numeric_limits<double>::infinity();
        double best_s = 0.0;
        for (size_t k = 0; k < chain.size(); ++k) {
          Point ep{};
          double et = 0.0, ed = 1e30;
          if (!model.ProjectOnSpecificEdgeParam(bp.node.p, chain[k].edge_id, ep, et, ed)) continue;
          if (ed < best_ed) {
            best_ed = ed;
            const double span = chain[k].t_hi - chain[k].t_lo;
            const double frac = (chain[k].dir > 0) ? (et - chain[k].t_lo) / span : (chain[k].t_hi - et) / span;
            best_s = double(k) + std::clamp(frac, 0.0, 1.0);
          }
        }
        if (best_ed <= local_tol) return best_s;
        return std::nullopt;
      };

      const auto s0 = locate_on_chain(bp0);
      const auto s1 = locate_on_chain(bp1);
      if (s0 && s1 && std::abs(*s1 - *s0) > 1e-12) {
        if (out_chain) *out_chain = chain;
        return SU2NativeGeometry::SeamInterval{Id(chain[0].edge_id), *s0, *s1, /*is_cad=*/true};
      }
    }
  }

  // Gather candidate B-Rep edge IDs across all 6 endpoint combinations (mapped/CAD dim=0/dim=1).
  std::vector<int> cands;
  if (c0 && bp0.binding.dimension == 1 && c1 && bp1.binding.dimension == 1) {
    if (bp0.binding.feature != bp1.binding.feature) return std::nullopt;
    cands.push_back(int(bp0.binding.feature));
  } else if (c0 && bp0.binding.dimension == 1) {
    cands.push_back(int(bp0.binding.feature));
  } else if (c1 && bp1.binding.dimension == 1) {
    cands.push_back(int(bp1.binding.feature));
  } else if (c0 && bp0.binding.dimension == 0 && c1 && bp1.binding.dimension == 0) {
    const auto e0s = model.VertexIncidentEdges(int(bp0.binding.feature));
    const auto e1s = model.VertexIncidentEdges(int(bp1.binding.feature));
    for (int e0 : e0s) {
      if (std::find(e1s.begin(), e1s.end(), e0) != e1s.end()) cands.push_back(e0);
    }
  } else if (c0 && bp0.binding.dimension == 0) {
    cands = model.VertexIncidentEdges(int(bp0.binding.feature));
  } else if (c1 && bp1.binding.dimension == 0) {
    cands = model.VertexIncidentEdges(int(bp1.binding.feature));
  } else {
    // Both endpoints mapped (first split of a curve!): collect edges incident to cf0 (and cf1 if present).
    if (cf0 >= 0 && cf1 >= 0 && cf0 != cf1) {
      const auto e0s = model.FaceIncidentEdges(cf0);
      const auto e1s = model.FaceIncidentEdges(cf1);
      for (int e0 : e0s) {
        if (std::find(e1s.begin(), e1s.end(), e0) != e1s.end()) cands.push_back(e0);
      }
    } else {
      cands = model.FaceIncidentEdges(cf0 >= 0 ? cf0 : cf1);
    }
  }
  if (cands.empty()) return std::nullopt;
  std::sort(cands.begin(), cands.end());
  cands.erase(std::unique(cands.begin(), cands.end()), cands.end());

  const Point mid_p{0.5 * (bp0.node.p.x + bp1.node.p.x), 0.5 * (bp0.node.p.y + bp1.node.p.y),
                    0.5 * (bp0.node.p.z + bp1.node.p.z)};

  int best_eid = -1;
  double best_t0 = 0.0, best_t1 = 0.0;
  double best_score = std::numeric_limits<double>::infinity();
  double second_score = std::numeric_limits<double>::infinity();

  for (int eid : cands) {
    // 1. Exact B-Rep face incidence (no loose FacesSmoothAdjacent bypass).
    const auto [ef0, ef1] = model.EdgeFaces(eid);
    if (cf0 >= 0 && ef0 != cf0 && ef1 != cf0) continue;
    if (cf1 >= 0 && ef0 != cf1 && ef1 != cf1) continue;

    // 2. Endpoint parameters and strict local curve distance.
    double t0 = 0.0, t1 = 0.0;
    if (c0 && bp0.binding.dimension == 1 && int(bp0.binding.feature) == eid) {
      t0 = bp0.binding.u;
    } else {
      Point ep{};
      double ed = 1e30;
      if (!model.ProjectOnSpecificEdgeParam(bp0.node.p, eid, ep, t0, ed) || ed > local_tol) continue;
    }
    if (c1 && bp1.binding.dimension == 1 && int(bp1.binding.feature) == eid) {
      t1 = bp1.binding.u;
    } else {
      Point ep{};
      double ed = 1e30;
      if (!model.ProjectOnSpecificEdgeParam(bp1.node.p, eid, ep, t1, ed) || ed > local_tol) continue;
    }

    // 3. Periodic curve unwrapping & non-degenerate oriented interval check.
    bool periodic = false;
    double period = 0.0;
    if (model.EdgePeriodicity(eid, periodic, period) && periodic && period > 0.0) {
      t1 += std::round((t0 - t1) / period) * period;
    }
    if (!std::isfinite(t0) || !std::isfinite(t1) || std::abs(t1 - t0) <= 1e-12) continue;

    // 4. Midpoint evaluation & affine-plane membership check (C = S \cap P).
    Point p0_ev{}, p1_ev{}, pm_ev{}, tan{};
    if (!model.EvaluateEdge(eid, t0, p0_ev, tan) || !model.EvaluateEdge(eid, t1, p1_ev, tan) ||
        !model.EvaluateEdge(eid, 0.5 * (t0 + t1), pm_ev, tan))
      continue;
    if (has_affine) {
      if (std::abs(PlaneSignedDist(p0_ev, plane_p, plane_n)) > plane_tol ||
          std::abs(PlaneSignedDist(p1_ev, plane_p, plane_n)) > plane_tol ||
          std::abs(PlaneSignedDist(pm_ev, plane_p, plane_n)) > plane_tol)
        continue;
    }

    // 5. Multi-curve disambiguation by distance from parent edge midpoint to curve midpoint.
    const double score = std::hypot(pm_ev.x - mid_p.x, pm_ev.y - mid_p.y, pm_ev.z - mid_p.z);
    if (score < best_score) {
      second_score = best_score;
      best_score = score;
      best_eid = eid;
      best_t0 = t0;
      best_t1 = t1;
    } else if (score < second_score) {
      second_score = score;
    }
  }
  if (best_eid < 0) return std::nullopt;
  // Reject genuinely ambiguous duplicate curves equidistant from the edge midpoint.
  if (std::isfinite(second_score) && std::abs(second_score - best_score) <= 1e-6 * std::max(1.0, edge_len))
    return std::nullopt;
  return SU2NativeGeometry::SeamInterval{Id(best_eid), best_t0, best_t1, /*is_cad=*/true};
}

namespace {
bool SameSeamPosition(Point a, Point b) {
  return EqualDouble(a.x, b.x) && EqualDouble(a.y, b.y) && EqualDouble(a.z, b.z);
}

using SeamIncidence = std::array<const SurfaceFace*, 2>;
struct SeamSegment {
  Edge ends;
  SeamInterval interval;
  std::array<State::EntityKey, 2> sides;
};

Edge SeamEdge(Id a, Id b) { return {std::min(a, b), std::max(a, b)}; }

void AddSeamSide(SeamIncidence& faces, const SurfaceFace& face) {
  if (!faces[0]) faces[0] = &face;
  else if (!faces[1]) faces[1] = &face;
  else RejectFrozenSeam();
}

template <class Lookup>
void AddSeamSegment(const State& state, Edge edge, const SeamIncidence& faces, const Lookup& point,
                    std::vector<SeamSegment>& segments) {
  if (!faces[0] || !faces[1] || !state.MixedSeamFaces(faces[0]->facet, faces[1]->facet)) return;
  const auto& bp0 = point(edge[0]);
  const auto& bp1 = point(edge[1]);
  // CAD-7C.5: Use the canonical CAD B-Rep curve interval whenever active & resolvable (even on mapped-mapped
  // first splits), so before/after intervals share the exact same domain and edge ID across all split generations.
  std::optional<SeamInterval> interval;
  if (state.CADAttachment() && state.CADAttachment()->model) {
    interval = state.ResolveCADCurveInterval(bp0, bp1, faces[0]->facet, faces[1]->facet);
  }
  if (!interval && !SU2NativeGeometry::IsDirectSurfaceBinding(bp0.binding) &&
      !SU2NativeGeometry::IsDirectSurfaceBinding(bp1.binding)) {
    interval = state.Geometry().FrozenSeamInterval(bp0.binding, bp1.binding, state.Mobility());
  }
  if (!interval) RejectFrozenSeam();
  if (interval->first > interval->last) {
    std::swap(interval->first, interval->last);
    std::swap(edge[0], edge[1]);
  }

  // Side 0 follows increasing reference parameter. Side 1 runs against it.
  std::array<bool, 2> found{};
  SeamSegment segment{edge, *interval, {}};
  for (const auto* face : faces) {
    bool along = false, against = false;
    for (unsigned k = 0; k < 3; ++k) {
      const auto a = face->v[k], b = face->v[(k + 1) % 3];
      along |= a == edge[0] && b == edge[1];
      against |= a == edge[1] && b == edge[0];
    }
    if (along == against || found[against]) RejectFrozenSeam();
    found[against] = true;
    segment.sides[against] = state.Entity(face->facet);
  }
  segments.push_back(segment);
}

void VerifySeamSubdivision(std::vector<SeamSegment>& before, std::vector<SeamSegment>& after,
                           std::vector<Id>& inserted) {
  const auto order = [](const SeamSegment& a, const SeamSegment& b) {
    return std::tie(a.interval.is_cad, a.interval.edge, a.interval.first, a.interval.last, a.ends) <
           std::tie(b.interval.is_cad, b.interval.edge, b.interval.first, b.interval.last, b.ends);
  };
  std::sort(before.begin(), before.end(), order);
  std::sort(after.begin(), after.end(), order);
  std::vector<Id> consumed;
  size_t next = 0;
  for (const auto& parent : before) {
    Id node = parent.ends[0];
    double parameter = parent.interval.first;
    do {
      if (next == after.size()) RejectFrozenSeam();
      const auto& child = after[next++];
      if (child.interval.is_cad != parent.interval.is_cad || child.interval.edge != parent.interval.edge ||
          child.interval.first != parameter || child.ends[0] != node || child.interval.last > parent.interval.last ||
          child.sides != parent.sides)
        RejectFrozenSeam();
      parameter = child.interval.last;
      node = child.ends[1];
      if (parameter < parent.interval.last) consumed.push_back(node);
    } while (parameter < parent.interval.last);
    if (node != parent.ends[1]) RejectFrozenSeam();
  }
  std::sort(inserted.begin(), inserted.end());
  std::sort(consumed.begin(), consumed.end());
  if (next != after.size() || consumed != inserted) RejectFrozenSeam();
}

void CheckNewSeamPoint(const State& state, const BoundaryPoint& point) {
  if (SU2NativeGeometry::IsCADBinding(point.binding)) {
    const auto& cad_att = state.CADAttachment();
    const auto& b = point.binding;
    if (!cad_att || !cad_att->model || b.feature > std::numeric_limits<int>::max()) RejectFrozenSeam();
    Point eval{}, tan{};
    // A trim change can only subdivide the oriented seam at its common B-Rep vertex.
    if (b.dimension == 0) {
      if (b.u != 0. || b.v != 0. || !cad_att->model->EvaluateVertex(int(b.feature), eval)) RejectFrozenSeam();
    } else if (b.dimension != 1 || !cad_att->model->EvaluateEdge(int(b.feature), b.u, eval, tan)) {
      RejectFrozenSeam();
    }
    if (!SameSeamPosition(eval, point.node.p)) RejectFrozenSeam();
    return;
  }
  if (point.binding.dimension != 1 || !SameSeamPosition(state.Geometry().Realize(point.binding), point.node.p))
    RejectFrozenSeam();
}
}  // namespace

void BoundaryParameterState::CheckFrozenSeamPoint(Node staged) const {
  if (FrozenSeamPoint(staged.id) && !SameSeamPosition(Find(staged.id)->node.p, staged.p)) RejectFrozenSeam();
}

void BoundaryParameterState::CheckNewSeamCoordinates(Node staged, const Publication& prepared) const {
  const auto found = prepared.added.find(staged.id);
  if (found == prepared.added.end()) return;
  const auto& point = found->second.point;
  const bool is_mapped_seam =
      !SU2NativeGeometry::IsDirectSurfaceBinding(point.binding) && geometry->FrozenSeamPoint(point.binding, mobility);
  const bool is_cad_seam = SU2NativeGeometry::IsCADBinding(point.binding) && point.binding.dimension <= 1;
  if ((is_mapped_seam || is_cad_seam) && !SameSeamPosition(point.node.p, staged.p)) RejectFrozenSeam();
}

void BoundaryParameterState::CheckFrozenSeam(const BoundaryPoints& points, const std::vector<SurfaceFace>& faces,
                                              const BoundaryPoints* split_overlay) const {
  if (!MixedRoleClasses(mobility)) return;
  const auto check_points = [&](const auto& initial, const auto& get) {
    for (const auto& row : initial) {
      const auto& old = get(row.second);
      const bool frozen = !SU2NativeGeometry::IsDirectSurfaceBinding(old.binding)
                              ? geometry->FrozenSeamPoint(old.binding, mobility)
                              : FrozenSeamPoint(row.first);
      if (!frozen) continue;
      const auto point = points.find(row.first);
      if (point == points.end() || !Equal(old, point->second)) RejectFrozenSeam();
    }
  };
  check_points(records, [](const Entry& row) -> const BoundaryPoint& { return row.point; });
  if (split_overlay)
    check_points(*split_overlay, [](const BoundaryPoint& point) -> const BoundaryPoint& { return point; });

  std::map<Edge, SeamIncidence> incidence;
  for (const auto& face : faces)
    for (unsigned k = 0; k < 3; ++k)
      AddSeamSide(incidence[SeamEdge(face.v[k], face.v[(k + 1) % 3])], face);
  std::vector<SeamSegment> before, after;
  for (const auto& row : edge_counts)
    AddSeamSegment(*this, row.first, IncidentFaces(row.first),
                   [&](Id id) -> const BoundaryPoint& { return records.at(id).point; }, before);
  std::set<Id> after_seam_nodes;
  for (const auto& row : incidence) {
    const size_t prev_sz = after.size();
    AddSeamSegment(*this, row.first, row.second, [&](Id id) -> const BoundaryPoint& { return points.at(id); }, after);
    if (after.size() > prev_sz) {
      after_seam_nodes.insert(after.back().ends[0]);
      after_seam_nodes.insert(after.back().ends[1]);
    }
  }
  std::vector<Id> inserted;
  for (const auto& row : points) {
    if (records.count(row.first)) continue;
    const bool is_seam = !SU2NativeGeometry::IsDirectSurfaceBinding(row.second.binding)
                             ? geometry->FrozenSeamPoint(row.second.binding, mobility)
                             : (SU2NativeGeometry::IsCADBinding(row.second.binding) &&
                                row.second.binding.dimension <= 1 && after_seam_nodes.count(row.first) > 0);
    if (is_seam) {
      if (row.first != row.second.node.id) RejectFrozenSeam();
      CheckNewSeamPoint(*this, row.second);
      inserted.push_back(row.first);
    }
  }
  VerifySeamSubdivision(before, after, inserted);
}

void BoundaryParameterState::CheckSeamSplit(Edge edge, const std::array<SurfaceFace, 2>& parents,
                                           const std::array<SurfaceFace, 4>& children,
                                           const BoundaryPoints& points, Id inserted) const {
  const auto lookup = [&](Id id) -> const BoundaryPoint& { return points.at(id); };
  CheckNewSeamPoint(*this, lookup(inserted));
  std::vector<SeamSegment> before, after;
  AddSeamSegment(*this, edge, {&parents[0], &parents[1]}, lookup, before);
  for (Id end : edge) {
    SeamIncidence sides{};
    for (const auto& face : children)
      if (std::find(face.v.begin(), face.v.end(), end) != face.v.end()) AddSeamSide(sides, face);
    AddSeamSegment(*this, SeamEdge(end, inserted), sides, lookup, after);
  }
  std::vector<Id> new_point{inserted};
  VerifySeamSubdivision(before, after, new_point);
}

std::pair<size_t, size_t> BoundaryParameterState::FrozenSeamCounts() const {
  std::pair<size_t, size_t> counts{};
  if (!MixedRoleClasses(mobility)) return counts;
  for (const auto& row : records) if (FrozenSeamPoint(row.first)) ++counts.first;
  for (const auto& row : edge_counts) if (FrozenSeamEdge(row.first)) ++counts.second;
  return counts;
}
const BoundaryPoint* BoundaryParameterState::Find(Point point)const {
  for(auto x:PointKey(point))if(!std::isfinite(x))throw std::invalid_argument("Nonfinite boundary parameter lookup.");
  const auto p=coordinates.find(PointKey(point));return p==coordinates.end()?nullptr:Find(p->second);
}
BoundaryParameterState::FacetFaceRange BoundaryParameterState::FacesOnVertex(Id vertex)const {
  return {vertex_faces.lower_bound({vertex,Face{0,0,0}}),vertex_faces.upper_bound({vertex,Face{UINT64_MAX,UINT64_MAX,UINT64_MAX}})};
}
size_t BoundaryParameterState::Publication::ResidentBytes()const {
  return transfer_memory::Add(MapBytes(added),MapBytes(coordinates),MapBytes(supports),
      MapBytes(removed),MapBytes(final_counts),MapBytes(surface_added),MapBytes(surface_removed),
      BoundaryCoverageBytes(coverage_added),MapBytes(coverage_removed),MapBytes(traces_removed),
      MapBytes(edge_counts),MapBytes(edge_incident),MapBytes(edge_faces_added),MapBytes(edge_faces_removed),
      MapBytes(facet_faces_added),MapBytes(facet_faces_removed),MapBytes(vertex_faces_added),MapBytes(vertex_faces_removed));
}
size_t BoundaryParameterState::ResidentBytes()const {
  static_assert(alignof(BoundaryParameterState) == alignof(std::shared_ptr<const SU2NativeCAD::CADReferenceAttachment>),
                "BoundaryParameterState layout changed; recheck legacy byte charge.");
  const size_t base_size = cad_attachment ? sizeof(*this) : (sizeof(*this) - sizeof(cad_attachment));
  return transfer_memory::Add(base_size,MapBytes(records),MapBytes(coordinates),MapBytes(supports),MapBytes(surface),MapBytes(edge_counts),MapBytes(edge_incident),MapBytes(edge_faces),MapBytes(facet_faces),MapBytes(vertex_faces),BoundaryCoverageBytes(coverage),PolicyBytes(mobility),MapBytes(geometry_certificates));
}
size_t BoundaryParameterState::SnapshotBytes()const {SU2NativeBoundary2D::RecordStream measure;WriteSnapshot(measure,*this);return measure.Size();}
std::vector<char> BoundaryParameterState::Snapshot()const {
  std::vector<char> bytes;bytes.reserve(SnapshotBytes());SU2NativeBoundary2D::RecordStream out(bytes);WriteSnapshot(out,*this);return bytes;
}
size_t BoundaryParameterState::PayloadBytes()const {
  SU2NativeBoundary2D::RecordStream measure;WritePayload(measure,*this);return measure.Size();
}
std::vector<char> BoundaryParameterState::Payload()const {
  std::vector<char> bytes;bytes.reserve(PayloadBytes());SU2NativeBoundary2D::RecordStream out(bytes);WritePayload(out,*this);return bytes;
}
std::shared_ptr<BoundaryParameterState> BoundaryParameterState::FromPayload(
    std::shared_ptr<const SU2NativeGeometry::MappedFacetReference> authority,const std::vector<char>& bytes,
    size_t ceiling,size_t caller,
    std::shared_ptr<const SU2NativeCAD::CADReferenceAttachment> cad_att) {
  using transfer_memory::Add;using transfer_memory::Mul;
  SU2NativeBoundary2D::RecordStream input(bytes);uint64_t version=0,epoch=0,np=0,nf=0,policy=0,atlas_bytes=0,schema=0;input(version);
  const bool atlas=version==AtlasSchema;
  if(atlas){input(schema,version);if(schema!=8&&schema!=9)throw std::invalid_argument("Unsupported boundary parameter payload schema.");}
  input(epoch,np,nf,policy);if(atlas)input(atlas_bytes);double tolerance=0;if(schema==9){input(tolerance);if(!std::isfinite(tolerance)||tolerance<std::numeric_limits<double>::min())throw std::invalid_argument("Invalid entity geometry tolerance in payload.");}
  if(!authority || version!=authority->Version() || policy!=authority->ReferenceComponents() || !epoch || !np || !nf ||
      Add(schema==9?72:atlas?64:40,Mul(np,72),Mul(nf,32),atlas_bytes)!=bytes.size())throw std::invalid_argument("Invalid boundary parameter payload/version/counts.");
  const size_t cad_bytes = cad_att ? Add(sizeof(*cad_att), MapBytes(cad_att->facet_to_cad_face),
      MapBytes(cad_att->ref_vertex_associations), MapBytes(cad_att->planar_markers), MapBytes(cad_att->excluded_markers),
      Mul(np, sizeof(decltype(cad_att->vertex_associations)::value_type) + 4 * sizeof(void*))) : 0;
  const size_t live=Add(caller,transfer_memory::Bytes(bytes),Mul(np,256),Mul(nf,sizeof(SurfaceFace)),cad_bytes);
  const size_t bound=Add(live,authority->ResidentBytes(),Mul(np,2048),Mul(nf,8192),Mul(atlas_bytes,32));
  if(bound==SIZE_MAX || bound>ceiling)throw std::length_error("Boundary parameter payload exceeds storage admission.");
  BoundaryPoints points;std::vector<SurfaceFace> faces;faces.reserve(nf);
  for(uint64_t i=0;i<np;++i){BoundaryPoint point;input(point);
    if(!points.emplace(point.node.id,point).second)throw std::invalid_argument("Duplicate boundary parameter payload identity.");}
  for(uint64_t i=0;i<nf;++i){SurfaceFace face;input(face);faces.push_back(face);}
  BoundaryCoverage descriptors;MobilityPolicy mobility;
  if(atlas){std::vector<char> encoded;encoded.reserve(atlas_bytes);SU2NativeBoundary2D::RecordStream write(encoded);
    for(uint64_t i=0;i<atlas_bytes/8;++i){uint64_t word;input(word);write(word);}DecodeBoundaryAtlas(encoded,descriptors,mobility,ceiling,live);}
  if(!input.End())throw std::invalid_argument("Trailing boundary parameter payload bytes.");
  auto reservation=BoundaryAtlasBudget(atlas?atlas_bytes:0,ceiling,bound);
  if (cad_att) {
    // Both the BL-free base and returning workers can have a different numbering from the caller.
    auto index = std::make_shared<SU2NativeCAD::CADReferenceAttachment>();
    index->model = cad_att->model;
    index->patch_pairs = cad_att->patch_pairs;
    index->facet_to_cad_face = cad_att->facet_to_cad_face;
    index->ref_vertex_associations = cad_att->ref_vertex_associations;
    index->planar_markers = cad_att->planar_markers;
    index->excluded_markers = cad_att->excluded_markers;
    for (const auto& row : points) index->IndexVertex(row.first, row.second.binding);
    cad_att = std::move(index);
  }
  return std::make_shared<BoundaryParameterState>(std::move(authority),points,faces,epoch,ceiling,live,descriptors,mobility,&reservation,tolerance,nullptr,std::move(cad_att));
}
std::shared_ptr<BoundaryParameterState> BoundaryParameterState::Rebind(const std::map<Id,Id>& numbering,
    size_t ceiling,size_t caller)const {
  using transfer_memory::Add;using transfer_memory::Mul;
  if(numbering.size()!=records.size() || revision==UINT64_MAX)throw std::invalid_argument("Incomplete boundary numbering or exhausted revision.");
  const size_t live=Add(caller,Mul(numbering.size(),256),Mul(surface.size(),sizeof(SurfaceFace)),Mul(BoundaryCoverageBytes(coverage),4));
  const size_t bound=Add(live,geometry->ResidentBytes(),Mul(records.size(),2048),Mul(surface.size(),8192),Mul(BoundaryAtlasBytes({},mobility),4));
  if(bound==SIZE_MAX || bound>ceiling)throw std::length_error("Boundary parameter renumbering exceeds storage admission.");
  BoundaryPoints points;std::vector<SurfaceFace> faces;faces.reserve(surface.size());
  for(const auto& row:records){auto p=row.second.point;p.node.id=numbering.at(row.first);
    if(!points.emplace(p.node.id,p).second)throw std::invalid_argument("Boundary reader numbering is not one-to-one.");}
  for(const auto& row:surface){auto face=row.second;for(auto& id:face.v)id=numbering.at(id);faces.push_back(face);}
  BoundaryCoverage rebound;auto budget=BoundaryAtlasBudget(AtlasActive(*this)?BoundaryAtlasBytes(coverage,mobility):0,ceiling,bound);
  for(const auto& row:coverage.traces){Edge key{numbering.at(row.first[0]),numbering.at(row.first[1])};auto trace=row.second;
    if(key[0]>key[1]){std::swap(key[0],key[1]);trace=ReverseTrace(trace,budget);}rebound.traces.emplace(key,std::move(trace));}
  for(const auto& row:coverage.faces){Face key=row.first;for(auto& id:key)id=numbering.at(id);
    const auto rotation=std::min_element(key.begin(),key.end())-key.begin();auto cover=RotateCoverage(row.second,unsigned(rotation),budget);
    rebound.faces.emplace(FaceOrder(key),std::move(cover));}
  std::shared_ptr<const SU2NativeCAD::CADReferenceAttachment> rebound_cad;
  if (cad_attachment) {
    auto next_cad = std::make_shared<SU2NativeCAD::CADReferenceAttachment>(*cad_attachment);
    next_cad->vertex_associations.clear();
    for (const auto& kv : cad_attachment->vertex_associations) {
      const auto nit = numbering.find(kv.first);
      if (nit != numbering.end()) next_cad->vertex_associations.emplace(nit->second, kv.second);
    }
    rebound_cad = std::move(next_cad);
  }
  return std::make_shared<BoundaryParameterState>(geometry,points,faces,revision+1,ceiling,live,rebound,mobility,&budget,geometry_tolerance,nullptr,std::move(rebound_cad));
}
std::vector<BoundaryParameterEdit> BoundaryParameterState::Changes(const Patch& old,const Patch& fresh,uint64_t epoch) {
  std::set<Id> before,after;BoundaryIds(old,before);BoundaryIds(fresh,after);std::vector<BoundaryParameterEdit> changes;
  auto check=[&](const Patch& patch,const std::set<Id>& ids) {
    if(patch.parameters.size()!=ids.size())throw std::invalid_argument("Private patch has incomplete/extra boundary parameters.");
    std::map<Id,Point> coordinates;for(const auto& cell:patch.cells)for(auto n:cell.v)coordinates.emplace(n.id,n.p);
    for(Id id:ids) {
      const auto& p=patch.parameters.at(id);if(p.node.id!=id || PointKey(p.node.p)!=PointKey(coordinates.at(id)))
        throw std::invalid_argument("Private boundary parameters differ from actual mesh coordinates.");
    }
  };
  check(old,before);check(fresh,after);
  for(Id id:before)if(!after.count(id))changes.push_back({old.parameters.at(id),epoch,false});
  for(Id id:after) {
    if(before.count(id)) {if(!Equal(old.parameters.at(id),fresh.parameters.at(id)))
      throw std::invalid_argument("Boundary coordinate/parameter movement requires a new point identity.");}
    else changes.push_back({fresh.parameters.at(id),epoch,true});
  }
  return changes;
}
BoundaryParameterState::Publication BoundaryParameterState::Prepare(const std::vector<BoundaryParameterEdit>& edits,
    const std::vector<BoundaryFaceChange>& faces,std::string& reason,size_t ceiling,size_t caller,const BoundaryCoverage& delta,AtlasBudget* reservation)const {
  Publication staged;staged.before=staged.after=revision;staged.prepared_for=this;
  try {
    size_t inherited_bytes=0,old_pieces=0,new_pieces=0;
    for(const auto& row:delta.faces)new_pieces=transfer_memory::Add(new_pieces,row.second.pieces.size());
    for(const auto& face:faces)if(!face.insert){const auto cover=coverage.faces.find(FaceOrder(face.nodes));if(cover!=coverage.faces.end()){inherited_bytes=transfer_memory::Add(inherited_bytes,FaceBytes(cover->second));old_pieces=transfer_memory::Add(old_pieces,cover->second.pieces.size());}
      for(unsigned k=0;k<3;++k){Edge edge{face.nodes[k],face.nodes[(k+1)%3]};std::sort(edge.begin(),edge.end());const auto trace=coverage.traces.find(edge);if(trace!=coverage.traces.end())inherited_bytes=transfer_memory::Add(inherited_bytes,TraceBytes(trace->second));}}
    for(const auto& row:delta.faces){const auto cover=coverage.faces.find(row.first);if(cover!=coverage.faces.end()){inherited_bytes=transfer_memory::Add(inherited_bytes,FaceBytes(cover->second));old_pieces=transfer_memory::Add(old_pieces,cover->second.pieces.size());}
      for(unsigned k=0;k<3;++k){Edge edge{row.first[k],row.first[(k+1)%3]};std::sort(edge.begin(),edge.end());const auto trace=coverage.traces.find(edge);if(trace!=coverage.traces.end())inherited_bytes=transfer_memory::Add(inherited_bytes,TraceBytes(trace->second));}}
    const auto affected=transfer_memory::Add(faces.size(),delta.faces.size());
    const auto index_bytes=transfer_memory::Add(transfer_memory::Mul(affected,sizeof(Face)+4*sizeof(void*)),
        transfer_memory::Mul(transfer_memory::Mul(6,affected),sizeof(std::pair<Edge,Face>)+4*sizeof(void*)),
        transfer_memory::Mul(transfer_memory::Add(transfer_memory::Mul(6,affected),transfer_memory::Mul(2,transfer_memory::Add(affected,old_pieces,new_pieces))),sizeof(std::pair<Id,Face>)+4*sizeof(void*)));
    size_t new_retained_features=0;
    if(EntityGeometry())for(const auto& row:delta.traces)
      new_retained_features+=edge_counts.count(row.first)&&!coverage.traces.count(row.first);
    const bool mixed_classes = MixedRoleClasses(mobility);
    const auto seam_bytes = mixed_classes ? transfer_memory::Add(
        transfer_memory::Mul(transfer_memory::Mul(3, faces.size()),
            sizeof(std::pair<const Edge, SeamIncidence>) + 4 * sizeof(void*) + 4 * sizeof(SeamSegment)),
        transfer_memory::Mul(edits.size(), 4 * sizeof(Id))) : 0;
    const size_t bound=transfer_memory::Add(caller,ResidentBytes(),transfer_memory::Mul(inherited_bytes,4),transfer_memory::Mul(edits.size(),2048),transfer_memory::Mul(faces.size(),8192),transfer_memory::Mul(BoundaryCoverageBytes(delta),8),index_bytes,
        transfer_memory::Mul(new_retained_features,1024),seam_bytes);
    if(bound==SIZE_MAX || bound>ceiling)throw std::length_error("Boundary parameter publication exceeds storage admission.");
    AtlasStorage reservation_storage(reservation,bound,ceiling);
    if(edits.empty() && faces.empty() && delta.faces.empty() && delta.traces.empty()){staged.valid=true;reason.clear();return staged;}
    if(revision==UINT64_MAX)throw std::length_error("Boundary parameter revision range exhausted.");staged.after=revision+1;
    std::set<Id> changed;
    for(const auto& edit:edits) {
      const auto& p=edit.point;const auto old=records.find(p.node.id);
      if(edit.revision!=revision || !changed.insert(p.node.id).second)throw std::invalid_argument("Stale/duplicate boundary parameter edit.");
      if (mixed_classes && old != records.end() && FrozenSeamPoint(old->first))
        RejectFrozenSeam();
      if (mixed_classes && edit.insert && !SU2NativeGeometry::IsDirectSurfaceBinding(p.binding) &&
          geometry->FrozenSeamPoint(p.binding, mobility))
        CheckNewSeamPoint(*this, p);
      if(edit.insert) {
        if(old!=records.end() || !BindingAdmissible(geometry,cad_attachment,p.binding,p.node.p))throw std::invalid_argument("Boundary parameter insertion conflicts with its identity/geometry.");
        if(!staged.added.emplace(p.node.id,Entry{p,0}).second)throw std::invalid_argument("Duplicate boundary parameter insertion.");
      }else {
        if(old==records.end() || !Equal(p,old->second.point))throw std::invalid_argument("Boundary parameter erasure differs from accepted state.");
        staged.removed.insert(p.node.id);
      }
    }
    for(const auto& row:staged.added) {
      const auto& p=row.second.point;const auto coord=PointKey(p.node.p);const auto support=BindingKey(p);
      const auto c=coordinates.find(coord);const auto s=supports.find(support);
      if((c!=coordinates.end()&&!staged.removed.count(c->second)) || (s!=supports.end()&&!staged.removed.count(s->second)) ||
         !staged.coordinates.emplace(coord,row.first).second || !staged.supports.emplace(support,row.first).second)
        throw std::invalid_argument("New boundary coordinates/support collide with accepted geometry.");
    }
    if(mobility.identity)for(Id id:staged.removed){const auto& old=records.at(id).point;
      if (old.binding.dimension == 0 && (IsCADBinding(old.binding) || mobility.corners.count(old.binding.feature)) &&
          !staged.supports.count(BindingKey(old)))
        throw std::invalid_argument("Atlas publication removes a genuine physical corner/branch.");}
    for(const auto& change:faces)if(!change.insert) {
      const auto key=FaceKey(change.nodes);const auto old=surface.find(key);
      if(old==surface.end() || old->second.facet!=change.facet || old->second.v!=FaceOrder(change.nodes) || !staged.surface_removed.insert(key).second)
        throw std::invalid_argument("Retired physical face differs from accepted parameter topology.");
    }
    auto point=[&](Id id,bool added)->const BoundaryPoint& {
      if(added){const auto p=staged.added.find(id);if(p!=staged.added.end())return p->second.point;
        if(staged.removed.count(id))throw std::invalid_argument("New physical face retains an erased boundary point.");}
      const auto p=Find(id);if(!p)throw std::invalid_argument("Physical face has no boundary parameter binding.");return *p;
    };
    bool changed_anchor = false;
    for(const auto& change:faces)if(change.insert) {
      const auto key=FaceKey(change.nodes);const auto retained=surface.find(key);
      if(retained!=surface.end()&&retained->second.v==FaceOrder(change.nodes)&&retained->second.facet!=change.facet&&
         (!EntityGeometry()||Entity(retained->second.facet)!=Entity(change.facet))) {
        if (!mixed_classes) throw std::invalid_argument("Retained physical face changes its immutable anchor.");
        changed_anchor = true;
      }
      if((surface.count(key)&&!staged.surface_removed.count(key)) || !staged.surface_added.emplace(key,SurfaceFace{FaceOrder(change.nodes),change.facet}).second)
        throw std::invalid_argument("New parameter topology repeats an accepted face.");
    }
    if (mixed_classes) {
      // Reassemble both actual sides of every affected edge, including retained incident faces.
      std::map<Edge, SeamIncidence> after_faces;
      for (const auto& face : faces)
        for (unsigned k = 0; k < 3; ++k)
          after_faces.try_emplace(SeamEdge(face.nodes[k], face.nodes[(k + 1) % 3]));
      for (const auto& row : staged.surface_added) {
        const auto& face = row.second;
        for (unsigned k = 0; k < 3; ++k)
          AddSeamSide(after_faces.at(SeamEdge(face.v[k], face.v[(k + 1) % 3])), face);
      }
      std::vector<SeamSegment> before, after;
      std::set<Id> after_seam_nodes;
      for (auto& row : after_faces) {
        const auto old = IncidentFaces(row.first);
        AddSeamSegment(*this, row.first, old, [&](Id id) -> const BoundaryPoint& { return point(id, false); }, before);
        for (const auto* face : old)
          if (face && !staged.surface_removed.count(FaceKey(face->v))) AddSeamSide(row.second, *face);
        const size_t prev_sz = after.size();
        AddSeamSegment(*this, row.first, row.second,
                       [&](Id id) -> const BoundaryPoint& { return point(id, true); }, after);
        if (after.size() > prev_sz) {
          after_seam_nodes.insert(after.back().ends[0]);
          after_seam_nodes.insert(after.back().ends[1]);
        }
      }
      std::vector<Id> inserted;
      for (const auto& row : staged.added) {
        const auto& bp = row.second.point;
        const bool is_seam = !SU2NativeGeometry::IsDirectSurfaceBinding(bp.binding)
                                 ? geometry->FrozenSeamPoint(bp.binding, mobility)
                                 : (SU2NativeGeometry::IsCADBinding(bp.binding) && bp.binding.dimension <= 1 &&
                                    after_seam_nodes.count(row.first) > 0);
        if (is_seam) {
          if (SU2NativeGeometry::IsCADBinding(bp.binding)) CheckNewSeamPoint(*this, bp);
          inserted.push_back(row.first);
        }
      }
      VerifySeamSubdivision(before, after, inserted);
      if (changed_anchor) throw std::invalid_argument("Retained physical face changes its immutable anchor.");
    }
    std::map<Id,int64_t> degree;
    const bool atlas=!EntityGeometry()&&(AtlasActive(*this)||!delta.faces.empty()||!delta.traces.empty());
    if(EntityGeometry()) {
      if(!reservation||!delta.faces.empty())throw std::invalid_argument("Entity publication requires geometry resources and no face partitions.");
      auto& budget=*reservation;std::map<Edge,int64_t> edge_degree;
      std::map<std::pair<EntityKey,Edge>,int> boundary;
      std::map<EntityKey,std::vector<std::pair<const EdgeTrace*,int>>> oriented;
      struct Companion {Edge edge;const SurfaceFace* face;const EdgeTrace* trace;};
      std::vector<Companion> companions;companions.reserve(transfer_memory::Mul(new_retained_features,2));
      for(const auto& face:faces)for(unsigned k=0;k<3;++k){Edge edge{face.nodes[k],face.nodes[(k+1)%3]};std::sort(edge.begin(),edge.end());edge_degree[edge]+=face.insert?1:-1;}
      for(const auto& row:edge_degree){const auto old=edge_counts.find(row.first);const uint64_t count=old==edge_counts.end()?0:old->second;
        if(row.second<0&&uint64_t(-row.second)>count)throw std::invalid_argument("Entity edge incidence underflows.");
        const uint64_t next=row.second<0?count-uint64_t(-row.second):transfer_memory::Add(count,uint64_t(row.second));
        if(next!=0&&next!=2)throw std::invalid_argument("Entity edge has nonmanifold physical incidence.");
        staged.edge_counts.emplace(row.first,next);if(!next)staged.traces_removed.insert(row.first);}
      for(const auto& row:delta.traces) {
        auto trace=row.second;std::optional<Id> chain;
        if(row.first[0]>=row.first[1]||!NormalizeFeatureTrace(*geometry,mobility,trace,chain,budget,reason)||!chain)
          throw std::invalid_argument("Entity publication contains a nonfeature trace: "+reason);
        const auto next=staged.edge_counts.find(row.first);const auto old=edge_counts.find(row.first);
        if(next==staged.edge_counts.end()?old==edge_counts.end():!next->second)throw std::invalid_argument("Entity feature has no surviving edge.");
        bool canonical=false;if(row.second.pieces.size()!=trace.pieces.size() || !geometry->CompareTraces(row.second,trace,canonical,budget,reason)||!canonical)
          throw std::invalid_argument("Entity feature publication is not canonical.");
        for(unsigned k=0;k<2;++k){const auto& piece=k?trace.pieces.back():trace.pieces.front();const auto& value=k?piece.last:piece.first;
          const auto& ep_bp = point(row.first[k], true);
          if (SU2NativeGeometry::IsCADBinding(ep_bp.binding)) {
            if (!CADFeatureEndpointValid(geometry, cad_attachment, geometry_tolerance, piece.facet, ep_bp))
              throw std::invalid_argument("Published CAD curve endpoint fails curve/incidence validation.");
            continue;
          }
          ExactBary binding;std::vector<uint64_t> a,b;
          if(!geometry->BindingParameters(piece.facet,ep_bp.binding,binding,budget,reason)||
             !geometry->ReferencePointKey(piece.facet,binding,a,budget,reason)||!geometry->ReferencePointKey(piece.facet,value,b,budget,reason)||a!=b)
            throw std::invalid_argument("Published curve endpoints differ from their associations.");}
        const auto prior=coverage.traces.find(row.first);
        if(prior!=coverage.traces.end()) {
          bool equal=false;if(!geometry->CompareTraces(prior->second,trace,equal,budget,reason))throw std::invalid_argument(reason);
          if(!equal){const auto incident=IncidentFaces(row.first);
            for(const auto* face:incident)if(!face||!staged.surface_removed.count(FaceKey(face->v)))
              throw std::invalid_argument("Changed feature route requires all incident faces together.");}
        }
        const auto inserted=staged.coverage_added.traces.emplace(row.first,std::move(trace));
        if(prior==coverage.traces.end()&&old!=edge_counts.end()) {
          // A new feature on a retained edge also changes the unchanged incident face's trace metadata.
          // Its endpoints are already in the cavity's full-vertex reservation; no face/volume change is staged.
          for(const auto* face:IncidentFaces(row.first)) {
            if(!face)throw std::invalid_argument("New retained feature lacks both accepted incident faces.");
            if(!staged.surface_removed.count(FaceKey(face->v)))companions.push_back({row.first,face,&inserted.first->second});
          }
        }
      }
      auto trace=[&](Edge edge,bool inserted)->const EdgeTrace* {
        if(inserted){const auto fresh=staged.coverage_added.traces.find(edge);if(fresh!=staged.coverage_added.traces.end())return &fresh->second;}
        const auto old=coverage.traces.find(edge);return old==coverage.traces.end()?nullptr:&old->second;
      };
      std::set<Id> vertices;
      for(const auto& face:faces) {
        std::array<BoundaryPoint,3> points;
        for(unsigned k=0;k<3;++k){points[k]=point(face.nodes[k],face.insert);degree[face.nodes[k]]+=face.insert?1:-1;vertices.insert(face.nodes[k]);}
        if(!ContainsEntityFace(face.facet,points))throw std::invalid_argument("Published entity face leaves/reverses its prescribed geometry.");
        const auto entity=Entity(face.facet);
        for(unsigned k=0;k<3;++k){Edge edge{face.nodes[k],face.nodes[(k+1)%3]};const int sign=(edge[0]<edge[1]?1:-1)*(face.insert?1:-1);std::sort(edge.begin(),edge.end());
          boundary[{entity,edge}]+=sign;if(const auto* curve=trace(edge,face.insert))oriented[entity].push_back({curve,sign});}
      }
      for(const auto& companion:companions) {
        bool found=false;
        for(unsigned k=0;k<3;++k){Edge edge{companion.face->v[k],companion.face->v[(k+1)%3]};const int sign=edge[0]<edge[1]?1:-1;std::sort(edge.begin(),edge.end());
          if(edge==companion.edge){oriented[Entity(companion.face->facet)].push_back({companion.trace,sign});found=true;break;}}
        if(!found)throw std::invalid_argument("Retained feature companion lacks its accepted edge.");
      }
      for(const auto& row:boundary)if(row.second&&!trace(row.first.second,false)&&!trace(row.first.second,true))
        throw std::invalid_argument("Entity replacement changes an unconstrained retained interface.");
      for(const auto& row:oriented)if(!geometry->ValidateFeatureReplacement(row.second,mobility,true,budget,reason))throw std::invalid_argument(reason);
      std::vector<std::pair<const EdgeTrace*,int>> curves;
      for(const auto& row:coverage.traces)if(staged.traces_removed.count(row.first)||staged.coverage_added.traces.count(row.first))curves.push_back({&row.second,-1});
      for(const auto& row:staged.coverage_added.traces)curves.push_back({&row.second,1});
      if(!geometry->ValidateFeatureReplacement(curves,mobility,false,budget,reason))throw std::invalid_argument(reason);
      size_t star_faces=0;for(Id id:vertices){const auto old=records.find(id);if(old!=records.end())star_faces=transfer_memory::Add(star_faces,old->second.faces);}
      AtlasStorage stars(reservation,transfer_memory::Add(bound,transfer_memory::Mul(star_faces,256)),ceiling);
      for(Id id:vertices) {
        std::vector<Face> star;const auto range=FacesOnVertex(id);
        for(auto it=range.first;it!=range.second;++it)if(!staged.surface_removed.count(it->second))star.push_back(surface.at(it->second).v);
        for(const auto& row:staged.surface_added)if(std::find(row.second.v.begin(),row.second.v.end(),id)!=row.second.v.end())star.push_back(row.second.v);
        if(staged.removed.count(id)){if(!star.empty())throw std::invalid_argument("Retired vertex retains a boundary link.");}
        else {if(star.empty())throw std::invalid_argument("Entity vertex has an empty boundary link.");ValidateSurfaceTopology(star,false,star.size());}
      }
    } else if(!atlas) {
    std::map<std::tuple<Id,Id,Id>,int64_t> edges;
    std::set<std::tuple<bool,Id,Face>> unique;
    for(const auto& face:faces) {
      auto key=face.nodes;std::sort(key.begin(),key.end());
      if(!unique.emplace(face.insert,face.facet,key).second)throw std::invalid_argument("Duplicate physical face in parameter publication.");
      std::array<SU2NativeGeometry::SurfaceBinding,3> b;std::array<Point,3> p;
      for(unsigned k=0;k<3;++k){const auto& q=point(face.nodes[k],face.insert);b[k]=q.binding;p[k]=q.node.p;degree[face.nodes[k]]+=face.insert?1:-1;}
      if(!geometry->ContainsFace(face.facet,b,p))throw std::invalid_argument("Published face leaves/reverses its finite parameter support.");
      for(unsigned k=0;k<3;++k){Id a=face.nodes[k],b=face.nodes[(k+1)%3];const int orientation=a<b?1:-1;if(a>b)std::swap(a,b);
        edges[{face.facet,a,b}]+=(face.insert?1:-1)*orientation;}
    }
    std::map<std::tuple<Id,Id,double>,int64_t> intervals;
    for(const auto& row:edges)if(row.second) {
      const auto facet=std::get<0>(row.first),a=std::get<1>(row.first),b=std::get<2>(row.first);
      auto any=[&](Id id)->const BoundaryPoint& {const auto n=staged.added.find(id);return n==staged.added.end()?*Find(id):n->second.point;};
      Id feature;double ta,tb;
      if(!geometry->BoundarySegment(facet,any(a).binding,any(b).binding,feature,ta,tb))
        throw std::invalid_argument("Parameter replacement changes its retained facet interface.");
      intervals[{facet,feature,ta}]+=row.second;intervals[{facet,feature,tb}]-=row.second;
    }
    for(const auto& row:intervals)if(row.second)throw std::invalid_argument("Parameter replacement changes finite feature coverage.");
    } else {
      if(geometry->ReferenceComponents())throw std::invalid_argument("Atlas publication cannot reinterpret planar components.");
      if(!reservation)throw std::invalid_argument("Atlas publication lacks an admitted geometry reservation.");
      auto& budget=*reservation;std::map<Edge,int64_t> edge_degree;
      std::vector<FaceCoverage> before,after;
      std::vector<BoundaryFaceChange> coverage_faces=faces;
      std::map<Edge,std::set<Face>> coordinated;
      auto include_incident=[&](const SurfaceFace& face){const auto key=FaceKey(face.v);
        for(unsigned k=0;k<3;++k){Edge edge{face.v[k],face.v[(k+1)%3]};std::sort(edge.begin(),edge.end());coordinated[edge].insert(key);}};
      for(const auto& key:staged.surface_removed)include_incident(surface.at(key));
      for(const auto& row:delta.faces) {
        if(row.first!=FaceOrder(row.first))throw std::invalid_argument("Atlas cover key is not cyclic canonical.");
        const auto key=FaceKey(row.first);const auto added=staged.surface_added.find(key);const auto old=surface.find(key);
        if(added!=staged.surface_added.end()) {
          if(added->second.v!=row.first)throw std::invalid_argument("Atlas cover orientation differs from added face.");
        } else {
          if(old==surface.end()||old->second.v!=row.first||staged.surface_removed.count(key))
            throw std::invalid_argument("Atlas cover delta has no retained oriented physical face.");
          // Include metadata edits in the same old/new reference-chain proof without changing physical incidence.
          coverage_faces.push_back({row.first,old->second.facet,false});coverage_faces.push_back({row.first,old->second.facet,true});
        }
        if(old!=surface.end())include_incident(old->second);
        staged.coverage_added.faces.emplace(row);
      }
      for(const auto& face:faces)for(unsigned k=0;k<3;++k){Edge edge{face.nodes[k],face.nodes[(k+1)%3]};std::sort(edge.begin(),edge.end());edge_degree[edge]+=face.insert?1:-1;}
      for(const auto& row:edge_degree) {
        const auto old=edge_counts.find(row.first);const uint64_t count=old==edge_counts.end()?0:old->second;const auto change=row.second;
        if(change<0&&uint64_t(-change)>count)throw std::invalid_argument("Atlas edge incidence underflows.");
        const uint64_t next=change<0?count-uint64_t(-change):transfer_memory::Add(count,uint64_t(change));
        if(next==SIZE_MAX||(next!=0&&next!=2))throw std::invalid_argument("Atlas edge has nonmanifold physical incidence.");
        staged.edge_counts.emplace(row.first,next);if(!next)staged.traces_removed.insert(row.first);
      }
      for(const auto& key:staged.surface_removed){const auto& face=surface.at(key);staged.coverage_removed.insert(face.v);}
      auto accepted_trace=[&](Edge edge,EdgeTrace& trace)->bool {
        const auto explicit_trace=coverage.traces.find(edge);if(explicit_trace!=coverage.traces.end()){trace=explicit_trace->second;return true;}
        const auto incident=IncidentFace(edge);if(incident)return ResolveTrace(edge,*incident,trace,budget,reason);
        return false;
      };
      for(const auto& row:delta.traces) {
        const auto next=staged.edge_counts.find(row.first);const auto old=edge_counts.find(row.first);
        if(row.first[0]>=row.first[1] || (next==staged.edge_counts.end()?old==edge_counts.end():!next->second))
          throw std::invalid_argument("Atlas trace delta has no surviving physical edge.");
        if(old!=edge_counts.end()) {EdgeTrace inherited;
          if(!accepted_trace(row.first,inherited))throw std::invalid_argument("Retained physical edge lacks its inherited atlas trace.");
          bool equal=false;
          if(!geometry->CompareTraces(inherited,row.second,equal,budget,reason))throw std::invalid_argument(reason);
          if(!equal) {
            const auto incident=coordinated.find(row.first);
            if(incident==coordinated.end()||incident->second.size()!=old->second)
              throw std::invalid_argument("Changed retained atlas trace requires every accepted incident face in the coordinated update.");
          }}
        staged.coverage_added.traces.emplace(row);
      }
      for(const auto& face:coverage_faces) {
        const SurfaceFace f{face.nodes,face.facet};FaceCoverage cover;
        std::array<SurfaceBinding,3> binding;std::array<Point,3> realized;
        for(unsigned k=0;k<3;++k){const auto& p=point(face.nodes[k],face.insert);binding[k]=p.binding;realized[k]=p.node.p;degree[face.nodes[k]]+=face.insert?1:-1;}
        const auto supplied=delta.faces.find(FaceOrder(face.nodes));
        if(!face.insert) {
          if(!ResolveCoverage(f,cover,budget,reason))throw std::invalid_argument(reason);
          // Retired faces belong to this validated state; retain their chain, not another proof.
          before.push_back(std::move(cover));continue;
        }
        if(supplied!=delta.faces.end()) {
          const auto key=supplied->first;unsigned rotation=0;while(key[rotation]!=face.nodes[0])++rotation;cover=RotateCoverage(supplied->second,rotation,budget);
        } else if(!geometry->ResolveSingleChart(face.facet,binding,cover,budget,reason))throw std::invalid_argument("New cross-chart physical face has no explicit coverage: "+reason);
        std::array<EdgeTrace,3> traces;
        for(unsigned k=0;k<3;++k) {
          Edge edge{face.nodes[k],face.nodes[(k+1)%3]},key=edge;std::sort(key.begin(),key.end());
          const auto supplied_trace=delta.traces.find(key);
          if(supplied_trace!=delta.traces.end())traces[k]=supplied_trace->second;
          else if(edge_counts.count(key)) {if(!accepted_trace(key,traces[k]))throw std::invalid_argument("Retained edge lacks its accepted atlas trace.");}
          else {FaceCoverage single;std::array<EdgeTrace,3> direct;
            if(!geometry->ResolveSingleChart(face.facet,binding,single,budget,reason)||!geometry->CoverageTraces(single,direct,budget,reason))
              throw std::invalid_argument("New cross-chart edge lacks its explicit atlas trace.");
            traces[k]=edge[0]<edge[1]?direct[k]:ReverseTrace(direct[k],budget);
          }
          if(supplied!=delta.faces.end() && !coverage.traces.count(key) && !delta.traces.count(key))
            staged.coverage_added.traces.emplace(key,traces[k]);
          if(edge[0]>edge[1])traces[k]=ReverseTrace(traces[k],budget);
        }
        CheckPolicyCoverage(face.facet,cover,mobility,*geometry,budget,reason);
        if(!geometry->ValidateCoverage(face.facet,binding,realized,cover,traces,budget,reason))throw std::invalid_argument(reason);
        after.push_back(std::move(cover));
      }
      if((!before.empty()||!after.empty())&&!geometry->ValidateCoverageReplacement(before,after,budget,reason))throw std::invalid_argument(reason);
    }
    for(const auto& row:degree) {
      const auto old=records.find(row.first);const uint64_t count=old==records.end()?0:old->second.faces;const int64_t delta=row.second;
      if((delta<0 && uint64_t(-delta)>count) || (delta>0 && uint64_t(delta)>UINT64_MAX-count))
        throw std::invalid_argument("Boundary face-incidence count underflows/overflows.");
      const uint64_t next=delta<0?count-uint64_t(-delta):count+uint64_t(delta);
      if(staged.removed.count(row.first)){if(next)throw std::invalid_argument("Erased boundary point is still used by physical faces.");}
      else if(!next)throw std::invalid_argument("Boundary parameter erasure is missing for a retired point.");
      else if(staged.added.count(row.first))staged.added.at(row.first).faces=next;
      else staged.final_counts.emplace(row.first,next);
    }
    for(const auto& row:staged.added)if(!row.second.faces)throw std::invalid_argument("Unused boundary parameter insertion.");
    for(Id id:staged.removed)if(!degree.count(id))throw std::invalid_argument("Boundary parameter erasure has no mesh change.");
    if(!atlas) {
      std::map<Edge,int64_t> counts;for(const auto& face:faces)for(unsigned k=0;k<3;++k){Edge e{face.nodes[k],face.nodes[(k+1)%3]};std::sort(e.begin(),e.end());counts[e]+=face.insert?1:-1;}
      for(const auto& row:counts){const auto old=edge_counts.find(row.first);const auto count=old==edge_counts.end()?0:old->second;
        if(row.second<0 && uint64_t(-row.second)>count)throw std::invalid_argument("Boundary edge incidence underflows.");
        const auto next=row.second<0?count-uint64_t(-row.second):count+uint64_t(row.second);if(next!=0&&next!=2)throw std::invalid_argument("Nonmanifold boundary edge incidence.");staged.edge_counts.emplace(row.first,next);}
    }
    for(const auto& face:faces)if(face.insert)for(unsigned k=0;k<3;++k){Edge edge{face.nodes[k],face.nodes[(k+1)%3]};std::sort(edge.begin(),edge.end());staged.edge_incident.emplace(edge,SurfaceFace{FaceOrder(face.nodes),face.facet});}
    std::set<Face> affected_faces=staged.surface_removed;for(const auto& row:staged.surface_added)affected_faces.insert(row.first);
    for(const auto& row:staged.coverage_added.faces)affected_faces.insert(FaceKey(row.first));
    auto index=[&](const SurfaceFace& face,const FaceCoverage* cover,auto& edge_index,auto& facet_index,auto& vertex_index) {
      const auto key=FaceKey(face.v);for(unsigned k=0;k<3;++k){Edge edge{face.v[k],face.v[(k+1)%3]};std::sort(edge.begin(),edge.end());edge_index.emplace(edge,key);vertex_index.emplace(face.v[k],key);}
      if(!cover)facet_index.emplace(EntityGeometry()?std::get<1>(Entity(face.facet)):geometry->Canonical(face.facet),key);
      else for(const auto& piece:cover->pieces)facet_index.emplace(piece.facet,key);
    };
    for(const auto& key:affected_faces) {
      const auto old=surface.find(key);if(old!=surface.end()){const auto cover=coverage.faces.find(old->second.v);
        index(old->second,cover==coverage.faces.end()?nullptr:&cover->second,staged.edge_faces_removed,staged.facet_faces_removed,staged.vertex_faces_removed);}
      const auto added=staged.surface_added.find(key);const auto* next=added!=staged.surface_added.end()?&added->second:
          old!=surface.end()&&!staged.surface_removed.count(key)?&old->second:nullptr;
      if(next) {
        const FaceCoverage* descriptor=nullptr;const auto fresh=staged.coverage_added.faces.find(next->v);
        if(fresh!=staged.coverage_added.faces.end())descriptor=&fresh->second;
        else if(!staged.coverage_removed.count(next->v)){const auto prior=coverage.faces.find(next->v);if(prior!=coverage.faces.end())descriptor=&prior->second;}
        index(*next,descriptor,staged.edge_faces_added,staged.facet_faces_added,staged.vertex_faces_added);
      }
    }
    staged.valid=true;reason.clear();return staged;
  }catch(const std::exception& e){reason=e.what();return {};}
}
bool BoundaryParameterState::CheckReplacement(const Patch& old,const Patch& fresh,std::string& reason,
    size_t ceiling,size_t caller_bytes,AtlasBudget* reservation)const {
  using transfer_memory::Add;using transfer_memory::Mul;
  const size_t cell_count=Add(old.cells.size(),fresh.cells.size());
  const size_t surface_count=Add(old.surface.size(),fresh.surface.size());
  const size_t parameter_count=Add(old.parameters.size(),fresh.parameters.size());
  const size_t scratch=Add(Mul(cell_count,1024),Mul(surface_count,512),Mul(parameter_count,512),
      BoundaryCoverageBytes(old.coverage),BoundaryCoverageBytes(fresh.coverage));
  const size_t base=reservation?std::max(caller_bytes,reservation->caller_bytes):caller_bytes;
  const size_t limit=reservation?std::min(ceiling,reservation->maximum_bytes):ceiling;
  const size_t live=Add(base,ResidentBytes(),scratch);
  if(reservation)reservation->peak_bytes=std::max(reservation->peak_bytes,live);
  if(scratch==SIZE_MAX||live==SIZE_MAX||live>limit) {
    reason="Boundary replacement preflight exceeds storage admission.";return false;
  }
  try {
    AtlasStorage reserved(reservation,Add(base,scratch),limit);
    auto physical=[&](const Patch& patch) {
      std::map<Face,Id> declared;
      for(const auto& face:patch.surface)
        if(!declared.emplace(FaceKey(face.v),face.facet).second)
          throw std::invalid_argument("Boundary replacement repeats a physical face.");
      const auto boundary=Incidence(patch.cells).Boundary();
      std::map<Face,SurfaceFace> result;
      for(auto face:boundary) {
        const auto key=FaceKey(face);const auto found=declared.find(key);
        if(found==declared.end())continue;
        result.emplace(key,SurfaceFace{FaceOrder(face),found->second});declared.erase(found);
      }
      if(!declared.empty())throw std::invalid_argument("Boundary replacement surface is not the complete tetrahedron boundary subset.");
      return result;
    };
    const auto before=physical(old),after=physical(fresh);
    std::vector<BoundaryFaceChange> faces;faces.reserve(Add(before.size(),after.size()));
    // Preserve retained faces on both sides for feature interval and directed-star validation.
    for(const auto& row:before)faces.push_back({row.second.v,row.second.facet,false});
    for(const auto& row:after)faces.push_back({row.second.v,row.second.facet,true});
    const auto edits=Changes(old,fresh,revision);
    const auto prepared=Prepare(edits,faces,reason,limit,Add(base,scratch),fresh.coverage,reservation);
    return prepared.valid;
  }catch(const std::exception& e){reason=e.what();return false;}
}
void BoundaryParameterState::CommitPrivate(Publication&& staged) {
  if(!staged.valid||staged.prepared_for!=this||staged.before!=revision)
    throw std::invalid_argument("Private boundary publication is unprepared, foreign or stale.");
  Commit(std::move(staged));
}
void BoundaryParameterState::Commit(Publication&& staged)noexcept {
  if(!staged.valid || staged.before!=revision)std::terminate();
  for(Id id:staged.removed){const auto p=records.find(id);coordinates.erase(PointKey(p->second.point.node.p));supports.erase(BindingKey(p->second.point));records.erase(p);}
  for(const auto& row:staged.final_counts)records.find(row.first)->second.faces=row.second;
  while(!staged.added.empty())records.insert(staged.added.extract(staged.added.begin()));
  while(!staged.coordinates.empty())coordinates.insert(staged.coordinates.extract(staged.coordinates.begin()));
  while(!staged.supports.empty())supports.insert(staged.supports.extract(staged.supports.begin()));
  for(const auto& key:staged.surface_removed)surface.erase(key);
  while(!staged.surface_added.empty())surface.insert(staged.surface_added.extract(staged.surface_added.begin()));
  for(const auto& face:staged.coverage_removed)coverage.faces.erase(face);
  for(const auto& edge:staged.traces_removed)coverage.traces.erase(edge);
  while(!staged.coverage_added.faces.empty()){auto node=staged.coverage_added.faces.extract(staged.coverage_added.faces.begin());coverage.faces.erase(node.key());coverage.faces.insert(std::move(node));}
  while(!staged.coverage_added.traces.empty()){auto node=staged.coverage_added.traces.extract(staged.coverage_added.traces.begin());coverage.traces.erase(node.key());coverage.traces.insert(std::move(node));}
  while(!staged.edge_counts.empty()){auto node=staged.edge_counts.extract(staged.edge_counts.begin());edge_counts.erase(node.key());if(node.mapped())edge_counts.insert(std::move(node));else edge_incident.erase(node.key());}
  while(!staged.edge_incident.empty()){auto node=staged.edge_incident.extract(staged.edge_incident.begin());edge_incident.erase(node.key());edge_incident.insert(std::move(node));}
  for(const auto& key:staged.edge_faces_removed)edge_faces.erase(key);
  while(!staged.edge_faces_added.empty())edge_faces.insert(staged.edge_faces_added.extract(staged.edge_faces_added.begin()));
  for(const auto& key:staged.vertex_faces_removed)vertex_faces.erase(key);
  while(!staged.vertex_faces_added.empty())vertex_faces.insert(staged.vertex_faces_added.extract(staged.vertex_faces_added.begin()));
  for(const auto& key:staged.facet_faces_removed)facet_faces.erase(key);
  while(!staged.facet_faces_added.empty())facet_faces.insert(staged.facet_faces_added.extract(staged.facet_faces_added.begin()));
  revision=staged.after;
}
} // namespace SU2Native3D

namespace SU2Native3D {
struct PlanarReference::ParameterView {
  std::shared_ptr<BoundaryParameterState> accepted;
  BoundaryPoints local;
  BoundaryCoverage coverage;
  std::map<Face,SurfaceFace> surface;
  AtlasBudget* reservation=nullptr;
  std::map<BoundaryParameterState::Coordinate,Id> coordinates;
  std::map<BoundaryParameterState::Coordinate,BoundaryPoint> pending;
  std::vector<Id> components;
  uint64_t revision=0;
  bool private_view=false;
  size_t OverlayBytes()const{return transfer_memory::Add(sizeof(*this),MapBytes(local),MapBytes(coordinates),MapBytes(pending),MapBytes(surface),BoundaryCoverageBytes(coverage),transfer_memory::Bytes(components));}
  void Check()const{if(private_view&&revision!=accepted->Revision())throw std::invalid_argument("Stale private boundary parameter epoch.");}
  void Bound()const{if(local.size()+pending.size()>8*MaximumReplacementCells)throw std::length_error("Private boundary parameter workspace exhausted.");}
  void Insert(BoundaryPoint p) {
    Check();
    if(!BindingAdmissible(accepted->Authority(),accepted->CADAttachment(),p.binding,p.node.p))throw std::invalid_argument("Private boundary point violates its geometry binding.");
    const auto key=PointKey(p.node.p);const auto old=coordinates.find(key);
    if(old!=coordinates.end()&&old->second!=p.node.id)throw std::invalid_argument("Private boundary coordinates have conflicting identities.");
    const auto before=local.find(p.node.id);
    // ZR1: inside a patch scope a new identity is bounded before any mutation, so a refused insertion leaves the view
    // unchanged; elsewhere the legacy order (insert, then Bound) stays.
    if(patch_view_bound&&before==local.end()&&local.size()+pending.size()+1>8*MaximumReplacementCells)
      throw std::length_error("Private boundary parameter workspace exhausted.");
    if(before!=local.end())coordinates.erase(PointKey(before->second.node.p));
    local[p.node.id]=p;coordinates[key]=p.node.id;Bound();
  }
};
PlanarReference::PlanarReference(std::shared_ptr<const PlanarReference> base,std::shared_ptr<ParameterView> view)
    :analytic{},affine{},definition(std::move(base)),parameter_view(std::move(view)) {}
std::shared_ptr<const PlanarReference> PlanarReference::WithParameters(std::shared_ptr<const PlanarReference> base,
    std::shared_ptr<BoundaryParameterState> parameters) {
  if(!base||!parameters)throw std::invalid_argument("Missing mapped boundary reference/parameters.");
  if(base->definition)base=base->definition;
  if(&parameters->Geometry().Reference()!=base.get())throw std::invalid_argument("Parameter authority differs from its shared reference.");
  auto view=std::make_shared<ParameterView>();view->accepted=std::move(parameters);view->revision=view->accepted->Revision();
  const Id tag=base->Facets().begin()->first;if(tag==UINT64_MAX)throw std::invalid_argument("Mapped source identity uses the reserved physical-source tag.");
  view->components.push_back(tag);
  return std::shared_ptr<const PlanarReference>(new PlanarReference(std::move(base),std::move(view)));
}
const std::vector<Id>& PlanarReference::ExtensionComponents()const{return parameter_view?parameter_view->components:declared_components;}
BoundaryParameterState* PlanarReference::Parameters()const{return parameter_view?parameter_view->accepted.get():nullptr;}
std::shared_ptr<const PlanarReference> PlanarReference::WithParameterState(std::shared_ptr<BoundaryParameterState> parameters)const {
  if(!definition)throw std::invalid_argument("Unmapped reference cannot replace boundary parameters.");
  return WithParameters(definition,std::move(parameters));
}
const BoundaryPoint* PlanarReference::Parameter(Point p)const {
  if(!parameter_view)return nullptr;parameter_view->Check();const auto key=PointKey(p);
  for(double x:key)if(!std::isfinite(x))throw std::invalid_argument("Nonfinite mapped geometry lookup.");
  const auto local=parameter_view->coordinates.find(key);
  if(local!=parameter_view->coordinates.end())return &parameter_view->local.at(local->second);
  const auto pending=parameter_view->pending.find(key);if(pending!=parameter_view->pending.end())return &pending->second;
  return parameter_view->accepted->Find(p);
}
std::unique_ptr<PlanarReference> PlanarReference::PrivateParameters(const Patch& patch,AtlasBudget* reservation)const {
  if(!parameter_view)return {};parameter_view->Check();
  auto* admitted=reservation?reservation:parameter_view->reservation;
  const bool atlas=AtlasActive(*parameter_view->accepted)||!patch.coverage.faces.empty()||!patch.coverage.traces.empty();
  if(atlas) {
    if(!admitted)throw std::invalid_argument("Private atlas requires an admitted geometry reservation.");
    const auto bytes=transfer_memory::Add(admitted->caller_bytes,parameter_view->OverlayBytes(),transfer_memory::Mul(BoundaryCoverageBytes(patch.coverage),2),transfer_memory::Mul(patch.parameters.size(),512),transfer_memory::Mul(patch.surface.size(),128));
    admitted->peak_bytes=std::max(admitted->peak_bytes,bytes);if(bytes==SIZE_MAX||bytes>admitted->maximum_bytes)throw std::length_error("Private atlas overlay exceeds storage admission.");
  }
  auto view=std::make_shared<ParameterView>(*parameter_view);view->private_view=true;view->revision=view->accepted->Revision();view->reservation=admitted;
  for(auto face:patch.surface){face.v=FaceOrder(face.v);view->surface.insert_or_assign(FaceKey(face.v),face);}
  for(const auto& row:patch.coverage.faces)view->coverage.faces.insert_or_assign(row.first,row.second);
  for(const auto& row:patch.coverage.traces)view->coverage.traces.insert_or_assign(row.first,row.second);
  for(const auto& row:patch.parameters) {
    if(row.first!=row.second.node.id)throw std::invalid_argument("Private boundary parameter identity mismatch.");
    const auto accepted=view->accepted->Find(row.first);if(!accepted||!Equal(*accepted,row.second))view->Insert(row.second);
  }
  return std::unique_ptr<PlanarReference>(new PlanarReference(definition,std::move(view)));
}
std::shared_ptr<const BoundaryParameterState> PlanarReference::ParameterStateHandle()const {
  if(!parameter_view)return {};parameter_view->Check();return parameter_view->accepted;
}
std::unique_ptr<PlanarReference> PlanarReference::WithAtlasReservation(AtlasBudget& reservation)const {
  auto scoped=PrivateParameters(Patch{},&reservation);
  // A work scope over accepted state follows publications; real proposal overlays remain revision-pinned.
  if(scoped)scoped->parameter_view->private_view=parameter_view->private_view;
  return scoped;
}
AtlasBudget* PlanarReference::AtlasReservation()const{return parameter_view?parameter_view->reservation:nullptr;}
void PlanarReference::ExportPointParameters(Patch& patch)const {
  if(!parameter_view)return;parameter_view->Check();
  std::set<Id> used;BoundaryIds(patch,used);BoundaryPoints prepared;std::map<Id,Point> actual;
  for(const auto& c:patch.cells)for(auto n:c.v)if(used.count(n.id))actual.emplace(n.id,n.p);
  for(Id id:used) {
    const auto explicit_point=patch.parameters.find(id);
    const auto p=explicit_point==patch.parameters.end()?Parameter(actual.at(id)):&explicit_point->second;
    if(!p)throw std::invalid_argument("New physical point has no forward parameter binding.");
    if(PointKey(p->node.p)!=PointKey(actual.at(id)) || !parameter_view->accepted->Geometry().Admissible(p->binding,actual.at(id)))
      throw std::invalid_argument("Private forward binding differs from realized geometry.");
    if(p->node.id!=id && p->node.id!=UINT64_MAX)throw std::invalid_argument("Mapped physical coordinate has another current identity.");
    BoundaryPoint record=*p;record.node={id,actual.at(id)};prepared.emplace(id,record);
  }
  patch.parameters.swap(prepared);
}
bool PlanarReference::HasExplicitCoverage(const Patch& patch)const {
  if(!parameter_view)return false;parameter_view->Check();
  if(!patch.coverage.faces.empty()||!patch.coverage.traces.empty())return true;
  const auto& accepted=parameter_view->accepted->Coverage();
  for(const auto& face:patch.surface) {
    const auto key=FaceOrder(face.v);
    if(parameter_view->coverage.faces.count(key)||accepted.faces.count(key))return true;
    for(unsigned k=0;k<3;++k){Edge edge{face.v[k],face.v[(k+1)%3]};std::sort(edge.begin(),edge.end());
      if(parameter_view->coverage.traces.count(edge)||accepted.traces.count(edge))return true;}
  }
  return false;
}
bool PlanarReference::HasAcceptedFaceCertificate(const SurfaceFace& face,const std::array<BoundaryPoint,3>& points,
    const BoundaryCoverage& supplied)const {
  if(!parameter_view)return false;parameter_view->Check();
  const auto& state=*parameter_view->accepted;if(!AtlasActive(state))return false;const auto key=FaceOrder(face.v);
  const auto found=state.Surface().find(FaceKey(face.v));
  if(found==state.Surface().end()||found->second.v!=key||found->second.facet!=face.facet)return false;
  const auto local_face=parameter_view->surface.find(FaceKey(face.v));
  if(local_face!=parameter_view->surface.end()&&(local_face->second.v!=key||local_face->second.facet!=face.facet))return false;
  const auto retained=[](const auto& proposed,const auto& accepted,const auto& key) {
    const auto override=proposed.find(key);if(override==proposed.end())return true;
    const auto original=accepted.find(key);return original!=accepted.end()&&Equal(override->second,original->second);
  };
  const auto& coverage=state.Coverage();
  if(!retained(parameter_view->coverage.faces,coverage.faces,key)||!retained(supplied.faces,coverage.faces,key))return false;
  for(unsigned k=0;k<3;++k) {
    const auto* accepted=state.Find(face.v[k]);
    if(!accepted||!Equal(points[k],*accepted))return false;
    Edge edge{face.v[k],face.v[(k+1)%3]};std::sort(edge.begin(),edge.end());
    if(!retained(parameter_view->coverage.traces,coverage.traces,edge)||!retained(supplied.traces,coverage.traces,edge))return false;
    const auto local=parameter_view->local.find(face.v[k]);
    if(local!=parameter_view->local.end()&&!Equal(local->second,*accepted))return false;
  }
  return true;
}
void PlanarReference::ExportParameters(Patch& patch,AtlasBudget* reservation)const {
  if(!parameter_view)return;parameter_view->Check();ExportPointParameters(patch);
  std::set<Face> faces;std::set<Edge> edges;
  for(const auto& face:patch.surface){faces.insert(FaceOrder(face.v));for(unsigned k=0;k<3;++k){Edge edge{face.v[k],face.v[(k+1)%3]};std::sort(edge.begin(),edge.end());edges.insert(edge);}}
  for(const auto& row:patch.coverage.faces)if(!faces.count(row.first))throw std::invalid_argument("Private atlas has an extraneous face descriptor.");
  for(const auto& row:patch.coverage.traces)if(!edges.count(row.first))throw std::invalid_argument("Private atlas has an extraneous edge descriptor.");
  auto copy=[&](const BoundaryCoverage& source){
    // Inside a local-core patch scope (ZR1) try_emplace never copies a record whose key is already present; outside
    // it the legacy emplace stays. Both store the same record.
    for(const auto& face:faces){const auto record=source.faces.find(face);if(record==source.faces.end())continue;
      if(patch_view_bound)patch.coverage.faces.try_emplace(record->first,record->second);else patch.coverage.faces.emplace(*record);}
    for(const auto& edge:edges){const auto record=source.traces.find(edge);if(record==source.traces.end())continue;
      if(patch_view_bound)patch.coverage.traces.try_emplace(record->first,record->second);else patch.coverage.traces.emplace(*record);}
  };
  copy(parameter_view->coverage);copy(parameter_view->accepted->Coverage());
  if(EntityGeometry()) {
    if(!patch.coverage.faces.empty())throw std::invalid_argument("Entity proposal retains obsolete face subdivisions.");
    for(const auto& face:patch.surface){std::array<BoundaryPoint,3> points;for(unsigned k=0;k<3;++k)points[k]=patch.parameters.at(face.v[k]);
      if(!parameter_view->accepted->ContainsEntityFace(face.facet,points))throw std::invalid_argument("Entity proposal leaves/reverses its physical geometry support.");}
    return;
  }
  if(AtlasActive(*parameter_view->accepted)||!patch.coverage.faces.empty()||!patch.coverage.traces.empty()) {
    auto overlay=PrivateParameters(patch,reservation);auto& budget=*(reservation?reservation:parameter_view->reservation);std::string reason;
    for(const auto& face:patch.surface){FaceCoverage cover;std::array<EdgeTrace,3> traces;std::array<SurfaceBinding,3> binding;std::array<Point,3> actual;
      std::array<BoundaryPoint,3> points;for(unsigned k=0;k<3;++k)points[k]=patch.parameters.at(face.v[k]);
      if(overlay->HasAcceptedFaceCertificate(face,points,patch.coverage))continue;
      if(!overlay->ResolveCoverage(face,cover,budget,reason))throw std::invalid_argument(reason);
      for(unsigned k=0;k<3;++k){const auto& point=patch.parameters.at(face.v[k]);binding[k]=point.binding;actual[k]=point.node.p;}
      FaceCoverage single;std::string strict_reason;
      const bool cross=!parameter_view->accepted->Geometry().ResolveSingleChart(face.facet,binding,single,budget,strict_reason);
      for(unsigned k=0;k<3;++k){Edge edge{face.v[k],face.v[(k+1)%3]};if(!overlay->ResolveTrace(edge,face,traces[k],budget,reason))throw std::invalid_argument(reason);
        if(cross){auto key=edge;std::sort(key.begin(),key.end());patch.coverage.traces.emplace(key,traces[k]);}
        if(edge[0]>edge[1])traces[k]=ReverseTrace(traces[k],budget);}
      CheckPolicyCoverage(face.facet,cover,parameter_view->accepted->Mobility(),parameter_view->accepted->Geometry(),budget,reason);
      if(!parameter_view->accepted->Geometry().ValidateCoverage(face.facet,binding,actual,cover,traces,budget,reason))throw std::invalid_argument(reason);
    }
  }
}
const MobilityPolicy* PlanarReference::Mobility()const{return parameter_view&&parameter_view->accepted->Mobility().identity?&parameter_view->accepted->Mobility():nullptr;}
bool PlanarReference::ResolveCoverage(const SurfaceFace& face,FaceCoverage& out,AtlasBudget& budget,std::string& reason)const {
  try {
    if(!parameter_view)throw std::invalid_argument("Unmapped reference has no parameter coverage.");parameter_view->Check();
    const auto key=FaceOrder(face.v);const auto local=parameter_view->coverage.faces.find(key);
    if(local!=parameter_view->coverage.faces.end()){unsigned rotation=0;while(key[rotation]!=face.v[0])++rotation;
      AtlasStorage copy(&budget,transfer_memory::Add(budget.caller_bytes,transfer_memory::Mul(FaceBytes(local->second),2),FaceBytes(out)),budget.maximum_bytes);
      out=RotateCoverage(local->second,rotation,budget);return true;}
    const auto accepted=parameter_view->accepted->Surface().find(FaceKey(face.v));
    if(accepted!=parameter_view->accepted->Surface().end()&&accepted->second.v==key&&accepted->second.facet==face.facet)
      return parameter_view->accepted->ResolveCoverage(face,out,budget,reason);
    std::array<SurfaceBinding,3> binding;
    for(unsigned k=0;k<3;++k){const auto local=parameter_view->local.find(face.v[k]);const auto p=local==parameter_view->local.end()?parameter_view->accepted->Find(face.v[k]):&local->second;
      if(!p)throw std::invalid_argument("Candidate physical face has no forward binding.");binding[k]=p->binding;}
    return parameter_view->accepted->Geometry().ResolveSingleChart(face.facet,binding,out,budget,reason);
  }catch(const std::exception& e){reason=e.what();return false;}
}
bool PlanarReference::ResolveTrace(Edge edge,const SurfaceFace& face,EdgeTrace& out,AtlasBudget& budget,std::string& reason)const {
  try {
    if(!parameter_view)throw std::invalid_argument("Unmapped reference has no parameter traces.");parameter_view->Check();std::sort(edge.begin(),edge.end());
    const auto local=parameter_view->coverage.traces.find(edge);if(local!=parameter_view->coverage.traces.end()){
      AtlasStorage copy(&budget,transfer_memory::Add(budget.caller_bytes,TraceBytes(local->second),TraceBytes(out)),budget.maximum_bytes);out=local->second;return true;}
    const auto accepted=parameter_view->accepted->Coverage().traces.find(edge);if(accepted!=parameter_view->accepted->Coverage().traces.end()){
      AtlasStorage copy(&budget,transfer_memory::Add(budget.caller_bytes,TraceBytes(accepted->second),TraceBytes(out)),budget.maximum_bytes);out=accepted->second;return true;}
    const auto incident=parameter_view->accepted->IncidentFace(edge);
    if(incident)return parameter_view->accepted->ResolveTrace(edge,*incident,out,budget,reason);
    std::array<SurfaceBinding,3> binding;
    for(unsigned k=0;k<3;++k){const auto local=parameter_view->local.find(face.v[k]);const auto p=local==parameter_view->local.end()?parameter_view->accepted->Find(face.v[k]):&local->second;
      if(!p)throw std::invalid_argument("Candidate physical trace has no forward binding.");binding[k]=p->binding;}
    FaceCoverage single;std::array<EdgeTrace,3> direct;
    if(!parameter_view->accepted->Geometry().ResolveSingleChart(face.facet,binding,single,budget,reason))return false;
    AtlasStorage cover_memory(&budget,transfer_memory::Add(budget.caller_bytes,FaceBytes(single)),budget.maximum_bytes);
    if(!parameter_view->accepted->Geometry().CoverageTraces(single,direct,budget,reason))return false;
    size_t trace_bytes=TraceBytes(out);for(const auto& trace:direct)trace_bytes=transfer_memory::Add(trace_bytes,TraceBytes(trace));
    AtlasStorage trace_memory(&budget,transfer_memory::Add(budget.caller_bytes,transfer_memory::Mul(trace_bytes,2)),budget.maximum_bytes);
    for(unsigned k=0;k<3;++k){Edge candidate{face.v[k],face.v[(k+1)%3]},key=candidate;std::sort(key.begin(),key.end());if(key==edge){out=candidate[0]<candidate[1]?direct[k]:ReverseTrace(direct[k],budget);return true;}}
    throw std::invalid_argument("Candidate trace is not an edge of its physical face.");
  }catch(const std::exception& e){reason=e.what();return false;}
}
SU2NativeGeometry::SurfaceBinding PlanarReference::ProposedBinding(Point p,const std::set<Id>& incident,
    const SU2NativeGeometry::SurfaceBinding* previous)const {
  if(!parameter_view || !parameter_view->private_view)throw std::invalid_argument("Mapped proposals require a private geometry context.");
  parameter_view->Check();for(double x:PointKey(p))if(!std::isfinite(x))throw std::invalid_argument("Nonfinite mapped point proposal.");
  const auto& geometry=parameter_view->accepted->Geometry();
  if(geometry.ReferenceComponents()) {
    std::set<Id> roots;for(Id f:incident)roots.insert(geometry.Canonical(f));
    if(roots.empty())throw std::invalid_argument("Mapped proposal has no incident component.");
    auto supported=[&](const SU2NativeGeometry::SurfaceBinding& b){for(Id f:roots)if(!geometry.Supports(f,b))return false;return true;};
    auto edge_proposal=[&](Edge edge) {
      std::sort(edge.begin(),edge.end());const auto a=geometry.Ideal(geometry.Vertex(edge[0])).origin,b=geometry.Ideal(geometry.Vertex(edge[1])).origin;
      const double x[3]={a.x,a.y,a.z},y[3]={b.x,b.y,b.z},q[3]={p.x,p.y,p.z};long double numerator=0,square=0;
      for(unsigned k=0;k<3;++k){const auto d=static_cast<long double>(y[k])-x[k];numerator+=(static_cast<long double>(q[k])-x[k])*d;square+=d*d;}
      if(!(square>0&&std::isfinite(square)))throw std::invalid_argument("Unresolved component feature parameter.");
      return geometry.EdgePoint(edge,double(std::clamp(numerator/square,0.L,1.L)));
    };
    if(previous&&geometry.PhysicalSupport(*previous)) {
      if(previous->dimension==0){if(!supported(*previous))throw std::invalid_argument("Physical corner conflicts with incident components.");return *previous;}
      bool found=false;Edge edge{};
      geometry.ForFacets(*previous,[&](Id f){for(unsigned k=0;k<3&&!found;++k){Edge e{Get(f).v[k].id,Get(f).v[(k+1)%3].id};std::sort(e.begin(),e.end());
        if(geometry.EdgePoint(e,.5).feature==previous->feature){edge=e;found=true;}}});
      if(!found)throw std::invalid_argument("Physical component feature is missing.");const auto b=edge_proposal(edge);
      if(!supported(b))throw std::invalid_argument("Moved feature conflicts with incident components.");return b;
    }
    if(roots.size()>1) {
      bool found=false;SU2NativeGeometry::SurfaceBinding best;long double distance=INFINITY;
      for(auto edge:geometry.ComponentBorder(*roots.begin())) {
        auto ordered=edge;std::sort(ordered.begin(),ordered.end());if(!supported(geometry.EdgePoint(ordered,.5)))continue;
        const auto b=edge_proposal(edge);const auto q=geometry.Realize(b);
        const long double d=std::abs(static_cast<long double>(p.x)-q.x)+std::abs(static_cast<long double>(p.y)-q.y)+std::abs(static_cast<long double>(p.z)-q.z);
        if(!found||d<distance){best=b;distance=d;found=true;}
      }
      if(!found)throw std::invalid_argument("Declared components have no shared physical feature.");return best;
    }
    const Id root=*roots.begin();const unsigned axis=geometry.ComponentAxis(root),x=axis==0?1:0,y=axis==2?1:2;
    const double q[3]={p.x,p.y,p.z};
    for(Id id:geometry.CandidateFacets(root,p)) {
      const auto& f=Get(id);const double a[3]={f.v[0].p.x,f.v[0].p.y,f.v[0].p.z},b[3]={f.v[1].p.x,f.v[1].p.y,f.v[1].p.z},c[3]={f.v[2].p.x,f.v[2].p.y,f.v[2].p.z};
      const auto bx=static_cast<long double>(b[x])-a[x],by=static_cast<long double>(b[y])-a[y],cx=static_cast<long double>(c[x])-a[x],cy=static_cast<long double>(c[y])-a[y];
      const auto left=bx*cy,right=by*cx,det=left-right;
      if(!std::isfinite(det)||std::abs(det)<=64*std::numeric_limits<long double>::epsilon()*(std::abs(left)+std::abs(right)))continue;
      const auto px=static_cast<long double>(q[x])-a[x],py=static_cast<long double>(q[y])-a[y];
      const double u=double((px*cy-py*cx)/det),v=double((bx*py-by*px)/det);
      if(!(std::isfinite(u)&&std::isfinite(v)&&u>=0&&v>=0))continue;
      const auto remainder=Orientation({1,0,0},{0,1,0},{u,v,0},{0,0,1});if(remainder<0)continue;
      if(u>0&&v>0&&remainder>0)return geometry.FacetPoint(id,u,v);
      Edge edge=u==0?Edge{f.v[0].id,f.v[2].id}:v==0?Edge{f.v[0].id,f.v[1].id}:Edge{f.v[1].id,f.v[2].id};
      return edge_proposal(edge);
    }
    throw std::invalid_argument("Mapped proposal leaves its finite component or has unresolved support.");
  }
  std::set<Id> common;bool first=true;
  for(Id id:incident) {
    std::set<Id> vertices;for(auto n:Get(id).v)vertices.insert(n.id);
    if(first){common=std::move(vertices);first=false;}else {std::set<Id> next;std::set_intersection(common.begin(),common.end(),vertices.begin(),vertices.end(),std::inserter(next,next.end()));common.swap(next);}
  }
  if(first||common.empty())throw std::invalid_argument("Mapped point has conflicting/disjoint physical supports.");
  unsigned dimension=common.size()==1?0:common.size()==2?1:2;
  if(previous)dimension=previous->dimension;
  if(dimension==0) {
    const Id id=previous?previous->feature:*common.begin();const auto b=geometry.Vertex(id);
    for(Id f:incident)if(!geometry.Supports(f,b))throw std::invalid_argument("Moved corner conflicts with incident geometry.");return b;
  }
  auto wide=[](Point q){return std::array<long double,3>{q.x,q.y,q.z};};
  if(dimension==1) {
    Edge edge{};
    if(previous) {
      bool found=false;
      geometry.ForFacets(*previous,[&](Id f){if(found)return;const auto& face=Get(f);for(unsigned k=0;k<3;++k){Edge e{face.v[k].id,face.v[(k+1)%3].id};std::sort(e.begin(),e.end());
        const auto probe=geometry.EdgePoint(e,.5);if(probe.dimension==1&&probe.feature==previous->feature){edge=e;found=true;break;}}});
      if(!found)throw std::invalid_argument("Missing mapped original edge support.");
    } else {auto i=common.begin();edge={*i,*std::next(i)};}
    Point a{},b{};bool has_a=false,has_b=false;
    geometry.ForFacets(geometry.Vertex(edge[0]),[&](Id f){for(auto n:Get(f).v){if(n.id==edge[0]){a=n.p;has_a=true;}if(n.id==edge[1]){b=n.p;has_b=true;}}});
    if(!(has_a&&has_b))throw std::invalid_argument("Missing mapped feature endpoints.");
    const auto x=wide(a),y=wide(b),q=wide(p);long double numerator=0,square=0;
    for(unsigned k=0;k<3;++k){const auto d=y[k]-x[k];numerator+=(q[k]-x[k])*d;square+=d*d;}
    if(!(square>0&&std::isfinite(square)))throw std::invalid_argument("Unresolved mapped feature parameter proposal.");
    return geometry.EdgePoint(edge,double(std::clamp(numerator/square,0.L,1.L)));
  }
  const Id id=previous?previous->feature:*incident.begin();const auto& f=Get(id);
  const auto a=wide(f.v[0].p),b=wide(f.v[1].p),c=wide(f.v[2].p),q=wide(p);
  long double largest=0,determinant=0;unsigned x=0,y=1;
  for(unsigned k=0;k<3;++k) {
    const unsigned i=k==0?1:0,j=k==2?1:2;const auto left=(b[i]-a[i])*(c[j]-a[j]),right=(b[j]-a[j])*(c[i]-a[i]),d=left-right;
    if(std::abs(d)>largest && std::abs(d)>64*std::numeric_limits<long double>::epsilon()*(std::abs(left)+std::abs(right))){largest=std::abs(d);determinant=d;x=i;y=j;}
  }
  if(!(largest>0&&std::isfinite(determinant)))throw std::invalid_argument("Unresolved mapped facet parameter proposal.");
  const double u=double(((q[x]-a[x])*(c[y]-a[y])-(q[y]-a[y])*(c[x]-a[x]))/determinant);
  const double v=double(((b[x]-a[x])*(q[y]-a[y])-(b[y]-a[y])*(q[x]-a[x]))/determinant);
  const auto remainder=Orientation({1,0,0},{0,1,0},{u,v,0},{0,0,1});
  if(std::isfinite(u)&&std::isfinite(v)&&u>=0&&v>=0&&remainder>=0&&(u==0||v==0||remainder==0)) {
    // FacetPoint represents only the open facet; preserve canonical boundary strata.
    Edge edge=u==0?Edge{f.v[0].id,f.v[2].id}:v==0?Edge{f.v[0].id,f.v[1].id}:Edge{f.v[1].id,f.v[2].id};
    double t=u==0?v:v==0?u:v;
    if(edge[0]>edge[1]){std::swap(edge[0],edge[1]);t=1-t;}
    return geometry.EdgePoint(edge,t);
  }
  return geometry.FacetPoint(id,u,v);
}
namespace {
template<class Points>Id CurrentEntityHint(const State& state,Id anchor,Point query,const Points& points) {
  Id hint=UINT64_MAX;long double best=INFINITY;const auto entity=state.Entity(anchor);
  for(const auto* point:points){
    if(SU2NativeGeometry::IsDirectSurfaceBinding(point->binding))continue;
    const long double distance=std::hypot((long double)point->node.p.x-query.x,
      (long double)point->node.p.y-query.y,(long double)point->node.p.z-query.z);
    state.Geometry().ForFacets(point->binding,[&](Id side){
      if(state.Entity(side)==entity && (distance<best || (distance==best && side<hint))){hint=side;best=distance;}
    });
  }
  if(hint==UINT64_MAX)return anchor;
  return hint;
}
GeometryProjection ProjectEntitySurface(const State& state,Point point,const SurfaceBinding& previous,
    Id hint,AtlasBudget& budget) {
  SU2NativeTiming3D::Scope timer(SU2NativeTiming3D::Operation::GeometryProjection);
  NativeMappedGeometryBackend3D backend(state.Authority(),state.Mobility());GeometrySupport support;std::string reason;
  if(!backend.Support(previous,hint,support,budget,reason)) {
    if(!budget.work_exhausted&&!budget.time_exhausted&&budget.geometry_failure.empty())budget.geometry_failure=reason;
    throw std::invalid_argument(reason);
  }
  GeometryProjectionScope scope;scope.body=support.body;scope.hint=hint;scope.previous=previous;scope.sheet=support.sheet;
  scope.feature=std::make_pair(2u,support.sheet);scope.absolute_error=std::max(std::numeric_limits<double>::min(),state.GeometryTolerance()/8);
  GeometryProjection projection;GeometryProjectionFailure failure;
  if(!backend.Project(point,scope,projection,budget,reason,&failure)) {
    if(failure!=GeometryProjectionFailure::Unavailable&&!budget.work_exhausted&&!budget.time_exhausted&&budget.geometry_failure.empty())budget.geometry_failure=reason;
    throw std::invalid_argument(reason);
  }
  return projection;
}
}
double PlanarReference::SurfaceDeviation(Id facet,const std::array<Point,3>& triangle,SurfaceQueryNeed need,bool validated)const {
  if(parameter_view) {
    if(!validated&&!ParameterContainsFace(facet,triangle,nullptr))
      throw std::invalid_argument("Mapped surface leaves its parameter authority.");
    return ParameterError(facet,triangle,need);
  }
  return validated?SurfaceErrorForValidatedFace(facet,triangle):SurfaceError(facet,triangle);
}
GeometrySplitPrediction PredictGeometrySplit(Edge edge,const std::array<Point,2>& endpoints,
                                            const PlanarReference& geometry,double tolerance) {
  if(edge[0]>=edge[1]||!std::isfinite(tolerance)||tolerance<0)
    throw std::invalid_argument("Invalid geometry split prediction input.");
  GeometrySplitPrediction prediction;
  const auto* state=geometry.Parameters();
  if(!state||!geometry.EntityGeometry())return prediction;
  for(unsigned k=0;k<2;++k) {
    const auto* p=state->Find(edge[k]);
    if(!p||PointKey(p->node.p)!=PointKey(endpoints[k])||SU2NativeGeometry::IsDirectSurfaceBinding(p->binding)||
        state->Geometry().MobilityDimension(p->binding,state->Mobility())!=2)return prediction;
  }
  // Feature traces and constrained split positions retain their existing search policy.
  if(state->Coverage().traces.count(edge))return prediction;
  const auto incident=state->IncidentFaces(edge);
  if(!incident[0]||!incident[1]||state->Entity(incident[0]->facet)!=state->Entity(incident[1]->facet))return prediction;
  auto* budget=geometry.AtlasReservation();
  if(!budget)throw std::invalid_argument("Geometry split prediction lacks admitted atlas storage.");
  auto checked=[&]() {
    if(budget->work_exhausted)throw std::length_error("Geometry split prediction exhausts atlas work.");
    if(!budget->geometry_failure.empty())throw std::runtime_error(budget->geometry_failure);
    return prediction;
  };
  checked();
  AtlasStorage scratch(budget,transfer_memory::Add(budget->caller_bytes,geometry.ParameterOverlayBytes(),
      sizeof(Patch),6*sizeof(std::array<Point,3>),8*512,4*128),budget->maximum_bytes);
  try {
    auto context=geometry.PrivateParameters(Patch{},budget);
    const std::set<Id> facets{incident[0]->facet,incident[1]->facet};
    Node midpoint{UINT64_MAX,{double(((long double)endpoints[0].x+endpoints[1].x)/2),
        double(((long double)endpoints[0].y+endpoints[1].y)/2),double(((long double)endpoints[0].z+endpoints[1].z)/2)}};
    midpoint=context->BindNewPoint(midpoint,facets,&edge);
    if(PointKey(midpoint.p)==PointKey(endpoints[0])||PointKey(midpoint.p)==PointKey(endpoints[1]))return checked();
    auto score=[&](Id facet,const std::array<Point,3>& triangle,long double& sum) {
      if(!context->ContainsFace(facet,triangle))return false;
      const double bound=context->SurfaceDeviation(facet,triangle,SurfaceQueryNeed::Magnitude(),true);
      if(!std::isfinite(bound))return false;
      const long double excess=std::max(0.L,(long double)bound-tolerance);
      sum+=excess*excess;++prediction.evaluated_faces;
      return std::isfinite(sum);
    };
    for(const auto* face:incident) {
      std::array<Point,3> parent;unsigned a=3,b=3;
      for(unsigned k=0;k<3;++k) {
        const auto* p=state->Find(face->v[k]);if(!p)return checked();parent[k]=p->node.p;
        if(face->v[k]==edge[0])a=k;if(face->v[k]==edge[1])b=k;
      }
      if(a==3||b==3||!score(face->facet,parent,prediction.before))return checked();
      auto left=parent,right=parent;left[a]=midpoint.p;right[b]=midpoint.p;
      auto canonicalize=[&](std::array<Point,3>& triangle,unsigned replaced) {
        auto ids=face->v;ids[replaced]=midpoint.id;
        std::rotate(triangle.begin(),triangle.begin()+(std::min_element(ids.begin(),ids.end())-ids.begin()),triangle.end());
      };
      canonicalize(left,a);canonicalize(right,b);
      if(!score(face->facet,left,prediction.after)||!score(face->facet,right,prediction.after))return checked();
    }
    prediction.complete=true;
  }catch(const std::bad_alloc&){throw;}
   catch(const std::length_error&){throw;}
   catch(const std::invalid_argument&) {
    if(budget->work_exhausted||!budget->geometry_failure.empty())throw;
    return checked();
  }
  return checked();
}
Node PlanarReference::BindNewPoint(Node point,const std::set<Id>& incident,const Edge* edge)const {
  if(EntityGeometry()) {
    if(!parameter_view||!parameter_view->private_view||incident.empty()||!parameter_view->reservation)throw std::invalid_argument("Entity point insertion lacks a private geometry scope.");
    auto& budget=*parameter_view->reservation;const auto& state=*parameter_view->accepted;BoundaryPoint projected;std::string reason;
    // At an interior layer station the prescribed plane is authoritative regardless of the distance to the old triangulation.
    if (!edge) {
      const auto& planes = Affine();
      const Id first = *incident.begin();
      const auto plane = planes.find(first);
      if (plane != planes.end()) {
        const auto& target = plane->second;
        const auto same_plane = [&](Id facet) {
          const auto it = planes.find(facet);
          return it != planes.end() && it->second.identity == target.identity && it->second.version == target.version &&
                 state.Entity(facet) == state.Entity(first);
        };
        if (std::all_of(incident.begin(), incident.end(), same_plane) &&
            SU2NativeGeometry::AffineChart(target).ErrorBound(point.p) <= std::max(target.maximum_error, 1e-3)) {
          projected = state.ProjectAffinePoint(first, point);
          parameter_view->Insert(projected);
          return projected.node;
        }
      }
    }
    auto find=[&](Id id)->const BoundaryPoint& {const auto local=parameter_view->local.find(id);if(local!=parameter_view->local.end())return local->second;
      const auto* old=state.Find(id);if(!old)throw std::invalid_argument("Entity edge lost an endpoint association.");return *old;};
    const EdgeTrace* curve=nullptr;Edge key{};
    SU2NativeCAD::CADCurveSplit cad_split;
    std::optional<SeamInterval> seam;
    if(edge){key=*edge;std::sort(key.begin(),key.end());
      const auto local=parameter_view->coverage.traces.find(key);const auto accepted=state.Coverage().traces.find(key);
      curve=local!=parameter_view->coverage.traces.end()?&local->second:accepted!=state.Coverage().traces.end()?&accepted->second:nullptr;
      if (MixedRoleClasses(state.Mobility()) && incident.size() == 2 &&
          state.MixedSeamFaces(*incident.begin(), *incident.rbegin())) {
        const auto& bp0 = find(key[0]);
        const auto& bp1 = find(key[1]);
        if (state.CADAttachment() && state.CADAttachment()->model) {
          cad_split = SU2NativeCAD::ProjectCurveSplit(state, bp0, bp1, *incident.begin(), *incident.rbegin(), point);
          seam = cad_split.interval;
        }
        if (!seam && !SU2NativeGeometry::IsDirectSurfaceBinding(bp0.binding) &&
            !SU2NativeGeometry::IsDirectSurfaceBinding(bp1.binding)) {
          seam = state.Geometry().FrozenSeamInterval(bp0.binding, bp1.binding, state.Mobility());
        }
        if (!seam || !curve) RejectFrozenSeam();
      } else if (curve && state.Mobility().version == 2 && incident.size() == 2) {
        cad_split = SU2NativeCAD::ProjectCurveSplit(state, find(key[0]), find(key[1]), *incident.begin(),
                                                    *incident.rbegin(), point);
        seam = cad_split.interval;
      }
    }
    if(curve) {
      if (seam && seam->is_cad) {
        if (!cad_split.point) throw std::invalid_argument("CAD curve seam split projection failed.");
        projected = *cad_split.point;
      } else if (SU2NativeGeometry::IsCADBinding(find(key[0]).binding) ||
                 SU2NativeGeometry::IsCADBinding(find(key[1]).binding)) {
        throw std::invalid_argument("CAD feature cannot use a mapped split without a CAD interval.");
      } else if (!ProposeFeaturePoint(state.Geometry(), state.Mobility(), {*curve}, find(key[0]).node.p,
                                      find(key[1]).node.p, point, projected, budget, reason, seam ? &*seam : nullptr)) {
        throw std::invalid_argument(reason);
      }
    } else {
      std::vector<const BoundaryPoint*> associations;
      if(edge)associations={&find((*edge)[0]),&find((*edge)[1])};
      else {
        associations.reserve(3*parameter_view->surface.size());
        for(const auto& row:parameter_view->surface)if(state.Entity(row.second.facet)==state.Entity(*incident.begin()))
          for(Id id:row.second.v)associations.push_back(&find(id));
      }
      const auto direct = !edge ? associations.end() : std::find_if(associations.begin(), associations.end(), [](const auto* p) {
        return SU2NativeGeometry::IsAffinePlaneBinding(p->binding);
      });
      if (direct != associations.end()) {
        const auto plane = (*direct)->binding.feature;
        for (auto facet : incident)
          if (!Affine().count(facet) || state.Entity(facet) != state.Entity(plane))
            throw std::invalid_argument("Affine edge split crosses its prescribed plane.");
        projected = state.ProjectAffinePoint(plane, point);
      } else {
        const Id hint=CurrentEntityHint(state,*incident.begin(),point.p,associations);
        const auto previous=state.Geometry().FacetPoint(hint,.25,.25);
        const auto projection=ProjectEntitySurface(state,point.p,previous,hint,budget);projected={{point.id,projection.evaluation.point},projection.binding};
      }
    }
    if (!seam && !SU2NativeGeometry::IsDirectSurfaceBinding(projected.binding) &&
        state.Geometry().FrozenSeamPoint(projected.binding, state.Mobility())) RejectFrozenSeam();
    parameter_view->Insert(projected);return projected.node;
  }
  const auto binding=ProposedBinding(point.p,incident);point.p=parameter_view->accepted->Geometry().Realize(binding);
  parameter_view->Insert({point,binding});return point;
}
Node PlanarReference::BindMovedPoint(Id old,Node point,const std::set<Id>& incident)const {
  const auto local=parameter_view->local.find(old);const auto previous=local==parameter_view->local.end()?parameter_view->accepted->Find(old):&local->second;
  if(!previous)throw std::invalid_argument("Moved point has no accepted forward binding.");
  if(EntityGeometry()) {
    if(!parameter_view->private_view||!parameter_view->reservation)throw std::invalid_argument("Entity movement lacks a private geometry scope.");
    const auto& state=*parameter_view->accepted;auto& budget=*parameter_view->reservation;
    if (state.FrozenSeamPoint(old)) RejectFrozenSeam();
    if (SU2NativeGeometry::IsAffinePlaneBinding(previous->binding)) {
      const auto aff_proj = state.ProjectAffinePoint(previous->binding.feature, point);
      parameter_view->Insert(aff_proj);
      return aff_proj.node;
    }
    if (SU2NativeGeometry::IsCADBinding(previous->binding)) {
      if (previous->binding.dimension == 0)
        throw std::invalid_argument("Genuine CAD geometry corners cannot move off their prescribed vertex.");
      if (previous->binding.dimension == 1) {
        const auto& cad_att = state.CADAttachment();
        if (!cad_att || !cad_att->model) throw std::invalid_argument("CAD curve movement lacks active CAD model.");
        Point cp{};
        double ct = 0.0, cd = 0.0;
        if (!cad_att->model->ProjectOnSpecificEdgeParam(point.p, int(previous->binding.feature), cp, ct, cd))
          throw std::invalid_argument("CAD curve movement projection failed.");
        const BoundaryPoint cad_proj{{point.id, cp},
                                     {previous->binding.feature, SU2NativeGeometry::kCADBindingVersion, 1, ct, 0.0}};
        parameter_view->Insert(cad_proj);
        return cad_proj.node;
      }
    }
    const auto dimension=state.Geometry().MobilityDimension(previous->binding,state.Mobility());BoundaryPoint projected;std::string reason;
    if(!dimension)throw std::invalid_argument("Genuine geometry corners cannot move off their prescribed vertex.");
    if(dimension==1) {
      std::map<Edge,const EdgeTrace*> edges;for(const auto& row:parameter_view->coverage.traces)
        if(row.first[0]==old||row.first[1]==old)edges.emplace(row.first,&row.second);
      if(edges.size()!=2)throw std::invalid_argument("Curve movement requires its complete two-edge feature run.");
      std::vector<EdgeTrace> runs;std::array<Point,2> endpoints;unsigned k=0;
      for(const auto& row:edges){const Id neighbor=row.first[0]==old?row.first[1]:row.first[0];auto trace=*row.second;
        const bool reverse=k==0?row.first[0]==old:row.first[1]==old;if(reverse)trace=ReverseTrace(trace,budget);
        runs.push_back(std::move(trace));const auto found=parameter_view->local.find(neighbor);const auto* binding=found==parameter_view->local.end()?state.Find(neighbor):&found->second;
        if(!binding)throw std::invalid_argument("Curve movement lost its retained endpoint.");endpoints[k++]=binding->node.p;}
      if(!ProposeFeaturePoint(state.Geometry(),state.Mobility(),runs,endpoints[0],endpoints[1],point,projected,budget,reason))throw std::invalid_argument(reason);
    } else {
      Id hint=UINT64_MAX;state.Geometry().ForFacets(previous->binding,[&](Id side){for(Id face:incident)if(state.Entity(side)==state.Entity(face))hint=std::min(hint,side);});
      if(hint==UINT64_MAX)throw std::invalid_argument("Smooth movement lost its physical geometry entity.");
      const auto projection=ProjectEntitySurface(state,point.p,previous->binding,hint,budget);projected={{point.id,projection.evaluation.point},projection.binding};
    }
    if (!SU2NativeGeometry::IsDirectSurfaceBinding(projected.binding) &&
        state.Geometry().FrozenSeamPoint(projected.binding, state.Mobility())) RejectFrozenSeam();
    parameter_view->Insert(projected);return projected.node;
  }
  const auto binding=ProposedBinding(point.p,incident,&previous->binding);point.p=parameter_view->accepted->Geometry().Realize(binding);
  parameter_view->Insert({point,binding});return point;
}
bool PlanarReference::ContractionAllowed(Id removed,Id retained)const {
  if(!Mobility())return true;
  parameter_view->Check();const auto& state=*Parameters();
  const auto find=[&](Id id){const auto it=parameter_view->local.find(id);
    return it==parameter_view->local.end()?state.Find(id):&it->second;};
  const auto* from=find(removed);
  if(!from)return true;
  const auto* to=find(retained);if(!to)return false;
  SU2NativeGeometry::NativeMappedGeometryBackend3D backend(state.Authority(),state.Mobility());
  auto* reservation=AtlasReservation();
  if(!reservation)throw std::invalid_argument("Curved contraction requires an admitted atlas reservation.");
  auto& budget=*reservation;
  bool allowed=false;std::string reason;
  if(!backend.ContractionAllowed(from->binding,to->binding,allowed,budget,reason))throw std::invalid_argument(reason);
  return allowed;
}
bool PlanarReference::ParameterContains(Id facet,Point p)const {
  const auto q=Parameter(p);const auto& g=parameter_view->accepted->Geometry();
  const auto& state=*parameter_view->accepted;
  if(q && SU2NativeGeometry::IsAffinePlaneBinding(q->binding)) {
    return g.Reference().Affine().count(facet) != 0 &&
           state.Entity(q->binding.feature) == state.Entity(facet) &&
           BindingAdmissible(state.Authority(), state.CADAttachment(), q->binding, p, false, state.GeometryTolerance());
  }
  if(q && SU2NativeGeometry::IsCADBinding(q->binding)) {
    return CADFeatureEndpointValid(state.Authority(), state.CADAttachment(), state.GeometryTolerance(), facet, *q);
  }
  if(EntityGeometry()) {if(!q||!g.Admissible(q->binding,p))return false;bool incident=false;
    g.ForFacets(q->binding,[&](Id side){incident=incident||state.Entity(side)==state.Entity(facet);});return incident;}
  return q&&g.Supports(facet,q->binding)&&g.Admissible(q->binding,p);
}
bool PlanarReference::EntityGeometry()const{return parameter_view&&parameter_view->accepted->EntityGeometry();}
bool PlanarReference::ParameterContainsFace(Id facet,const std::array<Point,3>& p,KernelStats* stats)const {
  std::array<SU2NativeGeometry::SurfaceBinding,3> b;std::array<bool,3> pending{};SurfaceFace face;face.facet=facet;
  for(unsigned k=0;k<3;++k){const auto q=Parameter(p[k]);if(!q)return false;b[k]=q->binding;face.v[k]=q->node.id;
    const auto found=parameter_view->pending.find(PointKey(p[k]));pending[k]=found!=parameter_view->pending.end()&&q==&found->second;}
  const auto& g=parameter_view->accepted->Geometry();
  std::array<BoundaryPoint,3> points;for(unsigned k=0;k<3;++k)points[k]=*Parameter(p[k]);
  if(HasAcceptedFaceCertificate(face,points,BoundaryCoverage{}))return true;
  if(EntityGeometry()) return parameter_view->accepted->ContainsEntityFace(facet,points);
  if(!AtlasActive(*parameter_view->accepted)&&!parameter_view->private_view&&parameter_view->local.empty()&&parameter_view->pending.empty()&&
      parameter_view->surface.empty()&&parameter_view->coverage.faces.empty()&&parameter_view->coverage.traces.empty()) {
    const auto found=parameter_view->accepted->Surface().find(FaceKey(face.v));
    if(found!=parameter_view->accepted->Surface().end()&&found->second.v==FaceOrder(face.v)&&found->second.facet==facet)return true;
  }
  if(!AtlasActive(*parameter_view->accepted)&&parameter_view->coverage.faces.empty()&&parameter_view->coverage.traces.empty())return g.ContainsFace(facet,b,p,stats);
  if(!parameter_view->reservation)return false;auto& budget=*parameter_view->reservation;std::string reason;FaceCoverage cover;std::array<EdgeTrace,3> traces;
  const bool transient=std::any_of(pending.begin(),pending.end(),[](bool p){return p;});
  if(transient) {
    // A projection probe has associations but no publishable mesh face identity.
    if(!g.ResolveSingleChart(facet,b,cover,budget,reason)||!g.CoverageTraces(cover,traces,budget,reason))return false;
  } else if(!ResolveCoverage(face,cover,budget,reason))return false;
  try {
    for(unsigned k=0;k<3;++k){Edge edge{face.v[k],face.v[(k+1)%3]};
      if(pending[k]||pending[(k+1)%3])continue;
      if(!ResolveTrace(edge,face,traces[k],budget,reason))return false;if(edge[0]>edge[1])traces[k]=ReverseTrace(traces[k],budget);}
    CheckPolicyCoverage(facet,cover,parameter_view->accepted->Mobility(),g,budget,reason);
  }catch(const std::exception&){return false;}
  return g.ValidateCoverage(facet,b,p,cover,traces,budget,reason);
}
bool PlanarReference::ParameterFindFace(int marker,const std::array<Point,3>& p,Id& facet,KernelStats* stats)const {
  std::array<const BoundaryPoint*,3> b{};for(unsigned k=0;k<3;++k){b[k]=Parameter(p[k]);if(!b[k])return false;}
  Face face{b[0]->node.id,b[1]->node.id,b[2]->node.id};const auto key=FaceKey(face);
  const auto local=parameter_view->surface.find(key);const auto accepted=parameter_view->accepted->Surface().find(key);
  const auto known=local!=parameter_view->surface.end()?&local->second:accepted!=parameter_view->accepted->Surface().end()?&accepted->second:nullptr;
  if(known&&known->v==FaceOrder(face)&&Get(known->facet).marker==marker&&ParameterContainsFace(known->facet,p,stats)){facet=known->facet;return true;}
  const BoundaryPoint* chosen = nullptr;
  for (const auto* point : b) {
    const auto& binding = point->binding;
    if (SU2NativeGeometry::IsAffinePlaneBinding(binding)) {
      if (Get(binding.feature).marker == marker && ParameterContainsFace(binding.feature, p, stats)) {
        facet = binding.feature;
        return true;
      }
    } else if (!SU2NativeGeometry::IsCADBinding(binding) &&
               (!chosen || binding.dimension > chosen->binding.dimension)) {
      chosen = point;
    }
  }
  if (!chosen) return false;
  std::vector<Id> candidates;parameter_view->accepted->Geometry().ForFacets(chosen->binding,[&](Id id){if(Get(id).marker==marker)candidates.push_back(parameter_view->accepted->Geometry().Canonical(id));});
  std::sort(candidates.begin(),candidates.end());candidates.erase(std::unique(candidates.begin(),candidates.end()),candidates.end());
  for(Id id:candidates)if(ParameterContainsFace(id,p,stats)){facet=id;return true;}return false;
}
Point PlanarReference::ParameterProject(Id facet,Point p)const {
  if(ParameterContains(facet,p))return p;
  const auto binding=ProposedBinding(p,{facet});const auto q=parameter_view->accepted->Geometry().Realize(binding);
  parameter_view->pending[PointKey(q)]={{UINT64_MAX,q},binding};parameter_view->Bound();return q;
}
bool PlanarReference::ParameterOnEdge(Id facet,Point a,Point b,Point p,KernelStats* stats)const {
  if(!(ParameterContains(facet,a)&&ParameterContains(facet,b)&&ParameterContains(facet,p)))return false;
  const auto& g=parameter_view->accepted->Geometry();
  if(g.ReferenceComponents())return ContainsSegment(facet,a,b,stats)&&ParametricOnProjectedSegment(g.Ideal(Parameter(a)->binding),g.Ideal(Parameter(b)->binding),g.Ideal(Parameter(p)->binding),g.ComponentAxis(facet),stats);
  return ParametricOnSegment(g.Ideal(Parameter(a)->binding),g.Ideal(Parameter(b)->binding),g.Ideal(Parameter(p)->binding),stats);
}
double PlanarReference::ParameterError(Id facet,const std::array<Point,3>& p,SurfaceQueryNeed need)const {
  if(parameter_view->reservation)parameter_view->reservation->CheckTime();
  double maximum=0;const auto& g=parameter_view->accepted->Geometry();std::array<SU2NativeGeometry::SurfaceBinding,3> binding;
  for(unsigned k=0;k<3;++k){const auto b=Parameter(p[k]);if(!b)throw std::invalid_argument("Unbound mapped surface error query.");binding[k]=b->binding;
    const auto plane=Affine().find(facet);if(plane!=Affine().end())maximum=std::max(maximum,SU2NativeGeometry::AffineChart(plane->second).ErrorBound(p[k]));}
  if (EntityGeometry()) {
    namespace cert = ::SU2Native3D::geometry_certificates;
    const auto& state = *parameter_view->accepted;
    auto* budget = parameter_view->reservation;
    auto* certificates = cert::active;
    const auto legacy = [&] { return state.EntityFaceError(facet, binding, p, budget, need, maximum); };
    if (!certificates || !certificates->eligible) return legacy();
    if (cert::reader_tolerance) {
      const double tolerance = need.marker_tolerance && active_marker_tolerance ?
          active_marker_tolerance->Marker(Get(facet).marker) : *cert::reader_tolerance;
      const auto key = cert::FaceKey(state, facet, binding, p);
      const auto* hit = certificates->SameStage(state) && cert::Bits(tolerance) == key.face[5]
          ? certificates->Find(key) : nullptr;
      const bool may_skip = hit && std::isfinite(maximum) && maximum <= tolerance;
      if (certificates->timings) {
        ++certificates->counts.calls;
        if (hit) {
          ++certificates->counts.hit;
          ++certificates->counts.origins.at(size_t(hit->origin));
        } else {
          ++certificates->counts.miss;
        }
      }
      if (may_skip && certificates->probe == 0) {
        if (budget) budget->CheckTime();
        return maximum;
      }
      const bool time_skip = may_skip && certificates->timings;
      const auto start = time_skip ? cert::Clock::now() : cert::Clock::time_point{};
      const auto value = legacy();
      if (time_skip) {
        certificates->counts.skip_seconds += std::chrono::duration<double>(cert::Clock::now() - start).count();
        ++certificates->counts.skips;
      }
      if (hit && certificates->probe == 6 && certificates->timings && !(std::isfinite(value) && value <= tolerance))
        certificates->Disagree(key, value, hit->origin);
      return value;
    }
    const auto value = legacy();
    if (cert::collect_commit && budget && certificates->SameStage(state)) {
      const double limit = active_marker_tolerance ? active_marker_tolerance->Marker(Get(facet).marker) :
                                                     state.GeometryTolerance();
      if ((need.marker_tolerance || limit == state.GeometryTolerance()) && cert::Qualified(value, limit))
        certificates->Push(certificates->trial, {cert::FaceKey(state, facet, binding, p), cert::Origin::Commit},
                           transfer_memory::Add(budget->caller_bytes, certificates->Bytes() - certificates->atlas_charged_bytes),
                           budget->maximum_bytes);
    }
    return value;
  }
  if(!AtlasActive(*parameter_view->accepted)&&parameter_view->coverage.faces.empty()&&parameter_view->coverage.traces.empty())return std::max(maximum,g.SurfaceError(facet,binding,p));
  SurfaceFace face;face.facet=facet;bool transient=false;
  for(unsigned k=0;k<3;++k){const auto* point=Parameter(p[k]);face.v[k]=point->node.id;
    const auto found=parameter_view->pending.find(PointKey(p[k]));transient=transient||(found!=parameter_view->pending.end()&&point==&found->second);}
  if(!parameter_view->reservation)throw std::invalid_argument("Mapped atlas error query lacks admitted geometry work.");
  auto& budget=*parameter_view->reservation;std::string reason;FaceCoverage cover;
  // Projection probes have forward bindings, not published mesh identities or face records.
  const bool resolved=transient?g.ResolveSingleChart(facet,binding,cover,budget,reason):ResolveCoverage(face,cover,budget,reason);
  if(!resolved)throw std::invalid_argument(reason);
  CheckPolicyCoverage(facet,cover,parameter_view->accepted->Mobility(),g,budget,reason);
  return std::max(maximum,g.SurfaceError(cover,p,budget));
}
size_t PlanarReference::ParameterOverlayBytes()const {
  return parameter_view?transfer_memory::Add(sizeof(*this),parameter_view->OverlayBytes()):0;
}
size_t PlanarReference::ParameterWorkspaceBytes()const {
  if(!parameter_view)return 0;
  return transfer_memory::Add(parameter_view->OverlayBytes(),parameter_view->private_view?0:parameter_view->accepted->ResidentBytes(),
      parameter_view->private_view?0:parameter_view->accepted->Geometry().ResidentBytes(),
      parameter_view->accepted->Geometry().CurvedQueryWorkspaceBytes(SU2NativeGeometry::MappedFacetReference::ClearanceWork));
}
std::shared_ptr<const PlanarReference> PromoteFacetedReference(std::shared_ptr<const PlanarReference> reference,
    const std::vector<Facet>& facets,double relative_error,double& declared_error,size_t ceiling) {
  if(!reference||facets.empty())throw std::invalid_argument("Native3D faceted promotion needs a reference and its facets.");
  if(!(relative_error>0)||!std::isfinite(relative_error))throw std::invalid_argument("Native3D faceted promotion error must be finite and positive.");
  long double scale=0;
  for(const auto& f:facets)for(const auto& x:f.v)scale=std::max({scale,std::abs((long double)x.p.x),std::abs((long double)x.p.y),std::abs((long double)x.p.z)});
  declared_error=double(relative_error*std::max(1.L,scale));
  std::map<Id,double> errors;for(const auto& f:facets)errors.emplace(f.id,declared_error);
  auto authority=std::make_shared<SU2NativeGeometry::MappedFacetReference>(reference,errors,7,ceiling,true);
  BoundaryPoints points;std::vector<SurfaceFace> skin;
  for(const auto& f:facets){skin.push_back({{f.v[0].id,f.v[1].id,f.v[2].id},f.id});for(const auto& x:f.v)points.emplace(x.id,BoundaryPoint{x,authority->Vertex(x.id)});}
  return PlanarReference::WithParameters(reference,std::make_shared<BoundaryParameterState>(authority,points,skin,1,ceiling));
}
std::shared_ptr<const PlanarReference> FitPlanarMarkers(std::shared_ptr<const PlanarReference> reference,
    const std::vector<Facet>& facets,const std::set<int>& planar_markers,double relative_tolerance,size_t& fitted,size_t ceiling) {
  fitted=0;
  if(!reference||facets.empty()||planar_markers.empty())return reference;
  if(!(relative_tolerance>0)||!std::isfinite(relative_tolerance))throw std::invalid_argument("Native3D planar marker fit tolerance must be finite and positive.");
  if(reference->Mapped()||!reference->Analytic().empty()||!reference->Affine().empty())return reference;  // plain faceted only
  long double scale=0;
  for(const auto& f:facets)for(const auto& x:f.v)scale=std::max({scale,std::abs((long double)x.p.x),std::abs((long double)x.p.y),std::abs((long double)x.p.z)});
  const double tolerance=double(relative_tolerance*std::max(1.L,scale));
  // connected components (shared vertices) of the facets of each planar marker; disconnected bodies stay separate
  std::map<Id,size_t> parent;std::function<size_t(size_t)> root=[&](size_t a){while(parent.at(a)!=a)a=parent[a]=parent.at(parent.at(a));return a;};
  std::map<std::pair<int,Id>,std::vector<size_t>> byVertex;
  for(size_t i=0;i<facets.size();++i)if(planar_markers.count(facets[i].marker)){parent[i]=i;for(const auto& x:facets[i].v)byVertex[{facets[i].marker,x.id}].push_back(i);}
  for(const auto& row:byVertex)for(size_t k=1;k<row.second.size();++k){const size_t a=root(row.second[0]),b=root(row.second[k]);if(a!=b)parent[b]=a;}
  std::map<size_t,std::vector<size_t>> components;for(const auto& p:parent)components[root(p.first)].push_back(p.first);
  std::map<Id,SU2NativeGeometry::AffineAuthority> planes;Id identity=0x5D17000000000000ULL;
  for(const auto& c:components) {
    // area-weighted normal (consistently oriented skin facets) and vertex centroid, long double
    long double nx=0,ny=0,nz=0,ox=0,oy=0,oz=0;std::map<Id,Point> vertices;
    for(size_t i:c.second){const auto& f=facets[i];
      const long double ux=(long double)f.v[1].p.x-f.v[0].p.x,uy=(long double)f.v[1].p.y-f.v[0].p.y,uz=(long double)f.v[1].p.z-f.v[0].p.z;
      const long double vx=(long double)f.v[2].p.x-f.v[0].p.x,vy=(long double)f.v[2].p.y-f.v[0].p.y,vz=(long double)f.v[2].p.z-f.v[0].p.z;
      nx+=uy*vz-uz*vy;ny+=uz*vx-ux*vz;nz+=ux*vy-uy*vx;for(const auto& x:f.v)vertices.emplace(x.id,x.p);}
    const long double length=std::sqrt(nx*nx+ny*ny+nz*nz);if(!(length>0)||vertices.empty())continue;
    for(const auto& v:vertices){ox+=v.second.x;oy+=v.second.y;oz+=v.second.z;}
    const long double n=vertices.size();
    SU2NativeGeometry::AffineAuthority a;a.identity=identity++;a.version=1;a.dimension=3;
    a.origin={double(ox/n),double(oy/n),double(oz/n)};a.normal={double(nx/length),double(ny/length),double(nz/length)};a.maximum_error=tolerance;
    bool within=true;
    try{const SU2NativeGeometry::AffineChart chart(a);for(const auto& v:vertices)within=within&&chart.ErrorBound(v.second)<=tolerance;}
    catch(const std::exception&){within=false;}
    if(!within)continue;  // a curved or kinked marker patch keeps its exact faceted authority
    for(size_t i:c.second)planes.emplace(facets[i].id,a);
    ++fitted;
  }
  if(planes.empty())return reference;
  return std::make_shared<PlanarReference>(facets,ceiling,std::map<Id,AnalyticSurface>{},planes);
}
} // namespace SU2Native3D
