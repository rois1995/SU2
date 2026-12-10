/*!
 * \file CNativeDistributed2D.hpp
 * \brief Scalar serialization and incidence discovery for synchronous native 2D transactions.
 * \version 8.5.0 "Harrier"
 * Copyright 2012-2026, SU2 Contributors (cf. AUTHORS.md)
 * SU2 is free software under the GNU Lesser General Public License, version 2.1 or later.
 */

#pragma once

#include "CNativeTimerTree3D.hpp"
#include "CNativeBoundary2D.hpp"
#include "CDistributedSearch.hpp"
#include "CTransferMemory.hpp"
#include "../parallelization/CPassiveComm.hpp"

namespace SU2NativeBoundary2D {

template <class T>
struct IsArray : std::false_type {};
template <class T, size_t N>
struct IsArray<std::array<T, N>> : std::true_type {};

/*--- The same field walk measures, encodes and decodes a record. Numeric fields use scalar bytes, never struct
 *    padding. Endianness follows existing CPassiveComm packing conventions. MPI ranks run matching protocols. ---*/
class RecordStream {
 public:
  RecordStream() = default;  // Measurement only.
  explicit RecordStream(std::vector<char>& bytes) : output(&bytes) {}
  explicit RecordStream(const std::vector<char>& bytes) : input(&bytes) {}
  size_t Size() const { return position; }
  bool End() const { return input && position == input->size(); }
  template <class... T>
  void operator()(T&... value) {
    (Field(value), ...);
  }

 private:
  std::vector<char>* output = nullptr;
  const std::vector<char>* input = nullptr;
  size_t position = 0;
  template <class T>
  void Field(T& value) {
    if constexpr (IsArray<T>::value) {
      for (auto& entry : value) Field(entry);
    } else if constexpr (std::is_arithmetic<T>::value) {
      static_assert(std::is_integral<T>::value || std::is_same<T, double>::value,
                    "Native wire scalars are integers/doubles.");
      static_assert(sizeof(T) <= 8, "Unsupported native integer width.");
      uint64_t bits = 0;
      if (!input) {
        if constexpr (std::is_same<T, double>::value)
          std::memcpy(&bits, &value, 8);
        else
          bits = static_cast<uint64_t>(value);
      }
      if (output) {
        const auto first = output->size();
        output->resize(first + 8);
        std::memcpy(output->data() + first, &bits, 8);
      }
      if (input) {
        if (position > input->size() || input->size() - position < 8)
          throw std::runtime_error("Truncated native record.");
        std::memcpy(&bits, input->data() + position, 8);
        if constexpr (std::is_same<T, double>::value)
          std::memcpy(&value, &bits, 8);
        else if constexpr (std::is_signed<T>::value) {
          const int64_t decoded =
              bits <= uint64_t(INT64_MAX) ? static_cast<int64_t>(bits) : -1 - static_cast<int64_t>(UINT64_MAX - bits);
          if (decoded < std::numeric_limits<T>::min() || decoded > std::numeric_limits<T>::max())
            throw std::runtime_error("Native signed field out of range.");
          value = static_cast<T>(decoded);
        } else {
          if (bits > std::numeric_limits<T>::max()) throw std::runtime_error("Native unsigned field out of range.");
          value = static_cast<T>(bits);
        }
      }
      position += 8;
    } else
      value.Fields(*this);
  }
};

class World {
 public:
  const CPassiveComm::Communicator comm;
  const int rank, size;
  explicit World(CPassiveComm::Communicator c = SU2_MPI::GetComm())
      : comm(c), rank(CPassiveComm::Rank(c)), size(CPassiveComm::Size(c)) {}
  CElectedFailure elect(const CLocalFailure& local) const {
    SU2NativeTiming3D::Scope communication_timer(SU2NativeTiming3D::Operation::Communication);
    const auto started = seconds();
    const auto result = ElectFailure(local, comm);
    election_collective_seconds += seconds() - started;
    ++election_collective_calls;
    return result;
  }
  void Fail(const CLocalFailure& local, const std::string& function) const {
    const auto elected = elect(local);
    if (!elected.any) return;
    if (comm == SU2_MPI::GetComm()) SU2_MPI::Error(elected.message, function);
    // Only an elected group failure can unwind collectively back to the CFD
    // ranks. Never enter SU2's global fatal-error protocol inside this subset.
    throw elected;
  }
  size_t bytes_sent = 0, max_exchange_bytes = 0;
  size_t max_exchange_work_bytes = 0;
  double collective_seconds = 0;
  uint64_t collective_calls = 0;
  mutable double election_collective_seconds = 0;
  mutable uint64_t election_collective_calls = 0;
  int sum(int value) { return Reduce(value, CPassiveComm::Op::SUM); }
  int maximum(int value) { return Reduce(value, CPassiveComm::Op::MAX); }
  /*! Typed collective for certificate values; existing boolean callers retain their int conversion. */
  template <class T> T reduce(T value, CPassiveComm::Op op) { return Reduce(value, op); }
  double seconds() const { return SU2_MPI::Wtime(); }

