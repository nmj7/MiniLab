// Benchmark: naive i-j-k matrix multiplication versus the cache-friendly
// i-k-j order used by Matrix::multiply, for square matrices of size 128, 256
// and 512. Each size is timed several times and the median is reported.
// Build in Release (the default) and run: ./build/minilab_bench
#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <vector>

#include "minilab/Matrix.hpp"

namespace {

using M = minilab::Matrix<double>;
using Clock = std::chrono::steady_clock;

// Deterministic, non-trivial values so the compiler cannot fold the work away.
M makeMatrix(std::size_t n, double seed) {
    M m(n, n);
    for (std::size_t i = 0; i < n; ++i) {
        for (std::size_t j = 0; j < n; ++j) m(i, j) = std::sin(seed + 0.37 * i + 0.11 * j);
    }
    return m;
}

double checksum(const M& m) {
    double sum = 0.0;
    for (double v : m.data()) sum += v;
    return sum;
}

// Median wall time in milliseconds of `runs` calls to f; `sink` keeps results live.
template <typename F>
double medianMs(int runs, F f, double& sink) {
    std::vector<double> times;
    for (int r = 0; r < runs; ++r) {
        const auto start = Clock::now();
        const M result = f();
        const auto stop = Clock::now();
        sink += checksum(result);
        times.push_back(std::chrono::duration<double, std::milli>(stop - start).count());
    }
    std::sort(times.begin(), times.end());
    return times[times.size() / 2];
}

}  // namespace

int main() {
    std::printf("| Size | Naive i-j-k (ms) | Cache-friendly i-k-j (ms) | Speedup |\n");
    std::printf("| ---: | ---: | ---: | ---: |\n");
    double sink = 0.0;
    for (std::size_t n : {128u, 256u, 512u}) {
        const M a = makeMatrix(n, 1.0);
        const M b = makeMatrix(n, 2.0);

        // Both versions must agree before their timings mean anything.
        const M fast = a.multiply(b);
        const M slow = a.multiplyNaive(b);
        for (std::size_t k = 0; k < fast.numel(); ++k) {
            if (std::abs(fast.data()[k] - slow.data()[k]) > 1e-9) {
                std::fprintf(stderr, "Results differ at n = %zu\n", n);
                return 1;
            }
        }

        const int runs = n <= 256 ? 15 : 7;
        const double naive = medianMs(runs, [&] { return a.multiplyNaive(b); }, sink);
        const double cached = medianMs(runs, [&] { return a.multiply(b); }, sink);
        std::printf("| %zu | %.2f | %.2f | %.1fx |\n", n, naive, cached, naive / cached);
    }
    std::fprintf(stderr, "(checksum %.6g)\n", sink);
    return 0;
}
