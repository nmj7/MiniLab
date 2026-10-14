# Benchmark results

Raw output of `./build-release/minilab_bench`, run three times in a row on 2026-10-14.

- Machine: Apple M4 (model identifier Mac16,12), 24 GB RAM, macOS 15.3
- Compiler: Apple clang version 17.0.0 (clang-1700.0.13.5), CMake Release build (`-O3`)
- Method: median of 15 runs for 128 and 256, 7 runs for 512; both versions are checked to
  give the same product before timing.

Run 1:

| Size | Naive i-j-k (ms) | Cache-friendly i-k-j (ms) | Speedup |
| ---: | ---: | ---: | ---: |
| 128 | 1.09 | 0.21 | 5.2x |
| 256 | 11.10 | 2.14 | 5.2x |
| 512 | 105.36 | 16.52 | 6.4x |

Run 2:

| Size | Naive i-j-k (ms) | Cache-friendly i-k-j (ms) | Speedup |
| ---: | ---: | ---: | ---: |
| 128 | 1.09 | 0.20 | 5.3x |
| 256 | 11.13 | 2.06 | 5.4x |
| 512 | 104.47 | 16.52 | 6.3x |

Run 3:

| Size | Naive i-j-k (ms) | Cache-friendly i-k-j (ms) | Speedup |
| ---: | ---: | ---: | ---: |
| 128 | 1.09 | 0.21 | 5.2x |
| 256 | 10.67 | 2.05 | 5.2x |
| 512 | 102.90 | 16.47 | 6.2x |