  template <class T>
  std::vector<T> exchange(const std::vector<std::vector<T>>& to, bool* admitted = nullptr, size_t ceiling = SIZE_MAX,
                          size_t baseline = 0) {
    SU2NativeTiming3D::Scope communication_timer(SU2NativeTiming3D::Operation::Communication);
    CLocalFailure failure;
    if (to.size() != static_cast<size_t>(size)) failure.Set(1, 0, "Invalid native peer buckets.");
    Fail(failure, CURRENT_FUNCTION);
    T example{};
    RecordStream measure;
    measure(example);
    const auto recordBytes = measure.Size();
    std::vector<size_t> sendBytes(size), recvBytes;
    size_t total = 0;
    for (int r = 0; r < size; ++r) {
      if (to[r].size() > SIZE_MAX / recordBytes || total > SIZE_MAX - to[r].size() * recordBytes)
        failure.Set(1, r, "Native message size overflow.");
      else {
        sendBytes[r] = to[r].size() * recordBytes;
        total += sendBytes[r];
      }
    }
    Fail(failure, CURRENT_FUNCTION);
    // Exchange lengths before packing/import. The bound includes bucket capacities, result records,
    // packed bytes, all transport temporaries and live round buffers. Other caller storage belongs in
    // baseline. Reuse the transfer's requested-byte model; allocator bookkeeping/RSS is not this quantity.
    std::vector<uint64_t> counts(sendBytes.begin(), sendBytes.end()), incoming(size);
    const auto countStarted = seconds();
    CPassiveComm::Alltoall(counts.data(), incoming.data(), sizeof(uint64_t), comm);
    collective_seconds += seconds() - countStarted;
    ++collective_calls;
    size_t receivedTotal = 0;
    for (const auto count : incoming) {
      if (count > SIZE_MAX || receivedTotal > SIZE_MAX - static_cast<size_t>(count))
        failure.Set(1, 0, "Native receive size overflow.");
      else
        receivedTotal += static_cast<size_t>(count);
    }
    Fail(failure, CURRENT_FUNCTION);
    const auto retained = transfer_memory::Add(baseline, transfer_memory::Bytes(to), transfer_memory::Mul(32, size));
    const auto peak = transfer_memory::Add(
        retained, total, receivedTotal,
        std::max(transfer_memory::Mul(receivedTotal / recordBytes, sizeof(T)),
                 transfer_memory::Add(transfer_memory::TransportBytes(size),
                                      transfer_memory::Staging(CPassiveComm::GetRoundBytes(), total - sendBytes[rank],
                                                               receivedTotal - incoming[rank]))));
    max_exchange_work_bytes = std::max(max_exchange_work_bytes, peak);
    const bool accepted = !maximum(peak > ceiling);
    if (admitted) *admitted = accepted;
    if (!accepted) {
      if (!admitted) failure.Set(1, 0, "Native exchange exceeds its working-buffer ceiling.");
      Fail(failure, CURRENT_FUNCTION);
      return {};
    }
    std::vector<char> bytes;
    bytes.reserve(total);
    RecordStream encoder(bytes);
    for (const auto& bucket : to)
      for (auto value : bucket) encoder(value);
    const auto started = seconds();
    const auto received = CPassiveComm::AlltoallvRounds(bytes.data(), sendBytes, recvBytes, comm);
    collective_seconds += seconds() - started;
    ++collective_calls;
    bytes_sent += bytes.size();
    max_exchange_bytes = std::max(max_exchange_bytes, bytes.size() + received.size());
    if (received.size() % recordBytes) failure.Set(1, 0, "Partial native record received.");
    Fail(failure, CURRENT_FUNCTION);
    std::vector<T> result;
    result.reserve(received.size() / recordBytes);
    RecordStream decoder(received);
    while (!decoder.End()) {
      T value{};
      decoder(value);
      result.push_back(value);
    }
    return result;
  }
  /*! Default bound of exchange_bounded: remote record bytes one rank sends (and receives) in one round. */
  static constexpr size_t BoundedRoundBytes = size_t(16) << 20;

