#pragma once
#include <cstdlib>
#include <cstring>
namespace esphome {
template<typename T> struct RAMAllocator {
  T *allocate(size_t n) { return static_cast<T *>(std::malloc(n * sizeof(T))); }
};
}
