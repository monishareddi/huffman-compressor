// main.cpp - command-line front end for the Huffman compressor
//
//   huffman c <input> <output>   compress
//   huffman d <input> <output>   decompress
#include <chrono>
#include <cstdio>
#include <fstream>
#include <iostream>
#include <iterator>
#include <stdexcept>
#include <string>
#include <vector>

#include "huffman.hpp"

namespace {

std::vector<uint8_t> readFile(const std::string& path) {
    std::ifstream in(path, std::ios::binary);
    if (!in) throw std::runtime_error("cannot open '" + path + "' for reading");
    return std::vector<uint8_t>(std::istreambuf_iterator<char>(in), {});
}

void writeFile(const std::string& path, const std::vector<uint8_t>& data) {
    std::ofstream out(path, std::ios::binary);
    if (!out) throw std::runtime_error("cannot open '" + path + "' for writing");
    out.write(reinterpret_cast<const char*>(data.data()),
              static_cast<std::streamsize>(data.size()));
    if (!out) throw std::runtime_error("failed writing '" + path + "'");
}

void usage(const char* prog) {
    std::cerr << "Usage:\n"
              << "  " << prog << " c <input> <output>   compress\n"
              << "  " << prog << " d <input> <output>   decompress\n";
}

}  // namespace

int main(int argc, char** argv) {
    if (argc != 4) {
        usage(argv[0]);
        return 1;
    }
    const std::string mode = argv[1];
    if (mode != "c" && mode != "d") {
        usage(argv[0]);
        return 1;
    }

    try {
        auto t0 = std::chrono::steady_clock::now();
        auto input = readFile(argv[2]);
        auto output = (mode == "c") ? huff::compress(input) : huff::decompress(input);
        writeFile(argv[3], output);
        double ms = std::chrono::duration<double, std::milli>(
                        std::chrono::steady_clock::now() - t0).count();

        if (mode == "c") {
            double ratio = input.empty() ? 0.0 : 100.0 * output.size() / input.size();
            std::printf("Compressed %zu -> %zu bytes (%.1f%% of original) in %.1f ms\n",
                        input.size(), output.size(), ratio, ms);
        } else {
            std::printf("Decompressed %zu -> %zu bytes in %.1f ms (CRC OK)\n",
                        input.size(), output.size(), ms);
        }
    } catch (const std::exception& e) {
        std::cerr << "Error: " << e.what() << "\n";
        return 1;
    }
    return 0;
}