  /*! MEM1: the records of exchange(), in the same order and with the same values, but the wire bytes travel in
   *  bounded rounds. exchange() holds the caller's buckets, one packed copy of every outgoing record, one copy of
   *  every received byte and the decoded result at the same time; here only the buckets, the result and the buffers
   *  of one round (at most round_bytes of remote records, plus one record per peer) are live.
   *  Same protocol as exchange(): the same failure elections, the same admission vote and the same communication
   *  timer scopes, so the timer calls are equal; the collective counters also count the round agreement and one
   *  transport call per round. bytes_sent and max_exchange_bytes count the same record bytes as exchange();
   *  max_exchange_work_bytes records this exchange's own (smaller) peak model. */
  template <class T>
  std::vector<T> exchange_bounded(const std::vector<std::vector<T>>& to, bool* admitted = nullptr,
                                  size_t ceiling = SIZE_MAX, size_t baseline = 0,
                                  size_t round_bytes = BoundedRoundBytes) {
    SU2NativeTiming3D::Scope communication_timer(SU2NativeTiming3D::Operation::Communication);
    CLocalFailure failure;
    if (to.size() != static_cast<size_t>(size)) failure.Set(1, 0, "Invalid native peer buckets.");
    Fail(failure, CURRENT_FUNCTION);
    const auto recordBytes = RecordBytes<T>();
    std::vector<size_t> sendBytes(size);
    size_t total = 0;
    for (int r = 0; r < size; ++r) {
      if (to[r].size() > SIZE_MAX / recordBytes || total > SIZE_MAX - to[r].size() * recordBytes)
        failure.Set(1, r, "Native message size overflow.");
      else {
        sendBytes[r] = to[r].size() * recordBytes;
        total += sendBytes[r];
      }
    }
    Fail(failure, CURRENT_FUNCTION);
    std::vector<uint64_t> counts(sendBytes.begin(), sendBytes.end()), incoming(size);
    const auto countStarted = seconds();
    CPassiveComm::Alltoall(counts.data(), incoming.data(), sizeof(uint64_t), comm);
    collective_seconds += seconds() - countStarted;
    ++collective_calls;
    size_t receivedTotal = 0;
    for (const auto count : incoming) {
      if (count > SIZE_MAX || receivedTotal > SIZE_MAX - static_cast<size_t>(count))
        failure.Set(1, 0, "Native receive size overflow.");
      else
        receivedTotal += static_cast<size_t>(count);
    }
    Fail(failure, CURRENT_FUNCTION);
    // Every rank encodes the same record type, so a partial record count is a protocol error. It is elected at the
    // same place as in exchange() (after the transport); the rounds then decode only whole records.
    if (receivedTotal % recordBytes) failure.Set(1, 0, "Partial native record received.");
    const auto roundLimit = BoundedRoundLimit(round_bytes, recordBytes);
    const auto peak = BoundedExchangePeak<T>(to, baseline, total - sendBytes[rank], receivedTotal - incoming[rank],
                                             receivedTotal / recordBytes, roundLimit);
    max_exchange_work_bytes = std::max(max_exchange_work_bytes, peak);
    const bool accepted = !maximum(peak > ceiling);
    if (admitted) *admitted = accepted;
    if (!accepted) {
      if (!admitted) failure.Set(1, 0, "Native exchange exceeds its working-buffer ceiling.");
      Fail(failure, CURRENT_FUNCTION);
      return {};
    }
    auto result = ExchangeInRounds(to, incoming, recordBytes, roundLimit);
    bytes_sent += total;
    max_exchange_bytes = std::max(max_exchange_bytes, total + receivedTotal);
    Fail(failure, CURRENT_FUNCTION);
    return result;
  }

