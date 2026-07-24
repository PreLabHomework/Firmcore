#include "firmcore/voxel_grid.hpp"
#include "microtest.hpp"

namespace {

using Grid = fc::VoxelGrid<8, 8, 4>;

MT_TEST(voxel_basic_binning) {
  Grid g({0.0f, 0.0f, 0.0f}, 1.0f);
  g.add({0.5f, 0.5f, 0.5f});   // cell (0,0,0)
  g.add({0.9f, 0.1f, 0.0f});   // still (0,0,0)
  g.add({1.0f, 0.0f, 0.0f});   // boundary belongs to next cell: (1,0,0)
  g.add({7.5f, 7.5f, 3.5f});   // far corner (7,7,3)

  MT_CHECK(g.at({0, 0, 0}) == 2);
  MT_CHECK(g.at({1, 0, 0}) == 1);
  MT_CHECK(g.at({7, 7, 3}) == 1);
  MT_CHECK(g.total_points() == 4);
  MT_CHECK(g.occupied() == 3);
}

MT_TEST(voxel_out_of_bounds_clamps) {
  Grid g({0.0f, 0.0f, 0.0f}, 1.0f);
  g.add({-5.0f, -1.0f, -0.001f});  // below min on all axes -> (0,0,0)
  g.add({100.0f, 8.0f, 4.0f});     // above max on all axes -> (7,7,3)
  MT_CHECK(g.at({0, 0, 0}) == 1);
  MT_CHECK(g.at({7, 7, 3}) == 1);
  MT_CHECK(g.total_points() == 2);
}

MT_TEST(voxel_negative_origin) {
  fc::VoxelGrid<4, 4, 4> g({-2.0f, -2.0f, -2.0f}, 1.0f);
  g.add({-1.5f, -1.5f, -1.5f});  // (0,0,0)
  g.add({0.0f, 0.0f, 0.0f});     // (2,2,2)
  MT_CHECK(g.at({0, 0, 0}) == 1);
  MT_CHECK(g.at({2, 2, 2}) == 1);
}

MT_TEST(voxel_peak_and_noise_floor) {
  Grid g({0.0f, 0.0f, 0.0f}, 1.0f);
  // Scatter single-point noise.
  g.add({2.5f, 2.5f, 0.5f});
  g.add({5.5f, 1.5f, 2.5f});
  // A dense cluster of 5 points in one cell.
  for (int i = 0; i < 5; ++i) g.add({4.2f, 4.7f, 1.1f});

  const auto p = g.peak();
  MT_CHECK(p.index.x == 4 && p.index.y == 4 && p.index.z == 1);
  MT_CHECK(p.count == 5);
  MT_CHECK(g.occupied(1) == 3);  // all cells
  MT_CHECK(g.occupied(2) == 1);  // noise floor of 2 keeps only the cluster

  const auto c = g.cell_center(p.index);
  MT_CHECK(c.x > 4.49f && c.x < 4.51f);
  MT_CHECK(c.y > 4.49f && c.y < 4.51f);
  MT_CHECK(c.z > 1.49f && c.z < 1.51f);
}

MT_TEST(voxel_clear_resets) {
  Grid g({0.0f, 0.0f, 0.0f}, 0.5f);
  g.add({1.0f, 1.0f, 1.0f});
  g.clear();
  MT_CHECK(g.total_points() == 0);
  MT_CHECK(g.occupied() == 0);
}

}  // namespace
