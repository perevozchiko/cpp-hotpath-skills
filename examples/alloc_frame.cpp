// cpp-alloc-hunt example: count allocations per frame before/after reuse.
#include "../skills/cpp-alloc-hunt/assets/alloc_counter.hpp"
#include <cstdio>
#include <string>
#include <vector>
struct Hit { int a, b; };
static std::vector<Hit> g_hits;      // reused buffer (fixed version)
static std::size_t frame_before(int n) {
  std::vector<Hit> hits;             // new vector each frame, grows without reserve
  std::string label;
  for (int i = 0; i < n; ++i) { hits.push_back({i, i + 1}); label = "hit " + std::to_string(i); }
  return hits.size() + label.size();
}
static std::size_t frame_after(int n) {
  g_hits.clear();                    // keeps capacity
  g_hits.reserve(n);
  char label[32];
  for (int i = 0; i < n; ++i) { g_hits.push_back({i, i + 1}); std::snprintf(label, sizeof label, "hit %d", i); }
  return g_hits.size();
}
int main() {
  frame_before(500); frame_after(500);   // warm-up frame
  { allocc::Scope s; frame_before(500); std::printf("before: %zu allocs, %zu bytes per frame\n", s.allocs(), s.bytes()); }
  { allocc::Scope s; frame_after(500);  std::printf("after:  %zu allocs, %zu bytes per frame\n", s.allocs(), s.bytes()); }
}
