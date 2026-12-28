/*!
 * \file CNativeReferenceIO3D.hpp
 * \brief Versioned bounded immutable faceted native3D reference for adapted mesh reloads.
 * Copyright 2012-2026, SU2 Contributors (cf. AUTHORS.md).
 * SU2 is free software under the GNU Lesser General Public License, version 2.1 or later.
 */

#pragma once
#include "CNativeImport3D.hpp"
namespace SU2Native3D {
constexpr size_t ReferenceStorageLimit3D = size_t(2) << 30;
constexpr size_t ReferenceCacheHostLimit3D = size_t(4) << 30;
/*! Deterministic equal per-rank share of a shared-memory host cache budget. */
size_t ReferenceCacheRankQuota3D(size_t host_bytes, int ranks_on_host);
/*! Quarter of valid Linux MemAvailable, capped at the shared-host limit; fallback is the precomputed sysconf quota. */
size_t ReferenceCacheHostQuota3D(const std::string& meminfo, size_t fallback_quota);
/*! Encoding validates with the decoder under the same ceiling, including the retained input reference.
 * caller_bytes accounts additional retained native storage, excluding state itself. */
std::string EncodeReference(const ReferenceState& state, size_t ceiling = ReferenceStorageLimit3D,
                            size_t caller_bytes = 0);
/*! Decoded direct bindings require CAD reattachment before use. */
ReferenceState DecodeReference(const std::string& bytes, size_t ceiling = ReferenceStorageLimit3D);
/*! Collective root I/O and elected decoding. Missing file returns false; malformed files never rebase geometry. */
bool LoadReference(const std::string& filename, ReferenceState& state);
/*! Recoverable collective memory admission before byte transport and reference construction.
 * Success with loaded=false means missing file; refusal leaves state unchanged and reports elected reason.
 * maximum_bytes includes caller_bytes; malformed files remain fatal rather than rebasing geometry.
 * Set reattach_cad only if the caller restores the configured model before using the loaded reference. */
bool LoadReference(const std::string& filename, ReferenceState& state, bool& loaded, std::string& reason,
                   size_t ceiling, size_t caller_bytes, size_t& maximum_bytes, bool reattach_cad = false);
void WriteReference(const std::string& filename, const ReferenceState& state,
                    size_t ceiling = ReferenceStorageLimit3D, size_t caller_bytes = 0);
}  // namespace SU2Native3D
