/*!
 * \file CNativePlanarPatch_internal.hpp
 * \brief Flat (sorted-array) helpers of the planar reference construction (PlanarReference), shared with the tests.
 *
 * Each helper gives exactly the result of the map/set code it replaces in PlanarReference::PlanarReference (GB3):
 * the same verdicts, the same element order, the same visited pairs. They only use less allocation.
 * SPDX-License-Identifier: LGPL-2.1-or-later
 */
#pragma once
#include "../../include/adaptation/CNativeTopology3D.hpp"

#include <algorithm>
#include <array>
#include <cstddef>
#include <iterator>
#include <numeric>
#include <utility>
#include <vector>

namespace SU2Native3D::planar_patch {

/*! Union-find over 0..count-1 (path halving); Components() counts the roots. */
class DisjointSets {
 public:
  explicit DisjointSets(size_t count) : parent_(count) { std::iota(parent_.begin(), parent_.end(), size_t(0)); }
  size_t Root(size_t i) {
    while (parent_[i] != i) i = parent_[i] = parent_[parent_[i]];
    return i;
  }
  void Join(size_t a, size_t b) {
    a = Root(a);
    b = Root(b);
    if (a != b) parent_[std::max(a, b)] = std::min(a, b);
  }
  size_t Components() {
    size_t roots = 0;
    for (size_t i = 0; i < parent_.size(); ++i) roots += Root(i) == i;
    return roots;
  }

 private:
  std::vector<size_t> parent_;
};

/*! Calls visit(begin, end) for each run of equal keys of a sorted range (key(element) gives the compared value). */
template <class Iterator, class Key, class Visit>
void ForEachRun(Iterator first, Iterator last, Key&& key, Visit&& visit) {
  while (first != last) {
    auto end = std::next(first);
    while (end != last && key(*end) == key(*first)) ++end;
    visit(first, end);
    first = end;
  }
}

/*! The facets of each undirected edge: the std::map<Edge, std::vector<Id>> that the constructor filled in increasing
 * facet-id order, as rows sorted by (edge, facet). A facet has three distinct vertex ids, so its three edges are
 * distinct and no row repeats; Of(edge) therefore lists the owners in the order of the map's vector. */
class EdgeOwners {
 public:
  using Row = std::pair<Edge, Id>;
  /*! The owners of one edge (a run of rows); iterates the facet ids. */
  class View {
   public:
    class Iterator {
     public:
      explicit Iterator(const Row* row) : row_(row) {}
      Id operator*() const { return row_->second; }
      Iterator& operator++() {
        ++row_;
        return *this;
      }
      bool operator!=(const Iterator& other) const { return row_ != other.row_; }

     private:
      const Row* row_;
    };
    View(const Row* first, const Row* last) : first_(first), last_(last) {}
    size_t size() const { return size_t(last_ - first_); }
    Iterator begin() const { return Iterator(first_); }
    Iterator end() const { return Iterator(last_); }

   private:
    const Row* first_;
    const Row* last_;
  };

  void Reserve(size_t rows) { rows_.reserve(rows); }
  /*! key: the edge with sorted endpoints. */
  void Add(const Edge& key, Id facet) { rows_.emplace_back(key, facet); }
  /*! Call once after the last Add and before the first Of. */
  void Seal() { std::sort(rows_.begin(), rows_.end()); }
  /*! The owners of an edge key (empty for an unknown key). */
  View Of(const Edge& key) const {
    const auto first = std::lower_bound(rows_.begin(), rows_.end(), key,
                                        [](const Row& row, const Edge& edge) { return row.first < edge; });
    auto last = first;
    while (last != rows_.end() && last->first == key) ++last;
    return View(rows_.data() + (first - rows_.begin()), rows_.data() + (last - rows_.begin()));
  }

