// Use the same gate calculation as the independent motion study, with displacement disabled.
#include "tangent.cpp"
#include <cstdint>

using Pair = std::array<int,2>;
using Row = std::array<int,6>;

extern "C" int templates_for_stars(int n, const V* x, const Tet* cells, const M* field,
                                    const int* parents, const Row* rows, const Pair* ends,
                                    const int* start, const V* points, const double* fractions, uint64_t* tables) {
  std::vector<V> coords;
  std::vector<M> values;
  std::vector<Tet> parts;
  for (int i=0;i<n;++i) {
    const auto parent=parents[i];
    const Tet& t=cells[parent];
    const auto f=field+4*parent;
    coords.clear();
    values.clear();
    for (int j=0;j<4;++j) {
      coords.push_back(x[t[j]]);
      values.push_back(f[j]);
    }
    int a[6],b[6],off[7],degree=0;
    for (int edge:rows[i]) {
      if (edge<0) break;
      const int u=std::find(t.begin(),t.end(),ends[edge][0])-t.begin();
      const int v=std::find(t.begin(),t.end(),ends[edge][1])-t.begin();
      if (u==4 || v==4 || !(start[edge]<start[edge+1])) return 1;
      a[degree]=u;
      b[degree]=v;
      off[degree++]=int(coords.size());
      for (int k=start[edge];k<start[edge+1];++k) {
        coords.push_back(points[k]);
        M m{};
        for (int j=0;j<6;++j) m[j]=(1-fractions[k])*f[u][j]+fractions[k]*f[v][j];
        values.push_back(m);
      }
    }
    off[degree]=int(coords.size());
    uint64_t allowed=1;
    for (int mask=1;mask<(1<<degree);++mask) {
      parts.assign(1,Tet{0,1,2,3});
      for (int j=0;j<degree;++j) {
        if (!(mask&(1<<j))) continue;
        int left=a[j];
        for (int k=off[j];k<off[j+1];++k) {
          const auto old=parts.size();
          for (size_t s=0;s<old;++s) {
            Tet child=parts[s];
            const auto u=std::find(child.begin(),child.end(),left);
            const auto v=std::find(child.begin(),child.end(),b[j]);
            if (u==child.end() || v==child.end()) continue;
            parts[s][v-child.begin()]=k;
            *u=k;
            parts.push_back(child);
          }
          if (parts.size()==old) return 2;
          left=k;
        }
      }
      bool valid=true;
      for (const auto& cell:parts) {
        const M m[]={values[cell[0]],values[cell[1]],values[cell[2]],values[cell[3]]};
        Loss loss;
        if (!score(coords.data(),cell,m,-1,loss) || loss.sum>0) {
          valid=false;
          break;
        }
      }
      if (valid) allowed|=uint64_t(1)<<mask;
    }
    tables[i]=allowed;
  }
  return 0;
}
