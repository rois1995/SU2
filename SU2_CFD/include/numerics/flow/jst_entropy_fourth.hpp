/*!
 * \file jst_entropy_fourth.hpp
 * \brief Entropy-stable JST fourth difference, R^(4) = A^T J A w.
 */

#pragma once

#include <algorithm>
#include <array>
#include <cmath>
#include <limits>
#include <vector>

#include "p1_boundary_closure.hpp"

namespace JSTEntropyFourth {

inline constexpr bool UsesLegacyJacobian(ES4_VARIANT variant) {
  return variant == ES4_VARIANT::LEGACY_JACOBIAN || variant == ES4_VARIANT::LINEARIZED_STATE_MAP;
}

inline su2double CouplingWeight(su2double chi, su2double share = 1.0) { return sqrt(share * chi); }

template <class T>
inline T StencilFlag(const T& boundary_i, const T& boundary_k) {
  return 1.0 - boundary_i * (1.0 - boundary_k);
}

/*--- q = J x, J = d(rho, rho v, rho H)/dw. Apply dP/dw as in EsProjectionJacobian,
 * then differentiate rho H = gamma p/(gamma-1) + rho |v|^2/2 (also rho Hhat with matched k). ---*/
inline void EnthalpyStateAction(unsigned short nDim, su2double gamma, const P1BoundaryClosure::EsState& state,
                                const su2double* x, su2double* q) {
  const su2double beta = 0.5 * state.rho / state.p;
  const su2double dBeta = -0.5 * x[nDim + 1];
  su2double vel2 = 0.0, velDVel = 0.0;
  su2double dVel[3];
  for (auto d = 0u; d < nDim; ++d) {
    dVel[d] = (0.5 * x[d + 1] - state.vel[d] * dBeta) / beta;
    vel2 += state.vel[d] * state.vel[d];
    velDVel += state.vel[d] * dVel[d];
  }
  const su2double dEntropy = -(gamma - 1.0) * (x[0] + vel2 * dBeta + 2.0 * beta * velDVel);
  const su2double dRho = state.rho * (dBeta / beta + dEntropy) / (1.0 - gamma);
  const su2double dPressure = state.p * (dRho / state.rho - dBeta / beta);
  q[0] = dRho;
  for (auto d = 0u; d < nDim; ++d) q[d + 1] = state.vel[d] * dRho + state.rho * dVel[d];
  q[nDim + 1] = 0.5 * vel2 * dRho + state.rho * velDVel + gamma / (gamma - 1.0) * dPressure;
}

/*--- T = d(rho, rho v, rho E + p)/dU. Only the energy entry changes, by Dp[AU] for an ideal gas. ---*/
inline void ApplyConservativeStateMap(unsigned short nDim, su2double gamma, const su2double* vel, su2double* row) {
  su2double dp = row[nDim + 1];
  for (auto d = 0u; d < nDim; ++d) dp += vel[d] * (0.5 * vel[d] * row[0] - row[d + 1]);
  row[nDim + 1] += (gamma - 1.0) * dp;
}

inline void AddStencilDifference(unsigned short nVar, su2double a, const su2double* row_i, const su2double* row_k,
                                 su2double* x) {
  for (auto v = 0u; v < nVar; ++v) x[v] += a * (row_i[v] - row_k[v]);
}

/*--- The two directed entries of A give a single conservative flux in A^T q. ---*/
template <class T, class Row, class Flux>
inline void AddCouplingFlux(unsigned short nVar, const T& a, const T& s_ik, const T& s_ki, const Row& q_i,
                            const Row& q_k, Flux& flux) {
  for (auto v = 0u; v < nVar; ++v) flux[v] += a * (s_ik * q_i[v] - s_ki * q_k[v]);
}

/*--- Frozen a (sensor, radii and masks) and J. Drop third-node derivatives and replace J_k W_i by J_i W_i.
 * The hooks multiply the signed factors by fixFactor and retain the unmasked eps2 Jacobian shift.
 * With matched SST, the existing transform uses frozen nodal k and the selected face k.
 * The reducer assembles true-edge blocks only. Matrix-free products refresh q through Centered_Residual.
 * Coarse centered grids use Lax. ---*/
template <class T>
inline void JacobianCoefficients(const T& a, const T& s_ik, const T& s_ki, const T& S_i, const T& S_k,
                                 T& d_i, T& d_k) {
  d_i = a * (s_ik * S_i + s_ki * a);
  d_k = a * (s_ik * a + s_ki * S_k);
}

/*--- F_c = s_ik alpha^i q_i - s_ki alpha^k q_k gives R4 = A^T q for any signed alpha. ---*/
template <class T, class Row, class Flux>
inline void AddDirectedCouplingFlux(unsigned short nVar, const T& a_i, const T& a_k, const T& s_ik, const T& s_ki,
                                   const Row& q_i, const Row& q_k, Flux& flux) {
  for (auto v = 0u; v < nVar; ++v) flux[v] += (s_ik * a_i) * q_i[v] - (s_ki * a_k) * q_k[v];
}

/*--- beta_i = s_ik alpha^i, beta_k = s_ki alpha^k.
 * d_i = rho_i beta_i S_i + rho_k beta_k^2, d_k = rho_i beta_i^2 + rho_k beta_k S_k.
 * Freeze alpha, rho and J, drop third-node terms, and use T_i for J_k W_i.
 * Equal weights and rho = 1 recover JacobianCoefficients up to roundoff. ---*/
template <class T>
inline void DirectedJacobianCoefficients(const T& a_i, const T& a_k, const T& s_ik, const T& s_ki,
                                         const T& S_i, const T& S_k, const T& rho_i, const T& rho_k,
                                         T& d_i, T& d_k) {
  const T beta_i = s_ik * a_i, beta_k = s_ki * a_k;
  d_i = rho_i * beta_i * S_i + rho_k * beta_k * beta_k;
  d_k = rho_i * beta_i * beta_i + rho_k * beta_k * S_k;
}

/*--- rho = C/(S^2 + Q), with legacy JST diagonal C = sum chi (n_i + pi).
 * S^2 + Q is the frozen ES4 diagonal at unit rho. The rescaled diagonal is C where incoming rho_k = rho_i.
 * Use rho = 1 when the ES4 diagonal is zero. ---*/
inline su2double DiagonalMatchFactor(su2double S, su2double Q, su2double C) {
  const su2double D = S * S + Q;
  return D > 0.0 ? C / D : su2double(1.0);
}

inline bool IsFinite(const su2double& value) { return std::isfinite(SU2_TYPE::GetValue(value)); }

using TensorRow = std::array<su2double, 6>;
using Direction = std::array<su2double, 3>;

/*--- row . K = t^T K t. Store K as (K00, K01, K11) in 2D and (K00, K11, K22, K01, K02, K12) in 3D. ---*/
inline TensorRow TensorDesign(unsigned short nDim, const su2double* t) {
  if (nDim == 2) return {{t[0] * t[0], 2.0 * t[0] * t[1], t[1] * t[1]}};
  return {{t[0] * t[0], t[1] * t[1], t[2] * t[2], 2.0 * t[0] * t[1], 2.0 * t[0] * t[2],
           2.0 * t[1] * t[2]}};
}

inline su2double TensorWeight(unsigned short nDim, const su2double* K, const su2double* t, bool* clipped = nullptr) {
  const auto row = TensorDesign(nDim, t);
  su2double chi = 0.0;
  for (auto j = 0u; j < nDim * (nDim + 1u) / 2u; ++j) chi += row[j] * K[j];
  if (clipped) *clipped = chi < 0.0;
  if (!IsFinite(chi)) return chi;
  return sqrt(fmax(chi, 0.0));
}

/*--- Sensor and wall zeros retain their original weight, even at a fitted node. ---*/
inline su2double TensorEdgeWeight(unsigned short nDim, const su2double* K, const su2double* t,
                                  su2double chi, su2double baseline) {
  return chi > 0.0 ? TensorWeight(nDim, K, t) : baseline;
}

/*--- Least squares t^T K t = chi over chi > 0 by Householder QR with column pivoting.
 * Require |R_jj| > count eps |R_11|, where count is the number of retained samples.
 * Return false for too few samples, rank loss or non-finite input or result. ---*/
inline bool FitNodalTensor(unsigned short nDim, size_t count, const Direction* directions, const su2double* chi,
                           su2double* K) {
  if (nDim != 2 && nDim != 3) return false;
  const size_t nK = nDim * (nDim + 1) / 2;
  std::vector<std::array<su2double, 7>> qr;
  qr.reserve(count);
  for (size_t i = 0; i < count; ++i) {
    if (!IsFinite(chi[i])) return false;
    for (auto d = 0u; d < nDim; ++d)
      if (!IsFinite(directions[i][d])) return false;
    if (chi[i] <= 0.0) continue;
    const auto design = TensorDesign(nDim, directions[i].data());
    qr.emplace_back();
    std::copy_n(design.begin(), nK, qr.back().begin());
    qr.back()[nK] = chi[i];
  }
  if (qr.size() < nK) return false;
  std::array<size_t, 6> order{{0, 1, 2, 3, 4, 5}};
  su2double rankTolerance = 0.0;
  for (size_t j = 0; j < nK; ++j) {
    size_t pivot = j;
    su2double norm2 = 0.0;
    for (size_t k = j; k < nK; ++k) {
      su2double tail2 = 0.0;
      for (size_t i = j; i < qr.size(); ++i) tail2 += qr[i][k] * qr[i][k];
      if (tail2 > norm2) {
        pivot = k;
        norm2 = tail2;
      }
    }
    const su2double norm = sqrt(norm2);
    if (j == 0) rankTolerance = qr.size() * std::numeric_limits<su2double>::epsilon() * norm;
    if (!IsFinite(norm) || !(norm > rankTolerance)) return false;
    std::swap(order[j], order[pivot]);
    for (auto& row : qr) std::swap(row[j], row[pivot]);
    const su2double alpha = qr[j][j] < 0.0 ? norm : -norm;
    const su2double head = qr[j][j] - alpha, tau = -head / alpha;
    for (size_t i = j + 1; i < qr.size(); ++i) qr[i][j] /= head;
    qr[j][j] = alpha;
    for (size_t k = j + 1; k <= nK; ++k) {
      su2double dot = qr[j][k];
      for (size_t i = j + 1; i < qr.size(); ++i) dot += qr[i][j] * qr[i][k];
      dot *= tau;
      qr[j][k] -= dot;
      for (size_t i = j + 1; i < qr.size(); ++i) qr[i][k] -= qr[i][j] * dot;
    }
  }
  for (size_t j = nK; j-- > 0;) {
    su2double rhs = qr[j][nK];
    for (size_t k = j + 1; k < nK; ++k) rhs -= qr[j][k] * K[order[k]];
    K[order[j]] = rhs / qr[j][j];
    if (!IsFinite(K[order[j]])) return false;
  }
  for (size_t i = 0; i < count; ++i)
    if (chi[i] > 0.0 && !IsFinite(TensorWeight(nDim, K, directions[i].data()))) return false;
  return true;
}

/*--- id = l0 + 2^24 l1 + 2^48 l2. Each limb is an integer below 2^24, exact in float.
 * Limbs (-1, -1, -1) mean no target. ---*/
inline void EncodeGhostTarget(unsigned long id, su2double* limbs) {
  unsigned long long remaining = id;
  for (auto l = 0u; l < 3; ++l) {
    limbs[l] = static_cast<unsigned int>(remaining & 0xffffffULL);
    remaining >>= 24;
  }
}

inline bool DecodeGhostTarget(const su2double* limbs, unsigned long& id) {
  if (limbs[0] < 0.0) return false;
  unsigned long long value = 0;
  for (auto l = 3u; l-- > 0;) value = (value << 24) | static_cast<unsigned long long>(SU2_TYPE::GetValue(limbs[l]));
  id = static_cast<unsigned long>(value);
  return true;
}

}  // namespace JSTEntropyFourth