  template <class T>
  std::vector<T> metadata(const std::vector<T>& local) {
    // ponytail: bounded round proposals are replicated; hierarchical routing follows measured scaling limits.
    return exchange(std::vector<std::vector<T>>(size, local));
  }

 private:
  /*! Wire bytes of one record of T (8 bytes per scalar, as RecordStream encodes it). */
  template <class T>
  static size_t RecordBytes() {
    T example{};
    RecordStream measure;
    measure(example);
    return measure.Size();
  }

  /*! The remote record bytes of one bounded round: the requested bound, never above the transport's own round
   *  size (CPassiveComm then moves each bounded round in one transport round), and at least one record. */
  size_t BoundedRoundLimit(size_t round_bytes, size_t recordBytes) const {
    const auto transport = CPassiveComm::GetRoundBytes() > static_cast<size_t>(size)
                               ? CPassiveComm::GetRoundBytes() - static_cast<size_t>(size)
                               : size_t(1);
    return std::max(recordBytes, std::min(round_bytes, transport));
  }

  /*! Requested-byte model of exchange_bounded: the caller's baseline and buckets, the result records, and per round
   *  the packed send buffer plus the transport's send, receive and result buffers (each at most one round: the
   *  remote records of the round plus one record per peer from the per-peer rounding). */
  template <class T>
  size_t BoundedExchangePeak(const std::vector<std::vector<T>>& to, size_t baseline, size_t remoteSend,
                             size_t remoteReceive, size_t resultRecords, size_t roundBytes) const {
    const auto recordBytes = RecordBytes<T>();
    const auto round = transfer_memory::Add(roundBytes, transfer_memory::Mul(size, recordBytes));
    const auto staging = transfer_memory::Staging(round, remoteSend, remoteReceive);
    return transfer_memory::Add(baseline, transfer_memory::Bytes(to), transfer_memory::Mul(32, size),
                                transfer_memory::Mul(resultRecords, sizeof(T)), transfer_memory::Mul(2, staging),
                                transfer_memory::TransportBytes(size), transfer_memory::Mul(4, recordBytes));
  }

  /*! Records of one peer that travel in one round: [first, first + count) of the peer's records. */
  static size_t RoundSlice(size_t records, size_t chunk, unsigned long round, size_t& first) {
    first = std::min(records, chunk * round);
    return std::min(records - first, chunk);
  }

  /*! Round trip of one record through the wire encoding (the self records of exchange() take this path too). */
  template <class T>
  static void EncodeRecord(const T& record, std::vector<char>& bytes) {
    T value = record;
    RecordStream encoder(bytes);
    encoder(value);
  }

