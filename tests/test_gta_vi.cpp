// GTA VI compatibility profile tests.
#include <cstdio>
#include <set>

#include "compat/gta_vi.h"
#include "test_harness.h"

using namespace ps5emu::compat;

int main() {
  const GtaViProfile& p = gta_vi_profile();

  CHECK(p.title_id == "PPSA38500");
  CHECK(p.title == "Grand Theft Auto VI");
  CHECK(p.ps5emu_status == CompatStatus::kNothing);
  CHECK(p.best_public_status == "Logo");
  CHECK(!p.blockers.empty());

  // Every blocker is fully specified: id, subsystem, title, what fails,
  // what is needed, a status, and a source. No blocker may be a bare
  // claim with nowhere to check it.
  std::set<std::string> ids;
  for (const auto& b : p.blockers) {
    CHECK(!b.id.empty());
    CHECK(!b.subsystem.empty());
    CHECK(!b.title.empty());
    CHECK(!b.description.empty());
    CHECK(!b.needed.empty());
    CHECK(b.status == "blocked" || b.status == "partial" || b.status == "research");
    CHECK(!b.source.empty());
    CHECK(ids.insert(b.id).second);  // ids are unique
  }

  // The blockers the research found must all be present.
  std::set<std::string> want = {"unresolved-imports", "shader-translation",
                                "syscall-hle-coverage", "streaming-memory",
                                "audio-codecs", "no-decrypted-dump", "frame-rate"};
  for (const auto& id : want) {
    CHECK(ids.count(id) == 1);
  }

  // The profile is a singleton: same instance every call.
  CHECK(&gta_vi_profile() == &p);

  return ps5emu_test::finish("test_gta_vi");
}
