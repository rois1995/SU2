namespace study {
struct IndexedLayer {
  struct Vertex {
    Node node;
    Tensor metric;
  };
  struct Tet {
    Id id;
    std::array<uint32_t,4> v{};
    uint32_t triangle;
    uint32_t layer;
  };
  static_assert(sizeof(Vertex)==80 && sizeof(Tet)==32);
  std::vector<Vertex> nodes;
  std::vector<Tet> cells;
  std::unordered_map<Id,uint32_t> slot;
  Id last = 0;

  bool Add(const OwnedCell& row,const BLExtrudedTet& et,Id base) {
    if (row.cell.id<=last || row.cell.id!=et.cell.id || row.version || !row.sensor_present)
      throw std::logic_error("Invalid protected row");
    last=row.cell.id;
    if (et.layer_id<=1) return false;
    for (unsigned j=0;j<4;j++)
      if (row.physical[j].present || row.cell.v[j].id<=base) return false;

    Tet cell{row.cell.id,{},et.wall_tri,et.layer_id};
    for (unsigned j=0;j<4;j++) {
      const auto& node=row.cell.v[j];
      if (nodes.size()>=UINT32_MAX) throw std::overflow_error("Layer index");
      const auto it=slot.emplace(node.id,uint32_t(nodes.size()));
      cell.v[j]=it.first->second;
      const Vertex v{node,row.sensor[j]};
      if (it.second) nodes.push_back(v);
      else if (std::memcmp(&v,&nodes[cell.v[j]],sizeof(Vertex)))
        throw std::logic_error("Coordinate or sensor mismatch on layer point");
    }
    cells.push_back(cell);
    return true;
  }

  template<class T>
  static void Save(int rank,const char* stem,const std::vector<T>& data) {
    std::ofstream out(std::string(stem)+"-"+std::to_string(rank)+".bin",std::ios::binary);
    out.exceptions(std::ios::failbit|std::ios::badbit);
    out.write(reinterpret_cast<const char*>(data.data()),data.size()*sizeof(T));
    out.close();
  }
};
thread_local IndexedLayer interior;
}  // namespace study
