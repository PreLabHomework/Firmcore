#include "firmcore/voxel_grid.hpp"
static fc::VoxelGrid<16, 16, 8> grid({0.0f, 0.0f, 0.0f}, 0.25f);
extern "C" void sz_add(float x, float y, float z) { grid.add({x, y, z}); }
extern "C" unsigned sz_occ() { return static_cast<unsigned>(grid.occupied(2)); }
