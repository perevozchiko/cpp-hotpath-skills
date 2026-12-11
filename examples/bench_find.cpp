// cpp-microbench example: linear find in vector vs sorted vector + binary search.
// Lambdas capture inputs BY VALUE: they run later in r.run(), after the loop locals are gone.
#include "../skills/cpp-microbench/assets/minibench.hpp"
#include <algorithm>
#include <unordered_set>
#include <vector>
int main(int argc, char** argv) {
  mb::Runner r(argc, argv);
  for (int n : {64, 4096}) {
    std::vector<int> ids(n);
    for (int i = 0; i < n; ++i) ids[i] = i * 7;
    std::vector<int> queries;
    for (int i = 0; i < 256; ++i) queries.push_back((i * 131) % (n * 7));
#ifdef VARIANT_B
    std::vector<int> sorted = ids; std::sort(sorted.begin(), sorted.end());
    r.add("lookup/" + std::to_string(n), [sorted, queries](mb::State& s) {
      while (s.keep_running()) { int c = 0; for (int q : queries) c += std::binary_search(sorted.begin(), sorted.end(), q); mb::do_not_optimize(c); }
    });
#else
    r.add("lookup/" + std::to_string(n), [ids, queries](mb::State& s) {
      while (s.keep_running()) { int c = 0; for (int q : queries) c += std::find(ids.begin(), ids.end(), q) != ids.end(); mb::do_not_optimize(c); }
    });
#endif
  }
  return r.run();
}
