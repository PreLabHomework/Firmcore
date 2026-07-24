// firmcore/voxel_grid.hpp
// Occupancy voxel grid for point-cloud preprocessing (mmWave radar, lidar).
// Bins 3D points into a fixed Cartesian grid with saturating per-cell counts:
// the standard first stage before clustering or feeding a network.
//
// Uses float coordinates: this module targets the preprocessing side
// (Cortex-M4F/M7 with FPU, or host). Counts and indexing are all-integer.
#pragma once

#include <cstddef>
#include <cstdint>

#include "firmcore/assert.hpp"

namespace fc {

struct Point3 {
  float x;
  float y;
  float z;
};

template <size_t NX, size_t NY, size_t NZ>
class VoxelGrid {
  static_assert(NX >= 1 && NY >= 1 && NZ >= 1, "grid must be non-empty");

 public:
  struct Index {
    uint16_t x;
    uint16_t y;
    uint16_t z;
  };

  // Grid spans [min, min + cell*N) per axis. cell_size must be positive.
  VoxelGrid(Point3 min_corner, float cell_size) : min_(min_corner), cell_(cell_size) {
    FIRMCORE_ASSERT(cell_size > 0.0f);
    clear();
  }

  void clear() {
    for (auto& c : counts_) c = 0;
    total_points_ = 0;
  }

  // Points outside the bounds are clamped to the boundary cell. Cell counts
  // saturate at 65535 instead of wrapping.
  void add(Point3 p) {
    const Index i{axis_index(p.x, min_.x, NX), axis_index(p.y, min_.y, NY),
                  axis_index(p.z, min_.z, NZ)};
    uint16_t& c = counts_[flat(i)];
    if (c != 0xFFFF) ++c;
    ++total_points_;
  }

  uint16_t at(Index i) const { return counts_[flat(i)]; }

  // Number of cells containing at least min_count points. min_count lets the
  // caller reject single-point noise cheaply (classic radar denoising step).
  size_t occupied(uint16_t min_count = 1) const {
    size_t n = 0;
    for (const auto c : counts_) n += (c >= min_count) ? 1 : 0;
    return n;
  }

  struct Peak {
    Index index;
    uint16_t count;
  };

  Peak peak() const {
    Peak best{{0, 0, 0}, 0};
    for (uint16_t z = 0; z < NZ; ++z) {
      for (uint16_t y = 0; y < NY; ++y) {
        for (uint16_t x = 0; x < NX; ++x) {
          const uint16_t c = counts_[flat({x, y, z})];
          if (c > best.count) best = {{x, y, z}, c};
        }
      }
    }
    return best;
  }

  // Center of the given cell in world coordinates.
  Point3 cell_center(Index i) const {
    return {min_.x + (static_cast<float>(i.x) + 0.5f) * cell_,
            min_.y + (static_cast<float>(i.y) + 0.5f) * cell_,
            min_.z + (static_cast<float>(i.z) + 0.5f) * cell_};
  }

  uint32_t total_points() const { return total_points_; }
  static constexpr size_t cell_count() { return NX * NY * NZ; }

 private:
  uint16_t axis_index(float v, float lo, size_t n) const {
    const float rel = (v - lo) / cell_;
    if (rel <= 0.0f) return 0;
    const auto idx = static_cast<size_t>(rel);  // rel > 0: truncation == floor
    return static_cast<uint16_t>(idx >= n ? n - 1 : idx);
  }

  size_t flat(Index i) const {
    return (static_cast<size_t>(i.z) * NY + i.y) * NX + i.x;
  }

  Point3 min_;
  float cell_;
  uint16_t counts_[NX * NY * NZ];
  uint32_t total_points_ = 0;
};

}  // namespace fc
