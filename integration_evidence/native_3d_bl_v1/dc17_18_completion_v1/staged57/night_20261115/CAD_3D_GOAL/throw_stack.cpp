// Link only into the failing test driver. Observe the existing throw and propagate it unchanged.
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <execinfo.h>
#include <typeinfo>

extern "C" [[noreturn]] void __real___cxa_throw(void*, std::type_info*, void (*)(void*));
extern "C" [[noreturn]] void __wrap___cxa_throw(void* value, std::type_info* type, void (*destroy)(void*)) {
  if (std::strstr(type->name(), "Incomplete")) {
    void* frames[72];
    const auto count = backtrace(frames, 72);
    for (int i = 1; i < count; ++i)
      std::fprintf(stderr, "FRAME 0x%zx\n", std::uintptr_t(frames[i]) - 1);
  }
  __real___cxa_throw(value, type, destroy);
}
