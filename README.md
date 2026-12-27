# Huffman Compressor (C++17)

A file compressor using canonical Huffman coding, with a CRC-32 check on decompression.

- Gets within 1% of the Shannon entropy limit for byte-level coding on every test file
- Compresses at 160–275 MB/s and decompresses at 70–110 MB/s on a single core
- Detects corrupt, truncated or fake input instead of producing wrong output
- No dependencies beyond the C++17 standard library

## Build

With CMake (builds the tool, the tests and the benchmark):

```
cmake -B build
cmake --build build --config Release
```

Or directly with g++ (MinGW / MSYS2 on Windows, or Linux/macOS):

```
g++ -std=c++17 -O2 -o huffman main.cpp huffman.cpp
g++ -std=c++17 -O2 -o test_huffman tests/test_huffman.cpp huffman.cpp
g++ -std=c++17 -O2 -o bench_huffman bench/bench.cpp huffman.cpp
```

MSVC (Developer Command Prompt):

```
cl /std:c++17 /O2 /EHsc main.cpp huffman.cpp /Fe:huffman.exe
```

## Use

```
huffman c input.txt input.huf     # compress
huffman d input.huf restored.txt  # decompress
```

## Tests

```
./test_huffman          # or: cd build && ctest
```

19 checks covering:

- **Round trips:** empty input, a single byte, one repeated byte, all 256 byte values, text, random data, and 50 random inputs with alphabets of 1 to 256 symbols
- **Code-length limit:** Fibonacci-distributed frequencies, which would produce codes longer than 24 bits without the limit
- **Compression:** text shrinks, random data grows by no more than the header, output is deterministic
- **Corrupt input:** empty file, wrong magic, truncated file, a flipped payload byte, a wrong CRC, an impossible code length
- **CRC-32:** matches the standard check value (`0xCBF43926` for `"123456789"`)

## Benchmarks

```
./bench_huffman file1 file2 ...
```

Best of 5 runs, single thread, Intel Xeon @ 2.30 GHz, g++ -O2:

| File | Size | Compressed | Ratio | Compress | Decompress |
|---|---|---|---|---|---|
| English prose (Newton's *Opticks*) | 0.57 MB | 0.33 MB | 57.6% | 181 MB/s | 69 MB/s |
| Python standard library source | 5.00 MB | 3.03 MB | 60.7% | 161 MB/s | 79 MB/s |
| Python interpreter binary | 6.54 MB | 4.95 MB | 75.7% | 173 MB/s | 72 MB/s |
| Random bytes | 4.00 MB | 4.00 MB | 100.0% | 275 MB/s | 108 MB/s |

### How close to optimal?

Shannon entropy sets the lower limit for any code that encodes one byte at a time. The compressed payload (excluding the 272-byte header) lands within 1% of that limit:

| File | Entropy | Limit | Huffman | Overhead |
|---|---|---|---|---|
| English prose | 4.56 bits/byte | 57.0% | 57.5% | 0.95% |
| Python source | 4.83 bits/byte | 60.4% | 60.7% | 0.44% |
| Binary | 6.03 bits/byte | 75.4% | 75.7% | 0.41% |
| Random | 8.00 bits/byte | 100.0% | 100.0% | 0.00% |

### Compared with gzip -9

| File | Huffman | gzip -9 |
|---|---|---|
| English prose | 57.6% | 30.6% |
| Python source | 60.7% | 20.9% |
| Binary | 75.7% | 40.1% |
| Random | 100.0% | 100.0% |

gzip compresses much better because it first replaces repeated strings with back-references (LZ77) and only then applies Huffman coding. Huffman alone only looks at how often each byte appears, not at the order of bytes, so it can't take advantage of repeated words. Adding an LZ77 stage would close most of this gap.

## How it works

1. Count how often each of the 256 byte values appears.
2. Build a Huffman tree by repeatedly merging the two least frequent nodes; a byte's code length is its depth in the tree. If any code would be longer than 24 bits, the counts are halved and the tree is rebuilt.
3. Turn the lengths into canonical codes (shorter codes first, ties by byte value). Because of that, only the 256 code lengths need to be stored, not the tree.
4. Write each input byte's code into a packed bit stream.

Decompression rebuilds the same canonical codes from the stored lengths, reads the stream one bit at a time, and checks the CRC-32 at the end.

## File format

| Bytes | Content |
|---|---|
| 4 | magic `HUF1` |
| 8 | original size (little-endian) |
| 4 | CRC-32 of the original data |
| 256 | code length of each byte value (0 = unused) |
| rest | packed codes, most significant bit first, zero-padded |

The header is 272 bytes, so very small files get bigger. Data that is already compressed (zip, jpg, mp4) won't shrink.

## Project layout

```
huffman.hpp / huffman.cpp   compressor and decompressor
main.cpp                    command-line tool
tests/test_huffman.cpp      test suite
bench/bench.cpp             benchmark
```
