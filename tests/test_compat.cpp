#include <filesystem>

#include "compat/compatdb.h"
#include "test_harness.h"

using namespace ps5emu;
using namespace ps5emu_test;
using namespace ps5emu::compat;

int main() {
  namespace fs = std::filesystem;
  fs::path path = fs::temp_directory_path() / "ps5emu_test_compat.tsv";
  std::error_code ec;
  fs::remove(path, ec);

  CompatDb db;
  std::string error;
  db.upsert({"CUSA00001", "Test Game One", CompatStatus::kPlayable, "1.00", "runs well"});
  db.upsert({"CUSA00002", "Test Game Two", CompatStatus::kIngame, "1.00", "crashes in level 2"});
  db.upsert({"CUSA00003", "Test Game Three", CompatStatus::kNothing, "1.00", ""});
  CHECK_EQ(db.size(), 3u);

  // Upsert replaces by title id.
  db.upsert({"CUSA00002", "Test Game Two", CompatStatus::kPlayable, "1.01", "fixed"});
  CHECK_EQ(db.size(), 3u);
  CHECK(db.find("CUSA00002")->status == CompatStatus::kPlayable);

  CHECK(db.save(path.string(), error));

  CompatDb db2;
  CHECK(db2.load(path.string(), error));
  CHECK_EQ(db2.size(), 3u);
  const CompatEntry* e = db2.find("CUSA00001");
  CHECK(e != nullptr);
  CHECK(e->title == "Test Game One");
  CHECK(e->status == CompatStatus::kPlayable);
  CHECK(e->notes == "runs well");
  CHECK(db2.find("CUSA99999") == nullptr);

  auto summary = db2.summary();
  size_t playable = 0, nothing = 0;
  for (const auto& [name, n] : summary) {
    if (name == "playable") playable = n;
    if (name == "nothing") nothing = n;
  }
  CHECK_EQ(playable, 2u);
  CHECK_EQ(nothing, 1u);

  CHECK(std::string(status_name(CompatStatus::kIngame)) == "ingame");
  CompatStatus s;
  CHECK(status_from_name("loads", s));
  CHECK(s == CompatStatus::kLoads);
  CHECK(!status_from_name("bogus", s));

  fs::remove(path, ec);
  return finish("test_compat");
}
