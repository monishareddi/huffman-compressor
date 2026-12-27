#include <cstdio>
#include <cstring>
#include <functional>
#include <random>
#include <stdexcept>
#include <string>
#include <vector>

#include "../huffman.hpp"

using Bytes = std::vector<uint8_t>;

static int passed = 0;
static int failed = 0;

static void check(bool ok, const std::string& name) {
    if (ok) {
        ++passed;
        std::printf("  ok    %s\n", name.c_str());
    } else {
        ++failed;
        std::printf("  FAIL  %s\n", name.c_str());
    }
}

static bool roundtrips(const Bytes& data) {
    return huff::decompress(huff::compress(data)) == data;
}

static bool throws(const std::function<void()>& fn) {
    try {
        fn();
    } catch (const std::runtime_error&) {
        return true;
    }
    return false;
}

static Bytes randomBytes(size_t n, uint32_t seed) {
    std::mt19937 rng(seed);
    Bytes out(n);
    for (auto& b : out) b = static_cast<uint8_t>(rng());
    return out;
}

static Bytes englishLike(size_t n) {
    const char* words[] = {"the", "quick", "brown", "fox", "jumps", "over", "a",
                           "lazy", "dog", "and", "runs", "away", "into", "trees"};
    std::mt19937 rng(7);
    std::string s;
    while (s.size() < n) {
        s += words[rng() % 14];
        s += (rng() % 12 == 0) ? ".\n" : " ";
    }
    s.resize(n);
    return Bytes(s.begin(), s.end());
}

static Bytes fibonacciSkewed() {
    Bytes out;
    uint64_t a = 1, b = 1;
    for (int sym = 0; sym < 30; ++sym) {
        out.insert(out.end(), a, static_cast<uint8_t>(sym));
        uint64_t next = a + b;
        a = b;
        b = next;
    }
    return out;
}

int main() {
    std::printf("round trips\n");
    check(roundtrips({}), "empty input");
    check(roundtrips({42}), "single byte");
    check(roundtrips(Bytes(10000, 'a')), "one repeated byte");
    check(roundtrips({'a', 'b'}), "two distinct bytes");

    Bytes all(256);
    for (int i = 0; i < 256; ++i) all[i] = static_cast<uint8_t>(i);
    check(roundtrips(all), "every byte value once");

    check(roundtrips(englishLike(200000)), "english-like text");
    check(roundtrips(randomBytes(500000, 1)), "random bytes");
    check(roundtrips(fibonacciSkewed()), "fibonacci frequencies (forces code-length limit)");

    for (uint32_t seed = 0; seed < 50; ++seed) {
        std::mt19937 rng(seed);
        size_t len = rng() % 5000;
        int alphabet = 1 + rng() % 256;
        Bytes data(len);
        for (auto& b : data) b = static_cast<uint8_t>(rng() % alphabet);
        if (!roundtrips(data)) {
            check(false, "random small input, seed " + std::to_string(seed));
            break;
        }
        if (seed == 49) check(true, "50 random small inputs of varying alphabet size");
    }

    std::printf("compression\n");
    {
        Bytes text = englishLike(200000);
        double ratio = static_cast<double>(huff::compress(text).size()) / text.size();
        check(ratio < 0.65, "text shrinks below 65% (got " + std::to_string(ratio).substr(0, 4) + ")");
    }
    {
        Bytes rnd = randomBytes(100000, 2);
        check(huff::compress(rnd).size() <= rnd.size() + 300, "random data grows by at most the header");
    }
    {
        Bytes data = englishLike(10000);
        check(huff::compress(data) == huff::compress(data), "output is deterministic");
    }

    std::printf("corrupt input\n");
    {
        Bytes good = huff::compress(englishLike(50000));

        check(throws([] { huff::decompress({}); }), "empty file is rejected");
        check(throws([] { huff::decompress(Bytes(300, 0)); }), "wrong magic is rejected");

        Bytes truncated(good.begin(), good.begin() + good.size() / 2);
        check(throws([&] { huff::decompress(truncated); }), "truncated file is rejected");

        Bytes flipped = good;
        flipped[good.size() / 2] ^= 0xFF;
        check(throws([&] { huff::decompress(flipped); }), "flipped payload byte is detected");

        Bytes badCrc = good;
        badCrc[12] ^= 0x01;
        check(throws([&] { huff::decompress(badCrc); }), "wrong CRC in header is detected");

        Bytes badLen = good;
        badLen[16 + 'e'] = 200;
        check(throws([&] { huff::decompress(badLen); }), "impossible code length is rejected");
    }

    std::printf("crc32\n");
    const char* check_str = "123456789";
    check(huff::crc32(reinterpret_cast<const uint8_t*>(check_str), 9) == 0xCBF43926u,
          "matches the standard check value");

    std::printf("\n%d passed, %d failed\n", passed, failed);
    return failed == 0 ? 0 : 1;
}
