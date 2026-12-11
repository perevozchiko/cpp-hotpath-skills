// Example with planted performance problems for cpp-perf-review / cpp-alloc-hunt / cpp-profile-hotspots.
// Simulates a game "update" over entities. Build: g++ -O2 -g hot_loop.cpp -o hot_loop
#include <algorithm>
#include <cstdio>
#include <memory>
#include <string>
#include <vector>

struct Entity {
  virtual ~Entity() = default;
  virtual void update(float dt) = 0;
  std::string name;
  float x = 0, y = 0, vx = 1, vy = 1;
  bool alive = true;
  int id = 0;
};
struct Mover : Entity { void update(float dt) override { x += vx * dt; y += vy * dt; } };

// Planted: pass-by-value of a big vector, linear search inside a loop (O(n^2)).
static int count_visible(std::vector<int> visible_ids, const std::vector<std::unique_ptr<Entity>>& es) {
  int c = 0;
  for (auto& e : es)
    if (std::find(visible_ids.begin(), visible_ids.end(), e->id) != visible_ids.end()) ++c;
  return c;
}

static std::vector<std::string> frame(std::vector<std::unique_ptr<Entity>>& es, const std::vector<int>& visible) {
  std::vector<std::string> log;                       // planted: rebuilt every frame, no reserve
  for (auto& e : es) {
    e->update(0.016f);                                // virtual call per element via pointer chasing
    log.push_back("entity " + std::to_string(e->id) + " at " + std::to_string(e->x));  // planted: string churn
  }
  std::printf("visible: %d\n", count_visible(visible, es));
  return log;
}

int main() {
  std::vector<std::unique_ptr<Entity>> es;
  for (int i = 0; i < 4000; ++i) { auto m = std::make_unique<Mover>(); m->id = i; m->name = "mover_" + std::to_string(i); es.push_back(std::move(m)); }
  std::vector<int> visible;
  for (int i = 0; i < 4000; i += 2) visible.push_back(i);
  std::size_t total = 0;
  for (int f = 0; f < 30; ++f) total += frame(es, visible).size();
  std::printf("%zu\n", total);
}
