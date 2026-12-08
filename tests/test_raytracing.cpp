#include "gpu/raytracing.h"
#include "test_harness.h"

using namespace ps5emu::gpu;
using namespace ps5emu_test;

namespace {

// Two triangles forming a 2x2 square in the z=0 plane (front face),
// plus one behind it at z=2.
std::vector<Triangle> square_scene() {
  return {
      {{-1, -1, 0}, {1, -1, 0}, {1, 1, 0}, 1},
      {{-1, -1, 0}, {1, 1, 0}, {-1, 1, 0}, 2},
      {{-1, -1, 2}, {1, -1, 2}, {1, 1, 2}, 3},
  };
}

Ray ray_at(float x, float y, float z_from) {
  return Ray{{x, y, z_from}, {0, 0, -1}, 0.0f, 1e30f};
}

}  // namespace

int main() {
  // Triangle intersection: hit, miss, and the closest of two.
  {
    Triangle tri{{-1, -1, 0}, {1, -1, 0}, {0, 1, 0}, 7};
    float t = 0, u = 0, v = 0;
    CHECK(ray_hits_triangle(ray_at(0, 0, 5), tri, 0.0f, 1e30f, t, u, v));
    CHECK_EQ(t, 5.0f);
    CHECK(!ray_hits_triangle(ray_at(5, 5, 5), tri, 0.0f, 1e30f, t, u, v));
    // Behind the ray origin: no hit.
    CHECK(!ray_hits_triangle(Ray{{0, 0, -5}, {0, 0, -1}, 0.0f, 1e30f}, tri,
                             0.0f, 1e30f, t, u, v));
  }

  // AABB slab test.
  {
    Aabb box;
    box.grow(Vec3{-1, -1, -1});
    box.grow(Vec3{1, 1, 1});
    CHECK(ray_hits_aabb(ray_at(0, 0, 5), box, 0.0f, 1e30f));
    CHECK(!ray_hits_aabb(ray_at(5, 0, 5), box, 0.0f, 1e30f));
  }

  // BVH: closest hit wins; a ray through the gap misses; empty scene
  // never hits.
  {
    Bvh bvh;
    bvh.build(square_scene());
    CHECK(bvh.triangle_count() == 3u);
    CHECK(bvh.node_count() > 0u);

    Hit h = bvh.intersect(ray_at(0, 0, 5));
    CHECK(h.hit);
    CHECK_EQ(h.t, 3.0f);           // the z=2 triangle is closest to the ray
    CHECK_EQ(h.triangle_id, 3u);

    Hit miss = bvh.intersect(ray_at(5, 5, 5));
    CHECK(!miss.hit);

    Bvh empty;
    empty.build({});
    CHECK(!empty.intersect(ray_at(0, 0, 5)).hit);
    CHECK_EQ(empty.node_count(), 0u);
  }

  // Ray query: same result as the direct BVH call, through the
  // VK_KHR_ray_query-shaped API.
  {
    Bvh bvh;
    bvh.build(square_scene());
    RayQuery q;
    q.initialize(bvh, ray_at(0, 0, 5));
    CHECK(q.state() == RayQuery::State::kRunning);
    int steps = 0;
    while (q.proceed()) ++steps;
    CHECK_EQ(steps, 1);
    CHECK(q.hit());
    CHECK_EQ(q.intersection_t(), 3.0f);
    CHECK_EQ(q.triangle_id(), 3u);

    RayQuery miss;
    miss.initialize(bvh, ray_at(5, 5, 5));
    while (miss.proceed()) {
    }
    CHECK(!miss.hit());
    CHECK(miss.state() == RayQuery::State::kTerminated);
  }

  // GPU pipeline: honestly unavailable without a Vulkan renderer.
  {
    RayTracingPipeline pipe;
    std::string error;
    CHECK(!pipe.build_acceleration_structure(square_scene(), error));
    CHECK(!error.empty());
    auto exts = RayTracingPipeline::required_extensions();
    CHECK(!exts.empty());
    bool has_accel = false;
    for (const char* e : exts) {
      if (std::string(e) == "VK_KHR_acceleration_structure") has_accel = true;
    }
    CHECK(has_accel);
  }

  return finish("test_raytracing");
}
