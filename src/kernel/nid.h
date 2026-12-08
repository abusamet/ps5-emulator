// NID (Name ID) registry.
//
// PS5 modules do not export symbols by name. They export NIDs: short
// (11-character) encodings of a hash of the original symbol name,
// qualified by the library and module they belong to. A game calls a
// system function by its NID; the loader resolves the NID to an
// implementation. That is how HLE works here: this registry maps
// (library, module, NID) to a host-side handler, exactly the way KytyPS5
// does it ("Kyty stores its HLE implementations under the same key, so
// resolution is a dictionary lookup").
//
// IMPORTANT: no real NIDs are hardcoded in this project. Real NIDs come
// from the loaded module's own import tables at load time (the
// PT_SCE_DYNLIBDATA segment), and handlers are registered by the modules
// that implement them. Hardcoding Sony's symbol hashes would be copying
// reverse-engineered data; resolving them at load time is how a clean
// emulator does it.
#pragma once

#include <cstdint>
#include <functional>
#include <map>
#include <string>
#include <tuple>

namespace ps5emu::kernel {

// A handler receives the six syscall-style arguments and returns a value.
using NidHandler = std::function<int64_t(uint64_t, uint64_t, uint64_t, uint64_t, uint64_t,
                                          uint64_t)>;

struct NidKey {
  std::string library;
  std::string module;
  std::string nid;  // 11-character NID string

  bool operator<(const NidKey& o) const {
    return std::tie(library, module, nid) < std::tie(o.library, o.module, o.nid);
  }
};

class NidRegistry {
 public:
  void register_handler(const std::string& library, const std::string& module,
                        const std::string& nid, NidHandler handler);
  // Returns nullptr when the NID has no handler registered.
  const NidHandler* resolve(const std::string& library, const std::string& module,
                            const std::string& nid) const;
  size_t size() const { return handlers_.size(); }

 private:
  std::map<NidKey, NidHandler> handlers_;
};

}  // namespace ps5emu::kernel