 private:
  std::vector<Row> rows_;
};

/*! One oriented edge of a component triangle with its undirected key (sorted endpoints). */
struct OrientedEdge {
  Edge key;
  Edge oriented;
};

/*! The border of a component from its oriented triangle edges, as the constructor's std::map<Edge,
 * std::vector<Edge>> gave it: keys in increasing order; a key used once contributes its oriented edge; a key used
 * twice must be used in opposite directions; any other use clears `valid`. A stable sort keeps the insertion order of
 * the uses of one key, as the map's push_back did. */
inline std::vector<Edge> ComponentBorder(std::vector<OrientedEdge> edges, bool& valid) {
  std::stable_sort(edges.begin(), edges.end(),
                   [](const OrientedEdge& a, const OrientedEdge& b) { return a.key < b.key; });
  std::vector<Edge> border;
  ForEachRun(
      edges.begin(), edges.end(), [](const OrientedEdge& edge) { return edge.key; },
      [&](auto first, auto last) {
        const auto uses = last - first;
        if (uses == 1) {
          border.push_back(first->oriented);
        } else {
          const auto& a = first->oriented;
          const auto& b = std::next(first)->oriented;
          if (uses != 2 || a[0] != b[1] || a[1] != b[0]) valid = false;
        }
      });
  return border;
}

/*! True when no two points are equal: the std::set<std::array<double, 3>>::insert test of the constructor. Equality is
 * the set's equivalence under the lexicographic operator< (so -0 and +0 are equal). The points must be finite: the
 * constructor's first loop rejects a facet with a nonfinite coordinate (Orientation throws), so std::sort sees a
 * strict weak order and equivalent points end up adjacent. */
inline bool DistinctPoints(std::vector<std::array<double, 3>> points) {
  std::sort(points.begin(), points.end());
  const auto equal = [](const std::array<double, 3>& a, const std::array<double, 3>& b) {
    return !(a < b) && !(b < a);
  };
  return std::adjacent_find(points.begin(), points.end(), equal) == points.end();
}

namespace detail {
/*! Each value's number of occurrences must be one or two; returns the count of values seen once, or -1. */
inline long CountSingles(std::vector<Id>& values) {
  std::sort(values.begin(), values.end());
  long singles = 0;
  bool branched = false;
  ForEachRun(
      values.begin(), values.end(), [](Id value) { return value; },
      [&](auto first, auto last) {
        const auto uses = last - first;
        singles += uses == 1;
        branched = branched || uses > 2;
      });
  return branched ? -1 : singles;
}

/*! Link of one vertex: the multigraph with an edge (b, c) for each triangle corner (vertex, b, c). Surface() requires
 * every link vertex on one or two link edges, `closed ? 0 : 2` link vertices on one edge, and one connected link. */
inline bool LinkIsCurve(const std::array<Id, 3>* first, const std::array<Id, 3>* last, bool closed) {
  std::vector<Id> ends;
  ends.reserve(2 * size_t(last - first));
  for (auto corner = first; corner != last; ++corner) {
    ends.push_back((*corner)[1]);
    ends.push_back((*corner)[2]);
  }
  const long singles = CountSingles(ends);  // sorts `ends`
  if (singles < 0 || singles != (closed ? 0 : 2)) return false;
  ends.erase(std::unique(ends.begin(), ends.end()), ends.end());
  const auto index = [&](Id value) { return size_t(std::lower_bound(ends.begin(), ends.end(), value) - ends.begin()); };
  DisjointSets link(ends.size());
  for (auto corner = first; corner != last; ++corner) link.Join(index((*corner)[1]), index((*corner)[2]));
  return link.Components() == 1;
}
}  // namespace detail

/*! The verdict of ValidateSurfaceTopology(triangles, false, SIZE_MAX, nullptr, true) (CNativeCavity3D.cpp: Surface()
 * with cavity = true and multiple boundary loops): true exactly when that call does not throw std::invalid_argument.
 * Surface() rejects (1) no triangle, (2) an edge of three or more triangles, (3) triangles not connected through their
 * two-triangle edges, (4) no border edge (one triangle) or a border vertex not on exactly two border edges, and (5) a
 * vertex link that is not a connected curve (a path with two ends at a border vertex, a cycle elsewhere). The checks
 * are independent, so their order does not change the verdict. Sorted arrays replace its maps and graphs. */
inline bool OpenPatchTopologyValid(const std::vector<Face>& triangles) {
  const size_t count = triangles.size();
  if (count == 0) return false;
  // (2), (3), (4): undirected edges with their triangles.
  std::vector<std::pair<Edge, size_t>> edges;
  edges.reserve(3 * count);
  for (size_t i = 0; i < count; ++i)
    for (size_t j = 0; j < 3; ++j) {
      const Id a = triangles[i][j], b = triangles[i][(j + 1) % 3];
      edges.push_back({Edge{std::min(a, b), std::max(a, b)}, i});
    }
  std::sort(edges.begin(), edges.end());
  DisjointSets faces(count);
  std::vector<Id> border_ends;  // the endpoints of the border edges, with multiplicity
  bool manifold = true;
  ForEachRun(
      edges.begin(), edges.end(), [](const std::pair<Edge, size_t>& row) { return row.first; },
      [&](auto first, auto last) {
        const auto owners = last - first;
        if (owners == 1) {
          border_ends.push_back(first->first[0]);
          border_ends.push_back(first->first[1]);
        } else if (owners == 2) {
          faces.Join(first->second, std::next(first)->second);
        } else {
          manifold = false;
        }
      });
  if (!manifold || faces.Components() != 1 || border_ends.empty()) return false;
  if (detail::CountSingles(border_ends) != 0) return false;  // every border vertex on exactly two border edges
  border_ends.erase(std::unique(border_ends.begin(), border_ends.end()), border_ends.end());
  // (5): the link of every vertex, from its corners (vertex, next, previous).
  std::vector<std::array<Id, 3>> corners;
  corners.reserve(3 * count);
  for (const auto& t : triangles)
    for (size_t j = 0; j < 3; ++j) corners.push_back({t[j], t[(j + 1) % 3], t[(j + 2) % 3]});
  std::sort(corners.begin(), corners.end());
  bool curves = true;
  ForEachRun(
      corners.begin(), corners.end(), [](const std::array<Id, 3>& corner) { return corner[0]; },
      [&](auto first, auto last) {
        if (!curves) return;
        const bool closed = !std::binary_search(border_ends.begin(), border_ends.end(), (*first)[0]);
        curves = detail::LinkIsCurve(&*first, &*first + (last - first), closed);
      });
  return curves;
}

/*! Calls visit(i, j), i > j, once for every pair of the closed intervals spans[k] = {lo, hi} (finite, lo <= hi) that
 * intersect. These are the pairs that the double loop `for i, for j < i` keeps after skipping hi_i < lo_j or
 * hi_j < lo_i. Sweep: sorted by lo, the partners of an interval that come later are the next ones with lo <= its hi
 * (for lo_u <= lo_v, the intervals intersect exactly when lo_v <= hi_u). Only the order of the visits differs. */
template <class Visit>
void ForEachOverlappingPair(const std::vector<std::array<double, 2>>& spans, Visit&& visit) {
  std::vector<size_t> order(spans.size());
  std::iota(order.begin(), order.end(), size_t(0));
  std::sort(order.begin(), order.end(),
            [&](size_t a, size_t b) { return spans[a][0] < spans[b][0] || (spans[a][0] == spans[b][0] && a < b); });
  for (size_t k = 0; k < order.size(); ++k) {
    const double reach = spans[order[k]][1];
    for (size_t m = k + 1; m < order.size() && spans[order[m]][0] <= reach; ++m)
      visit(std::max(order[k], order[m]), std::min(order[k], order[m]));
  }
}

}  // namespace SU2Native3D::planar_patch
