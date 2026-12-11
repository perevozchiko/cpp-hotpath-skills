// alloc_counter.hpp - count heap allocations in a scope (test/benchmark builds only).
// Include in EXACTLY ONE .cpp file: it replaces global operator new/delete.
// Not for production builds. Thread-safe counters; counts all threads.
// Targets GCC/Clang with libstdc++/libc++ (uses std::aligned_alloc; MSVC lacks it).
#pragma once
#include <atomic>
#include <cstddef>
#include <cstdlib>
#include <new>

namespace allocc {
inline std::atomic<std::size_t> g_allocs{0};
inline std::atomic<std::size_t> g_bytes{0};
inline std::atomic<std::size_t> g_frees{0};

class Scope {
 public:
  Scope() : a0_(g_allocs.load()), b0_(g_bytes.load()), f0_(g_frees.load()) {}
  std::size_t allocs() const { return g_allocs.load() - a0_; }
  std::size_t bytes() const { return g_bytes.load() - b0_; }
  std::size_t frees() const { return g_frees.load() - f0_; }
 private:
  std::size_t a0_, b0_, f0_;
};

inline void* counted_alloc(std::size_t n, std::size_t align) {
  g_allocs.fetch_add(1, std::memory_order_relaxed);
  g_bytes.fetch_add(n, std::memory_order_relaxed);
  if (n == 0) n = 1;
  void* p = nullptr;
  if (align <= alignof(std::max_align_t)) p = std::malloc(n);
  else p = std::aligned_alloc(align, (n + align - 1) / align * align);
  if (!p) throw std::bad_alloc();
  return p;
}
inline void counted_free(void* p) {
  if (p) g_frees.fetch_add(1, std::memory_order_relaxed);
  std::free(p);
}
}  // namespace allocc

void* operator new(std::size_t n) { return allocc::counted_alloc(n, alignof(std::max_align_t)); }
void* operator new[](std::size_t n) { return allocc::counted_alloc(n, alignof(std::max_align_t)); }
void* operator new(std::size_t n, std::align_val_t a) { return allocc::counted_alloc(n, std::size_t(a)); }
void* operator new[](std::size_t n, std::align_val_t a) { return allocc::counted_alloc(n, std::size_t(a)); }
void* operator new(std::size_t n, const std::nothrow_t&) noexcept {
  try { return allocc::counted_alloc(n, alignof(std::max_align_t)); } catch (...) { return nullptr; }
}
void* operator new[](std::size_t n, const std::nothrow_t&) noexcept {
  try { return allocc::counted_alloc(n, alignof(std::max_align_t)); } catch (...) { return nullptr; }
}
void operator delete(void* p) noexcept { allocc::counted_free(p); }
void operator delete[](void* p) noexcept { allocc::counted_free(p); }
void operator delete(void* p, std::size_t) noexcept { allocc::counted_free(p); }
void operator delete[](void* p, std::size_t) noexcept { allocc::counted_free(p); }
void operator delete(void* p, std::align_val_t) noexcept { allocc::counted_free(p); }
void operator delete[](void* p, std::align_val_t) noexcept { allocc::counted_free(p); }
void operator delete(void* p, std::size_t, std::align_val_t) noexcept { allocc::counted_free(p); }
void operator delete[](void* p, std::size_t, std::align_val_t) noexcept { allocc::counted_free(p); }