  /*! The bounded rounds of exchange_bounded. Result order is the order of exchange(): all records from rank 0 in
   *  its bucket order, then rank 1, and so on; the own bucket is placed directly (encoded and decoded as in
   *  exchange()). Every rank takes part in every round, also with nothing to send or receive. */
  template <class T>
  std::vector<T> ExchangeInRounds(const std::vector<std::vector<T>>& to, const std::vector<uint64_t>& incoming,
                                  size_t recordBytes, size_t roundBytes) {
    std::vector<size_t> received(size), offset(size + 1, 0);
    size_t remoteSend = 0, remoteReceive = 0;
    for (int p = 0; p < size; ++p) {
      received[p] = static_cast<size_t>(incoming[p]) / recordBytes;
      offset[p + 1] = offset[p] + received[p];
      if (p == rank) continue;
      remoteSend += to[p].size() * recordBytes;
      remoteReceive += received[p] * recordBytes;
    }
    std::vector<T> result(offset[size]);  // value-initialised, as the `T value{}` that exchange() decodes into
    DecodeOwnBucket(to[rank], result.data() + offset[rank]);
    const auto agreementStarted = seconds();
    const auto rounds = CPassiveComm::Allreduce(
        uint64_t(std::max(transfer_memory::CeilDiv(remoteSend, roundBytes),
                          transfer_memory::CeilDiv(remoteReceive, roundBytes))),
        CPassiveComm::Op::MAX, comm);
    collective_seconds += seconds() - agreementStarted;
    ++collective_calls;
    for (unsigned long round = 0; round < rounds; ++round)
      ExchangeOneRound(to, received, offset, result, recordBytes, round, rounds);
    return result;
  }

  /*! Own records: the same encode/decode round trip as exchange(), one record at a time. */
  template <class T>
  static void DecodeOwnBucket(const std::vector<T>& own, T* output) {
    std::vector<char> bytes;
    for (size_t i = 0; i < own.size(); ++i) {
      bytes.clear();
      EncodeRecord(own[i], bytes);
      RecordStream decoder(static_cast<const std::vector<char>&>(bytes));
      decoder(output[i]);
    }
  }

  /*! One round: pack the round's slice of every remote bucket, move it with one transport call, and decode the
   *  received slices into their final result positions. */
  template <class T>
  void ExchangeOneRound(const std::vector<std::vector<T>>& to, const std::vector<size_t>& received,
                        const std::vector<size_t>& offset, std::vector<T>& result, size_t recordBytes,
                        unsigned long round, unsigned long rounds) {
    std::vector<size_t> packedBytes(size, 0), firsts(size, 0);
    size_t packedTotal = 0;
    for (int q = 0; q < size; ++q) {
      if (q == rank) continue;
      const auto chunk = transfer_memory::CeilDiv(to[q].size(), rounds);
      packedBytes[q] = RoundSlice(to[q].size(), chunk, round, firsts[q]) * recordBytes;
      packedTotal += packedBytes[q];
    }
    std::vector<char> packed;
    packed.reserve(packedTotal);
    for (int q = 0; q < size; ++q)
      for (size_t i = firsts[q]; i < firsts[q] + packedBytes[q] / recordBytes; ++i) EncodeRecord(to[q][i], packed);
    std::vector<size_t> receivedBytes;
    const auto started = seconds();
    const auto bytes = CPassiveComm::AlltoallvRounds(packed.data(), packedBytes, receivedBytes, comm);
    collective_seconds += seconds() - started;
    ++collective_calls;
    std::vector<char>().swap(packed);
    RecordStream decoder(bytes);
    for (int p = 0; p < size; ++p) {
      if (p == rank) continue;
      size_t first = 0;
      const auto count = RoundSlice(received[p], transfer_memory::CeilDiv(received[p], rounds), round, first);
      if (receivedBytes[p] != count * recordBytes) throw std::logic_error("Native bounded round size mismatch.");
      for (size_t i = first; i < first + count; ++i) decoder(result[offset[p] + i]);
    }
  }

