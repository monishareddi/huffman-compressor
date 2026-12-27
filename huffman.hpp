// huffman.hpp - canonical Huffman compressor / decompressor
#pragma once

#include <cstdint>
#include <vector>

namespace huff {

// Compressed file layout (all integers little-endian):
//   4 bytes   magic "HUF1"
//   8 bytes   original size in bytes
//   4 bytes   CRC-32 of the original data
//   256 bytes code length for each byte value (0 = symbol not present)
//   ...       packed bit stream, MSB-first, padded with zero bits
constexpr int kMaxCodeLen = 24;

std::vector<uint8_t> compress(const std::vector<uint8_t>& input);

// Throws std::runtime_error if the data is not a valid compressed stream.
std::vector<uint8_t> decompress(const std::vector<uint8_t>& input);

uint32_t crc32(const uint8_t* data, size_t len);

}  // namespace huff
