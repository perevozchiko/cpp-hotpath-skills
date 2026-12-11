// Planted data race for cpp-concurrency-review / tsan.
#include <cstdio>
#include <thread>
#include <vector>
struct Stats { long hits = 0; bool done = false; };
int main() {
  Stats s;
  std::vector<std::thread> ts;
  for (int t = 0; t < 4; ++t) ts.emplace_back([&] { for (int i = 0; i < 100000; ++i) ++s.hits; });
  for (auto& t : ts) t.join();
  std::printf("%ld\n", s.hits);
}
