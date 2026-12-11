// Planted bugs for cpp-sanitize-debug: reference kept across push_back (heap-use-after-free) and signed overflow.
#include <climits>
#include <cstdio>
#include <vector>
int main(int argc, char**) {
  std::vector<int> v{1, 2, 3};
  int& first = v[0];
  for (int i = 0; i < 100; ++i) v.push_back(i);   // reallocation invalidates `first`
  std::printf("%d\n", first);
  int big = INT_MAX - 1 + argc;                     // argc==1 -> INT_MAX
  std::printf("%d\n", big + 1);                     // signed overflow
}
