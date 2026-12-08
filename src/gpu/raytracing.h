// Ray tracing: PS5 RDNA 2 ray accelerators -> Vulkan ray tracing.
//
// How the PS5 does it (see docs/raytracing.md):
//   - Each RDNA 2 compute unit has a Ray Accelerator that does BVH
//     traversal in hardware: 4 ray-box tests or 1 ray-triangle test
//     per clock. Games drive it through Sony's GNM API, not Vulkan.
//   - The Vulkan equivalent is VK_KHR_acceleration_structure (the
//     BVH) + VK_KHR_ray_query / VK_KHR_ray_tracing_pipeline (tracing).
//     The mapping is direct: a PS5 ray dispatch becomes a ray query
//     against a Vulkan acceleration structure.
//
// What is real here:
//   - `Bvh`: a CPU BVH builder (median split on the longest axis) and
//     a slab-test traverser that returns the closest hit. This is the
//     software model of what the hardware does, and it is tested.
//   - `RayQuery`: a software ray query with the same shape as
//     VK_KHR_ray_query (initialize / proceed / hit / intersection
//     distance), so game code written against it ports to the Vulkan
//     path unchanged. CPU fallback path for machines without RT
//     hardware — slow, but correct and testable.
// What is a stub:
//   - `RayTracingPipeline::build_acceleration_structure()`: building a
//     GPU-side acceleration structure needs the Vulkan renderer, which
//     does not exist yet. It returns a clear error, never fake data.
#pragma once

#include <cstdint>
#include <string>
#include <vector>

namespace ps5emu::gpu {

struct Vec3 {
  float x = 0, y = 0, z = 0;
  Vec3 operator-(const Vec3& o) const { return {x - o.x, y - o.y, z - o.z}; }
  Vec3 operator+(const Vec3& o) const { return {x + o.x, y + o.y, z + o.z}; }
  Vec3 operator*(float s) const { return {x * s, y * s, z * s}; }
};

struct Ray {
  Vec3 origin;
  Vec3 dir;  // should be normalised by the caller
  float tmin = 0.0f;
  float tmax = 1e30f;
};

struct Triangle {
  Vec3 v0, v1, v2;
  uint32_t id = 0;  // game-assigned primitive id
};

struct Aabb {
  Vec3 min{1e30f, 1e30f, 1e30f};
  Vec3 max{-1e30f, -1e30f, -1e30f};
  void grow(const Vec3& p);
  void grow(const Aabb& o);
  float surface_area() const;
};

struct Hit {
  bool hit = false;
  float t = 0.0f;          // distance along the ray
  float u = 0.0f, v = 0.0f;  // barycentric coordinates
  uint32_t triangle_id = 0;
};

// Slab test: does the ray hit the box within [tmin, tmax]?
bool ray_hits_aabb(const Ray& ray, const Aabb& box, float tmin, float tmax);
// Moller-Trumbore triangle test. Returns false on a miss or a hit
// outside [tmin, tmax]; on a hit fills t/u/v.
bool ray_hits_triangle(const Ray& ray, const Triangle& tri, float tmin,
                       float tmax, float& t, float& u, float& v);

// Bounding Volume Hierarchy over a triangle list. Median-split builder
// on the longest centroid axis; iterative traversal with a closest-hit
// record — the same shape as a hardware BVH walk.
class Bvh {
 public:
  // Build from triangles. Empty input is valid (traversal never hits).
  void build(const std::vector<Triangle>& triangles);
  // Closest hit, or Hit{hit=false} on a miss.
  Hit intersect(const Ray& ray) const;
  size_t node_count() const { return nodes_.size(); }
  size_t triangle_count() const { return triangles_.size(); }

 private:
  struct Node {
    Aabb bounds;
    int32_t left = -1;   // child indices; -1 means leaf
    int32_t right = -1;
    int32_t first = 0;   // first triangle index (leaf only)
    int32_t count = 0;   // triangle count (leaf only)
  };
  int32_t build_node(int32_t first, int32_t count);
  std::vector<Triangle> triangles_;
  std::vector<Node> nodes_;
};

// Software ray query — same call shape as VK_KHR_ray_query so code
// written against it ports to the Vulkan path unchanged:
//   query.initialize(ray); while (query.proceed()) { /* ... */ }
//   if (query.hit()) { t = query.intersection_t(); }
// This is the CPU fallback path: correct, slow, testable. On RT
// hardware the same query runs on the GPU instead.
class RayQuery {
 public:
  enum class State { kUninitialized, kRunning, kCommitted, kTerminated };

  void initialize(const Bvh& bvh, const Ray& ray);
  // Advance the traversal one step. Returns true once, after the
  // traversal has produced its (single) candidate intersection, so
  // the caller can read it inside the loop body; later calls return
  // false — the query is finished (committed hit or termination).
  bool proceed();
  bool hit() const { return state_ == State::kCommitted && hit_.hit; }
  float intersection_t() const { return hit_.t; }
  uint32_t triangle_id() const { return hit_.triangle_id; }
  State state() const { return state_; }

 private:
  const Bvh* bvh_ = nullptr;
  Ray ray_{};
  Hit hit_{};
  State state_ = State::kUninitialized;
  bool stepped_ = false;
};

// GPU-side ray tracing pipeline (Vulkan). Stub: needs the renderer.
class RayTracingPipeline {
 public:
  // Build a GPU acceleration structure from triangles. Not implemented
  // until the Vulkan renderer lands (VK_KHR_acceleration_structure).
  // Returns false with a clear error — never fake data.
  bool build_acceleration_structure(const std::vector<Triangle>& triangles,
                                    std::string& error);
  // The Vulkan extensions a real pipeline needs (see docs/raytracing.md).
  static std::vector<const char*> required_extensions();
};

}  // namespace ps5emu::gpu