  template <class T> T Reduce(T value, CPassiveComm::Op op) {
    SU2NativeTiming3D::Scope communication_timer(SU2NativeTiming3D::Operation::Communication);
    const auto started = seconds();
    const auto result = CPassiveComm::Allreduce(value, op, comm);
    collective_seconds += seconds() - started;
    ++collective_calls;
    return result;
  }
};

struct Incidence {
  Id node = 0, cell = 0;
  uint64_t version = 0;
  int owner = 0, erase = 0;
  template <class S>
  void Fields(S& s) {
    s(node, cell, version, owner, erase);
  }
};
struct Lookup {
  Id node = 0;
  int caller = 0;
  template <class S>
  void Fields(S& s) {
    s(node, caller);
  }
};
struct CellQuery {
  Id cell = 0;
  uint64_t version = 0;
  int caller = 0;
  template <class S>
  void Fields(S& s) {
    s(cell, version, caller);
  }
};
struct Payload {
  Cell cell;
  int present = 0;
  template <class S>
  void Fields(S& s) {
    s(cell, present);
  }
};
struct Claim {
  Id node = 0;
  int caller = 0;
  template <class S>
  void Fields(S& s) {
    s(node, caller);
  }
};
struct Veto {
  int caller = 0;
  template <class S>
  void Fields(S& s) {
    s(caller);
  }
};

/*--- Changed stars are built privately before the common vote. Publication transfers preallocated map nodes;
 *    neither rejection nor preparation changes the accepted directory. ---*/
class Directory {
 public:
  using Stars = std::map<Id, std::map<Id, Incidence>>;
  struct Prepared {
    Stars stars;
    bool valid = true;
    std::string reason;
  };
  World& world;
  Stars incident;
  explicit Directory(World& w) : world(w) {}
  int rendezvous(Id id) const {
    id ^= id >> 30;
    id *= 0xbf58476d1ce4e5b9ULL;
    id ^= id >> 27;
    id *= 0x94d049bb133111ebULL;
    id ^= id >> 31;
    return id % world.size;
  }
  Prepared prepare(const std::vector<Cell>& removed, const std::vector<Cell>& added, size_t ceiling = SIZE_MAX,
                   size_t baseline = 0) {
    std::vector<std::vector<Incidence>> to(world.size);
    for (int erase : {1, 0})
      for (const auto& c : erase ? removed : added)
        for (const auto& v : c.t.v) to[rendezvous(v.id)].push_back({v.id, c.t.id, c.version, world.rank, erase});
    CLocalFailure failure;
    Prepared staged;
    bool admitted = true;
    auto records = world.exchange(to, &admitted, ceiling, baseline);
    if (!admitted) failure.Set(3, 0, "Native incidence transport exceeds the dependency budget.");
    // Include every changed star, including unselected artificial-perimeter vertices. Selected-cavity caps
    // alone do not bound the private copy of a high-valence perimeter star. Count before cloning any map.
    std::sort(records.begin(), records.end(), [](const Incidence& a, const Incidence& b) {
      return std::tie(a.node, a.erase, a.cell) < std::tie(b.node, b.erase, b.cell);
    });
    size_t starBytes = 0;
    for (size_t first = 0; first < records.size();) {
      size_t last = first, additions = 0, erasures = 0;
      while (last < records.size() && records[last].node == records[first].node) {
        additions += !records[last].erase;
        erasures += records[last].erase != 0;
        ++last;
      }
      const auto accepted = incident.find(records[first].node);
      const auto count = accepted == incident.end() ? 0 : accepted->second.size();
      if (ceiling != SIZE_MAX &&
          (count > 128 || additions > 128 || erasures > count || count - erasures + additions > 128))
        failure.Set(3, records[first].node, "Native changed incidence star exceeds the staging cap.");
      // Requested-byte model: map payload plus tree links/padding. Allocator-inclusive verification is separate.
      starBytes = transfer_memory::Add(
          starBytes, sizeof(Stars::value_type) + 4 * sizeof(void*),
          transfer_memory::Mul(count + additions, sizeof(Stars::mapped_type::value_type) + 4 * sizeof(void*)));
      first = last;
    }
    const auto peak =
        transfer_memory::Add(baseline, transfer_memory::Bytes(to), transfer_memory::Bytes(records), starBytes);
    if (peak > ceiling) failure.Set(3, 0, "Native incidence staging exceeds the dependency budget.");
    auto elected = world.elect(failure);
    if (elected.any) {
      staged.valid = false;
      staged.reason = elected.message;
      return staged;
    }
    try {
      for (const auto& r : records)
        if (!staged.stars.count(r.node)) {
          const auto accepted = incident.find(r.node);
          staged.stars.emplace(r.node, accepted == incident.end() ? Stars::mapped_type{} : accepted->second);
        }
      for (const auto& r : records)
        if (r.erase) {
          auto& star = staged.stars.at(r.node);
          const auto cell = star.find(r.cell);
          if (cell == star.end() || cell->second.version != r.version || cell->second.owner != r.owner)
            failure.Set(1, r.node, "Missing or stale removed native incidence.");
          else
            star.erase(cell);
        }
      for (const auto& r : records)
        if (!r.erase && !staged.stars.at(r.node).emplace(r.cell, r).second)
          failure.Set(1, r.node, "Duplicate native incident owner.");
    } catch (const std::bad_alloc&) {
      failure.Set(2, 0, "Native incidence staging allocation failed.");
    }
    elected = world.elect(failure);
    staged.valid = !elected.any;
    staged.reason = elected.message;
    if (!staged.valid) staged.stars.clear();
    return staged;
  }
  void commit(Prepared&& staged) {
    if (!staged.valid) throw std::logic_error("Cannot publish rejected native incidence staging.");
    for (auto it = staged.stars.begin(); it != staged.stars.end();) {
      const auto accepted = incident.find(it->first);
      if (it->second.empty()) {
        if (accepted != incident.end()) incident.erase(accepted);
        ++it;
      } else if (accepted != incident.end()) {
        accepted->second.swap(it->second);
        ++it;
      } else {
        auto transfer = it++;
        incident.insert(staged.stars.extract(transfer));
      }
    }
  }
  void update(const std::vector<Cell>& removed, const std::vector<Cell>& added) {
    auto staged = prepare(removed, added);
    CLocalFailure failure;
    if (!staged.valid) failure.Set(1, 0, staged.reason);
    world.Fail(failure, CURRENT_FUNCTION);
    commit(std::move(staged));
  }
  std::vector<Incidence> lookup(const std::set<Id>& ids, bool& overflow, bool intersection = false) {
    std::vector<std::vector<Lookup>> to(world.size);
    for (const auto id : ids) to[rendezvous(id)].push_back({id, world.rank});
    const auto requests = world.exchange(to);
    std::vector<std::vector<Incidence>> reply(world.size);
    std::vector<std::map<Id, Incidence>> bounded(world.size);
    std::set<int> tooLarge;
    for (const auto& q : requests) {
      if (!intersection && tooLarge.count(q.caller)) continue;
      const auto node = incident.find(q.node);
      if (node == incident.end()) continue;
      if (node->second.size() > PATCH_LIMIT) {
        if (intersection)
          reply[q.caller].push_back({q.node, 0, 0, -1, 0});
        else
          tooLarge.insert(q.caller);
        continue;
      }
      for (const auto& r : node->second) {
        if (intersection)
          reply[q.caller].push_back(r.second);
        else
          bounded[q.caller].emplace(r.first, r.second);
      }
      if (!intersection && bounded[q.caller].size() > PATCH_LIMIT) {
        bounded[q.caller].clear();
        tooLarge.insert(q.caller);
      }
    }
    if (!intersection)
      for (int rank = 0; rank < world.size; ++rank) {
        if (tooLarge.count(rank))
          reply[rank].push_back({0, 0, 0, -1, 0});
        else
          for (const auto& record : bounded[rank]) reply[rank].push_back(record.second);
      }
    const auto found = world.exchange(reply);
    std::map<Id, Incidence> unique;
    std::map<Id, std::set<Id>> coverage;
    CLocalFailure failure;
    for (const auto& r : found) {
      if (r.owner < 0)
        overflow = true;
      else if (unique.count(r.cell) && (unique[r.cell].owner != r.owner || unique[r.cell].version != r.version))
        failure.Set(1, r.cell, "Inconsistent native incident record.");
      else {
        unique[r.cell] = r;
        coverage[r.cell].insert(r.node);
      }
    }
    world.Fail(failure, CURRENT_FUNCTION);
    if (intersection)
      for (auto it = unique.begin(); it != unique.end();) {
        if (coverage[it->first].size() != ids.size())
          it = unique.erase(it);
        else
          ++it;
      }
    if (unique.size() > PATCH_LIMIT) overflow = true;
    std::vector<Incidence> result;
    for (const auto& r : unique) result.push_back(r.second);
    return result;
  }
  std::vector<Cell> fetch(const std::vector<Incidence>& refs, const std::map<Id, Cell>& owned, bool admitted,
                          bool& stale, bool* payloadAdmitted = nullptr, size_t ceiling = SIZE_MAX,
                          size_t baseline = 0) {
    std::vector<std::vector<CellQuery>> to(world.size);
    if (admitted)
      for (const auto& r : refs) to[r.owner].push_back({r.cell, r.version, world.rank});
    const auto requests = world.exchange(to);
    const auto packing = transfer_memory::Add(baseline, transfer_memory::Bytes(to), transfer_memory::Bytes(requests),
                                              transfer_memory::GrowthBound(requests.size(), sizeof(Payload)));
    if (world.maximum(packing > ceiling)) {
      if (payloadAdmitted) *payloadAdmitted = false;
      return {};
    }
    std::vector<std::vector<Payload>> reply(world.size);
    for (const auto& q : requests) {
      const auto found = owned.find(q.cell);
      const bool valid = found != owned.end() && found->second.version == q.version;
      reply[q.caller].push_back({valid ? found->second : Cell{}, valid});
    }
    const auto records =
        world.exchange(reply, payloadAdmitted, ceiling,
                       transfer_memory::Add(baseline, transfer_memory::Bytes(to), transfer_memory::Bytes(requests)));
    std::vector<Cell> result;
    result.reserve(records.size());
    for (const auto& r : records) {
      if (!r.present)
        stale = true;
      else
        result.push_back(r.cell);
    }
    std::sort(result.begin(), result.end(), [](const auto& a, const auto& b) { return a.t.id < b.t.id; });
    return result;
  }
  bool reserve(const std::vector<Cell>& old, bool active, int& conflicting) {
    std::set<Id> ids;
    for (const auto& c : old)
      for (const auto& v : c.t.v) ids.insert(v.id);
    std::vector<std::vector<Claim>> to(world.size);
    if (active)
      for (const auto id : ids) to[rendezvous(id)].push_back({id, world.rank});
    const auto claims = world.exchange(to);
    std::map<Id, int> winner;
    std::map<Id, std::set<int>> participants;
    for (const auto& c : claims) {
      participants[c.node].insert(c.caller);
      if (!winner.count(c.node) || c.caller < winner[c.node]) winner[c.node] = c.caller;
    }
    std::vector<std::vector<Veto>> reply(world.size);
    for (const auto& entry : participants)
      for (const int caller : entry.second)
        if (caller != winner[entry.first]) reply[caller].push_back({caller});
    const auto veto = world.exchange(reply);
    conflicting += !veto.empty();
    return active && veto.empty();
  }
  size_t resident_record_bytes() const {
    size_t count = 0;
    for (const auto& node : incident) count += node.second.size();
    return count * sizeof(Incidence);
  }
};

}  // namespace SU2NativeBoundary2D
