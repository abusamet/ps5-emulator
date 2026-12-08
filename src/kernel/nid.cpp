#include "kernel/nid.h"

namespace ps5emu::kernel {

void NidRegistry::register_handler(const std::string& library, const std::string& module,
                                   const std::string& nid, NidHandler handler) {
  handlers_[NidKey{library, module, nid}] = std::move(handler);
}

const NidHandler* NidRegistry::resolve(const std::string& library,
                                        const std::string& module,
                                        const std::string& nid) const {
  auto it = handlers_.find(NidKey{library, module, nid});
  return it == handlers_.end() ? nullptr : &it->second;
}

}  // namespace ps5emu::kernel
