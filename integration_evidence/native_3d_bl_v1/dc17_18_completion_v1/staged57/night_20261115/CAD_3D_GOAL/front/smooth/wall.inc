// Bind the differential data to the exact ordered pre-BL surface and altitudes.
// This private file uses the ABI of the pinned study binary, like the growth probes.
{
  std::fstream file;
  file.exceptions(std::ios::badbit | std::ios::failbit);
  file.open(frame_path, std::ios::binary | (restore_frame ? std::ios::in : std::ios::out|std::ios::trunc));
  const auto transfer = [&](auto& data, bool fixed) {
    using Element = typename std::decay_t<decltype(data)>::value_type;
    static_assert(std::is_trivially_copyable_v<Element>);
    const uint64_t count=data.size();
    const auto bytes=std::streamsize(sizeof(Element)*count);
    if (!restore_frame) {
      file.write(reinterpret_cast<const char*>(&count),sizeof(count));
      if (count) file.write(reinterpret_cast<const char*>(data.data()),bytes);
      return;
    }
    uint64_t saved;
    file.read(reinterpret_cast<char*>(&saved),sizeof(saved));
    if (saved!=count) throw std::runtime_error("Mismatched wall frame size");
    if (!count) return;
    std::vector<Element> tmp(count);
    file.read(reinterpret_cast<char*>(tmp.data()),bytes);
    if (!fixed) {
      if constexpr (!std::is_const_v<std::remove_reference_t<decltype(data)>>) {
        data.swap(tmp);
        return;
      }
    }
    if (std::memcmp(data.data(),tmp.data(),bytes)) throw std::runtime_error("Wrong pre-BL surface or altitudes");
  };
  const std::array<uint64_t,1> format{{0x314d524646324753ULL}};
  transfer(format,true);
  transfer(wall.vertex_ids,true);
  transfer(wall.coords,true);
  transfer(wall.triangles,true);
  transfer(wall.tri_spec,true);
  transfer(altitudes,true);
  transfer(wall.cad_has_diff,true);
  transfer(wall.plane_normal,false);
  transfer(wall.cad_normal,false);
  transfer(wall.cad_k1,false);
  transfer(wall.cad_k2,false);
  if (restore_frame && file.peek()!=std::char_traits<char>::eof())
    throw std::runtime_error("Unexpected wall frame payload");
  file.close();
}
