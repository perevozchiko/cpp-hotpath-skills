// minibench.hpp - tiny header-only microbenchmark harness (C++17).
// Prints human-readable results, or Google-Benchmark-compatible JSON with --json.
// Options: --reps=N (default 5), --min-time=SEC per repetition (default 0.2), --filter=substr
#pragma once
#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <functional>
#include <string>
#include <vector>

namespace mb {

template <class T> inline void do_not_optimize(T const& value) {
#if defined(__GNUC__) || defined(__clang__)
  asm volatile("" : : "r,m"(value) : "memory");
#else
  static volatile char sink; sink = *reinterpret_cast<const volatile char*>(&value);
#endif
}
inline void clobber() {
#if defined(__GNUC__) || defined(__clang__)
  asm volatile("" : : : "memory");
#endif
}

using clock = std::chrono::steady_clock;

class State {
 public:
  explicit State(std::size_t iters) : left_(iters), iters_(iters) {}
  bool keep_running() {
    if (!started_) { started_ = true; start_ = clock::now(); }
    if (left_ == 0) { stop_ = clock::now(); return false; }
    --left_; return true;
  }
  void pause() { pause_start_ = clock::now(); }
  void resume() { paused_ += clock::now() - pause_start_; }
  double ns_per_iter() const {
    auto total = std::chrono::duration<double, std::nano>(stop_ - start_ - paused_).count();
    return iters_ ? total / double(iters_) : 0.0;
  }
 private:
  std::size_t left_, iters_;
  bool started_ = false;
  clock::time_point start_{}, stop_{}, pause_start_{};
  clock::duration paused_{};
};

class Runner {
 public:
  Runner(int argc, char** argv) {
    for (int i = 1; i < argc; ++i) {
      const char* a = argv[i];
      if (!std::strcmp(a, "--json")) json_ = true;
      else if (!std::strncmp(a, "--reps=", 7)) reps_ = std::max(1, std::atoi(a + 7));
      else if (!std::strncmp(a, "--min-time=", 11)) min_time_ = std::atof(a + 11);
      else if (!std::strncmp(a, "--filter=", 9)) filter_ = a + 9;
    }
  }
  void add(std::string name, std::function<void(State&)> fn) {
    benches_.push_back({std::move(name), std::move(fn)});
  }
  int run() {
    if (json_) std::printf("{\n  \"benchmarks\": [\n");
    bool first = true;
    for (auto& b : benches_) {
      if (!filter_.empty() && b.name.find(filter_) == std::string::npos) continue;
      std::size_t iters = calibrate(b.fn);
      std::vector<double> samples;
      for (int r = 0; r < reps_; ++r) { State s(iters); b.fn(s); samples.push_back(s.ns_per_iter()); }
      std::sort(samples.begin(), samples.end());
      double med = samples[samples.size() / 2];
      double mean = 0; for (double x : samples) mean += x; mean /= samples.size();
      double var = 0; for (double x : samples) var += (x - mean) * (x - mean);
      double sd = samples.size() > 1 ? std::sqrt(var / (samples.size() - 1)) : 0.0;
      if (json_) {
        std::printf("%s    {\"name\": \"%s\", \"run_type\": \"aggregate\", \"aggregate_name\": \"median\", "
                    "\"iterations\": %zu, \"real_time\": %.3f, \"cpu_time\": %.3f, \"time_unit\": \"ns\", "
                    "\"min\": %.3f, \"stddev\": %.3f, \"repetitions\": %d}",
                    first ? "" : ",\n", b.name.c_str(), iters, med, med, samples.front(), sd, reps_);
      } else {
        std::printf("%-40s median %12.2f ns  min %12.2f ns  sd %6.2f%%  (%zu iters x %d reps)\n",
                    b.name.c_str(), med, samples.front(), med > 0 ? 100.0 * sd / med : 0.0, iters, reps_);
      }
      first = false;
    }
    if (json_) std::printf("\n  ]\n}\n");
    return 0;
  }
 private:
  struct Bench { std::string name; std::function<void(State&)> fn; };
  std::size_t calibrate(const std::function<void(State&)>& fn) const {
    std::size_t n = 1;
    for (;;) {
      State s(n); auto t0 = clock::now(); fn(s);
      double secs = std::chrono::duration<double>(clock::now() - t0).count();
      if (secs >= min_time_ || n >= (std::size_t(1) << 40)) return n;
      double grow = secs > 0 ? std::min(10.0, std::max(2.0, 1.4 * min_time_ / secs)) : 10.0;
      n = std::size_t(double(n) * grow) + 1;
    }
  }
  std::vector<Bench> benches_;
  bool json_ = false;
  int reps_ = 5;
  double min_time_ = 0.2;
  std::string filter_;
};

}  // namespace mb
