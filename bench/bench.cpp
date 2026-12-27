#include <algorithm>
#include <chrono>
#include <cstdio>
#include <fstream>
#include <iterator>
#include <string>
#include <vector>

#include "../huffman.hpp"

using Clock = std::chrono::steady_clock;

static std::vector<uint8_t> readFile(const std::string& path) {
    std::ifstream in(path, std::ios::binary);
    return std::vector<uint8_t>(std::istreambuf_iterator<char>(in), {});
}

template <typename Fn>
static double bestSeconds(int runs, Fn fn) {
    double best = 1e30;
    for (int i = 0; i < runs; ++i) {
        auto t0 = Clock::now();
        fn();
        best = std::min(best, std::chrono::duration<double>(Clock::now() - t0).count());
    }
    return best;
}

int main(int argc, char** argv) {
    if (argc < 2) {
        std::fprintf(stderr, "usage: %s <file>...\n", argv[0]);
        return 1;
    }

    const int runs = 5;
    std::printf("| File | Size | Compressed | Ratio | Compress | Decompress |\n");
    std::printf("|---|---|---|---|---|---|\n");

    for (int i = 1; i < argc; ++i) {
        auto data = readFile(argv[i]);
        if (data.empty()) {
            std::fprintf(stderr, "skipping %s (empty or unreadable)\n", argv[i]);
            continue;
        }

        std::vector<uint8_t> packed, unpacked;
        double tc = bestSeconds(runs, [&] { packed = huff::compress(data); });
        double td = bestSeconds(runs, [&] { unpacked = huff::decompress(packed); });

        if (unpacked != data) {
            std::fprintf(stderr, "round trip FAILED for %s\n", argv[i]);
            return 1;
        }

        double mb = data.size() / 1e6;
        std::string name = argv[i];
        name = name.substr(name.find_last_of("/\\") + 1);

        std::printf("| %s | %.2f MB | %.2f MB | %.1f%% | %.0f MB/s | %.0f MB/s |\n",
                    name.c_str(), mb, packed.size() / 1e6,
                    100.0 * packed.size() / data.size(), mb / tc, mb / td);
    }
    return 0;
}
