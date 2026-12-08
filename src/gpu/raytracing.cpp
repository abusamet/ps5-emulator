// Ray tracing: CPU BVH + software ray query (real), GPU pipeline (stub).
#include "gpu/raytracing.h"

#include <algorithm>
#include <cmath>

namespace ps5emu::gpu {

void Aabb::grow(const Vec3& p) {
  min.x = std::min(min.x, p.x);
  min.y = std::min(min.y, p.y);
  min.z = std::min(min.z, p.z);
  max.x = std::max(max.x, p.x);
  max.y = std::max(max.y, p.y);
  max.z = std::max(max.z, p.z);
}

void Aabb::grow(const Aabb& o) {
  grow(o.min);
  grow(o.max);
}

float Aabb::surface_area() const {
  float dx = max.x - min.x, dy = max.y - min.y, dz = max.z - min.z;
  return 2.0f * (dx * dy + dy * dz + dz * dx);
}

namespace {

float dot(const Vec3& a, const Vec3& b) { return a.x * b.x + a.y * b.y + a.z * b.z; }
Vec3 cross(const Vec3& a, const Vec3& b) {
  return {a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x};
}

}  // namespace

bool ray_hits_aabb(const Ray& ray, const Aabb& box, float tmin, float tmax) {
  // Slab test, one axis at a time. A zero direction component gives an
  // infinite inverse, which the comparisons handle (ray parallel to the
  // slab either stays inside it or misses it).
  float inv_x = 1.0f / ray.dir.x;
  float inv_y = 1.0f / ray.dir.y;
  float inv_z = 1.0f / ray.dir.z;
  float t0 = (box.min.x - ray.origin.x) * inv_x;
  float t1 = (box.max.x - ray.origin.x) * inv_x;
  float lo = std::min(t0, t1), hi = std::max(t0, t1);
  t0 = (box.min.y - ray.origin.y) * inv_y;
  t1 = (box.max.y - ray.origin.y) * inv_y;
  lo = std::max(lo, std::min(t0, t1));
  hi = std::min(hi, std::max(t0, t1));
  t0 = (box.min.z - ray.origin.z) * inv_z;
  t1 = (box.max.z - ray.origin.z) * inv_z;
  lo = std::max(lo, std::min(t0, t1));
  hi = std::min(hi, std::max(t0, t1));
  return hi >= std::max(lo, tmin) && lo <= tmax;
}

bool ray_hits_triangle(const Ray& ray, const Triangle& tri, float tmin,
                       float tmax, float& t, float& u, float& v) {
  // Moller-Trumbore. Backface culling is OFF: the PS5 ray accelerator
  // reports both faces and the game decides (double-sided geometry is
  // common in console scenes).
  Vec3 e1 = tri.v1 - tri.v0;
  Vec3 e2 = tri.v2 - tri.v0;
  Vec3 p = cross(ray.dir, e2);
  float det = dot(e1, p);
  if (std::fabs(det) < 1e-8f) return false;  // ray parallel to the triangle
  float inv_det = 1.0f / det;
  Vec3 tv = ray.origin - tri.v0;
  u = dot(tv, p) * inv_det;
  if (u < 0.0f || u > 1.0f) return false;
  Vec3 q = cross(tv, e1);
  v = dot(ray.dir, q) * inv_det;
  if (v < 0.0f || u + v > 1.0f) return false;
  t = dot(e2, q) * inv_det;
  return t >= tmin && t <= tmax;
}

void Bvh::build(const std::vector<Triangle>& triangles) {
  triangles_ = triangles;
  nodes_.clear();
  if (triangles_.empty()) return;
  build_node(0, static_cast<int32_t>(triangles_.size()));
}

int32_t Bvh::build_node(int32_t first, int32_t count) {
  int32_t index = static_cast<int32_t>(nodes_.size());
  nodes_.push_back(Node{});
  // Bounds of this node's triangles + centroid bounds.
  Aabb bounds, centroid_bounds;
  for (int32_t i = first; i < first + count; ++i) {
    const Triangle& t = triangles_[i];
    bounds.grow(t.v0);
    bounds.grow(t.v1);
    bounds.grow(t.v2);
    Vec3 c{(t.v0.x + t.v1.x + t.v2.x) / 3.0f,
           (t.v0.y + t.v1.y + t.v2.y) / 3.0f,
           (t.v0.z + t.v1.z + t.v2.z) / 3.0f};
    centroid_bounds.grow(c);
  }
  nodes_[index].bounds = bounds;
  if (count <= 4) {  // leaf: small enough to test directly
    nodes_[index].first = first;
    nodes_[index].count = count;
    return index;
  }
  // Split on the longest centroid axis at the median.
  Vec3 extent{centroid_bounds.max.x - centroid_bounds.min.x,
              centroid_bounds.max.y - centroid_bounds.min.y,
              centroid_bounds.max.z - centroid_bounds.min.z};
  int axis = 0;
  if (extent.y > extent.x) axis = 1;
  if (extent.z > (axis == 0 ? extent.x : extent.y)) axis = 2;
  float split = 0.0f;
  if (axis == 0) {
    split = (centroid_bounds.min.x + centroid_bounds.max.x) * 0.5f;
  } else if (axis == 1) {
    split = (centroid_bounds.min.y + centroid_bounds.max.y) * 0.5f;
  } else {
    split = (centroid_bounds.min.z + centroid_bounds.max.z) * 0.5f;
  }
  auto centroid = [&](const Triangle& t) {
    if (axis == 0) return (t.v0.x + t.v1.x + t.v2.x) / 3.0f;
    if (axis == 1) return (t.v0.y + t.v1.y + t.v2.y) / 3.0f;
    return (t.v0.z + t.v1.z + t.v2.z) / 3.0f;
  };
  int32_t mid = first;
  for (int32_t i = first; i < first + count; ++i) {
    if (centroid(triangles_[i]) < split) {
      std::swap(triangles_[i], triangles_[mid]);
      ++mid;
    }
  }
  if (mid == first || mid == first + count) {
    // Degenerate split (all centroids on one side): split in half so
    // the recursion always makes progress.
    mid = first + count / 2;
  }
  nodes_[index].left = build_node(first, mid - first);
  nodes_[index].right = build_node(mid, first + count - mid);
  return index;
}

Hit Bvh::intersect(const Ray& ray) const {
  Hit best;
  if (nodes_.empty()) return best;
  float closest = ray.tmax;
  // Explicit stack (no recursion): the traversal order is fixed, the
  // depth is bounded by the tree height.
  int32_t stack[128];
  int sp = 0;
  stack[sp++] = 0;
  while (sp > 0) {
    const Node& node = nodes_[stack[--sp]];
    if (!ray_hits_aabb(ray, node.bounds, ray.tmin, closest)) continue;
    if (node.count > 0) {  // leaf
      for (int32_t i = node.first; i < node.first + node.count; ++i) {
        float t = 0, u = 0, v = 0;
        if (ray_hits_triangle(ray, triangles_[i], ray.tmin, closest, t, u, v)) {
          closest = t;
          best.hit = true;
          best.t = t;
          best.u = u;
          best.v = v;
          best.triangle_id = triangles_[i].id;
        }
      }
    } else {
      if (node.right >= 0 && sp < 128) stack[sp++] = node.right;
      if (node.left >= 0 && sp < 128) stack[sp++] = node.left;
    }
  }
  return best;
}

void RayQuery::initialize(const Bvh& bvh, const Ray& ray) {
  bvh_ = &bvh;
  ray_ = ray;
  hit_ = Hit{};
  state_ = State::kRunning;
  stepped_ = false;
}

bool RayQuery::proceed() {
  if (state_ != State::kRunning) return false;
  if (!stepped_) {
    stepped_ = true;
    hit_ = bvh_->intersect(ray_);
    state_ = hit_.hit ? State::kCommitted : State::kTerminated;
    // One candidate step: the caller reads the committed hit (if any)
    // inside the loop body, then the next proceed() reports finished.
    return true;
  }
  return false;
}

bool RayTracingPipeline::build_acceleration_structure(
    const std::vector<Triangle>& /*triangles*/, std::string& error) {
  error =
      "GPU acceleration structures need the Vulkan renderer "
      "(VK_KHR_acceleration_structure). The CPU BVH in src/gpu/raytracing.h "
      "is the fallback until then — see docs/raytracing.md.";
  return false;
}

std::vector<const char*> RayTracingPipeline::required_extensions() {
  return {
      "VK_KHR_acceleration_structure",
      "VK_KHR_ray_tracing_pipeline",
      "VK_KHR_ray_query",
      "VK_KHR_deferred_host_operations",
      "VK_KHR_ray_tracing_maintenance1",
  };
}

}  // namespace ps5emu::gpu
