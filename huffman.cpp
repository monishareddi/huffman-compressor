// huffman.cpp - canonical Huffman compressor / decompressor
#include "huffman.hpp"

#include <algorithm>
#include <array>
#include <cstring>
#include <queue>
#include <stdexcept>

namespace huff {

namespace {

constexpr char kMagic[4] = {'H', 'U', 'F', '1'};
constexpr size_t kHeaderSize = 4 + 8 + 4 + 256;

// ---------------------------------------------------------------- CRC-32
std::array<uint32_t, 256> makeCrcTable() {
    std::array<uint32_t, 256> t{};
    for (uint32_t i = 0; i < 256; ++i) {
        uint32_t c = i;
        for (int k = 0; k < 8; ++k) c = (c & 1) ? 0xEDB88320u ^ (c >> 1) : c >> 1;
        t[i] = c;
    }
    return t;
}

// ---------------------------------------------------------- Tree building
struct Node {
    uint64_t freq;
    int left = -1, right = -1;  // child indices, -1 for leaves
    int symbol = -1;
};

// Walk the tree and record the depth of every leaf.
void assignLengths(const std::vector<Node>& nodes, int idx, int depth,
                   std::array<uint8_t, 256>& lens) {
    // Iterative to avoid deep recursion on skewed trees.
    std::vector<std::pair<int, int>> stack{{idx, depth}};
    while (!stack.empty()) {
        auto [i, d] = stack.back();
        stack.pop_back();
        const Node& n = nodes[i];
        if (n.symbol >= 0) {
            lens[n.symbol] = static_cast<uint8_t>(std::min(d, 255));
        } else {
            stack.push_back({n.left, d + 1});
            stack.push_back({n.right, d + 1});
        }
    }
}

std::array<uint8_t, 256> buildLengths(const std::array<uint64_t, 256>& freqIn) {
    std::array<uint64_t, 256> freq = freqIn;
    std::array<uint8_t, 256> lens{};

    int used = 0;
    for (uint64_t f : freq) used += (f > 0);
    if (used == 0) return lens;
    if (used == 1) {  // A single distinct byte still needs a 1-bit code.
        for (int s = 0; s < 256; ++s)
            if (freq[s]) lens[s] = 1;
        return lens;
    }

    for (;;) {
        std::vector<Node> nodes;
        nodes.reserve(512);
        // Min-heap on (freq, index) so ties break deterministically.
        using Item = std::pair<uint64_t, int>;
        std::priority_queue<Item, std::vector<Item>, std::greater<Item>> pq;
        for (int s = 0; s < 256; ++s) {
            if (!freq[s]) continue;
            nodes.push_back({freq[s], -1, -1, s});
            pq.push({freq[s], static_cast<int>(nodes.size()) - 1});
        }
        while (pq.size() > 1) {
            auto [fa, a] = pq.top(); pq.pop();
            auto [fb, b] = pq.top(); pq.pop();
            nodes.push_back({fa + fb, a, b, -1});
            pq.push({fa + fb, static_cast<int>(nodes.size()) - 1});
        }
        lens.fill(0);
        assignLengths(nodes, pq.top().second, 0, lens);

        int maxLen = *std::max_element(lens.begin(), lens.end());
        if (maxLen <= kMaxCodeLen) return lens;

        // Codes too long (very skewed data): flatten the frequencies and retry.
        for (auto& f : freq)
            if (f) f = std::max<uint64_t>(1, f >> 1);
    }
}

// Canonical codes: shorter codes first, ties broken by symbol value.
std::array<uint32_t, 256> buildCodes(const std::array<uint8_t, 256>& lens) {
    std::array<uint32_t, 256> codes{};
    std::array<int, kMaxCodeLen + 2> count{};
    for (uint8_t l : lens) count[l]++;
    count[0] = 0;
    std::array<uint32_t, kMaxCodeLen + 2> next{};
    uint32_t code = 0;
    for (int l = 1; l <= kMaxCodeLen; ++l) {
        code = (code + count[l - 1]) << 1;
        next[l] = code;
    }
    for (int s = 0; s < 256; ++s)
        if (lens[s]) codes[s] = next[lens[s]]++;
    return codes;
}

void putLE(std::vector<uint8_t>& out, uint64_t v, int bytes) {
    for (int i = 0; i < bytes; ++i) out.push_back(static_cast<uint8_t>(v >> (8 * i)));
}

uint64_t getLE(const uint8_t* p, int bytes) {
    uint64_t v = 0;
    for (int i = 0; i < bytes; ++i) v |= static_cast<uint64_t>(p[i]) << (8 * i);
    return v;
}

}  // namespace

uint32_t crc32(const uint8_t* data, size_t len) {
    static const auto table = makeCrcTable();
    uint32_t c = 0xFFFFFFFFu;
    for (size_t i = 0; i < len; ++i) c = table[(c ^ data[i]) & 0xFF] ^ (c >> 8);
    return c ^ 0xFFFFFFFFu;
}

// ------------------------------------------------------------- compress
std::vector<uint8_t> compress(const std::vector<uint8_t>& input) {
    std::array<uint64_t, 256> freq{};
    for (uint8_t b : input) freq[b]++;

    const auto lens = buildLengths(freq);
    const auto codes = buildCodes(lens);

    std::vector<uint8_t> out;
    uint64_t totalBits = 0;
    for (int s = 0; s < 256; ++s) totalBits += freq[s] * lens[s];
    out.reserve(kHeaderSize + totalBits / 8 + 8);

    out.insert(out.end(), kMagic, kMagic + 4);
    putLE(out, input.size(), 8);
    putLE(out, crc32(input.data(), input.size()), 4);
    out.insert(out.end(), lens.begin(), lens.end());

    // Bit writer: accumulate into a 64-bit buffer, flush whole bytes.
    uint64_t buf = 0;
    int nbits = 0;
    for (uint8_t b : input) {
        buf = (buf << lens[b]) | codes[b];
        nbits += lens[b];
        while (nbits >= 8) {
            nbits -= 8;
            out.push_back(static_cast<uint8_t>(buf >> nbits));
        }
    }
    if (nbits > 0) out.push_back(static_cast<uint8_t>(buf << (8 - nbits)));
    return out;
}

// ----------------------------------------------------------- decompress
std::vector<uint8_t> decompress(const std::vector<uint8_t>& input) {
    if (input.size() < kHeaderSize || std::memcmp(input.data(), kMagic, 4) != 0)
        throw std::runtime_error("not a HUF1 file");

    const uint64_t origSize = getLE(input.data() + 4, 8);
    const uint32_t expectedCrc = static_cast<uint32_t>(getLE(input.data() + 12, 4));
    std::array<uint8_t, 256> lens;
    std::memcpy(lens.data(), input.data() + 16, 256);

    for (uint8_t l : lens)
        if (l > kMaxCodeLen) throw std::runtime_error("corrupt header: bad code length");

    // Canonical decoding tables: for each length, the first code value,
    // how many codes have that length, and where their symbols start.
    std::array<int, kMaxCodeLen + 1> count{};
    for (uint8_t l : lens)
        if (l) count[l]++;
    std::vector<uint8_t> sorted;  // symbols ordered by (length, value)
    for (int l = 1; l <= kMaxCodeLen; ++l)
        for (int s = 0; s < 256; ++s)
            if (lens[s] == l) sorted.push_back(static_cast<uint8_t>(s));

    if (origSize > 0 && sorted.empty()) throw std::runtime_error("corrupt header: no symbols");

    std::array<uint32_t, kMaxCodeLen + 1> first{};
    std::array<int, kMaxCodeLen + 1> offset{};
    uint32_t code = 0;
    int idx = 0;
    for (int l = 1; l <= kMaxCodeLen; ++l) {
        first[l] = code;
        offset[l] = idx;
        code = (code + count[l]) << 1;
        idx += count[l];
    }

    std::vector<uint8_t> out;
    out.reserve(origSize);
    const uint8_t* p = input.data() + kHeaderSize;
    const uint8_t* end = input.data() + input.size();

    uint32_t cur = 0;
    int len = 0;
    while (out.size() < origSize) {
        if (p >= end) throw std::runtime_error("truncated data");
        uint8_t byte = *p++;
        for (int bit = 7; bit >= 0 && out.size() < origSize; --bit) {
            cur = (cur << 1) | ((byte >> bit) & 1);
            ++len;
            if (len > kMaxCodeLen) throw std::runtime_error("corrupt data: invalid code");
            if (count[len] && cur - first[len] < static_cast<uint32_t>(count[len])) {
                out.push_back(sorted[offset[len] + (cur - first[len])]);
                cur = 0;
                len = 0;
            }
        }
    }

    if (crc32(out.data(), out.size()) != expectedCrc)
        throw std::runtime_error("CRC mismatch: data is corrupt");
    return out;
}

}  // namespace huff
