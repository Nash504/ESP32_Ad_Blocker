#include <cstdint>
#include <fstream>
#include <iostream>
#include <string>
#include <vector>
#include "bloom.h"

static void put32(std::ofstream& out, uint32_t v) {
    out.put(static_cast<char>(v & 0xFF));
    out.put(static_cast<char>((v >> 8) & 0xFF));
    out.put(static_cast<char>((v >> 16) & 0xFF));
    out.put(static_cast<char>((v >> 24) & 0xFF));
}

int main() {
    const uint32_t sizeBits = 880000;
    const uint8_t k = 7;
    const uint32_t seed1 = 3;
    const uint32_t seed2 = 4;

    std::vector<uint8_t> store((sizeBits + 7) / 8, 0);
    BloomFilter bloom(store.data(), sizeBits, k);

    std::ifstream f("clean.txt");
    if (!f.is_open()) {
        std::cerr << "Error: Could not open clean.txt\n";
        return 1;
    }

    uint32_t count = 0;
    std::string word;
    while (f >> word) {
        bloom.add(word.c_str());
        ++count;
    }
    f.close();

    std::ofstream bf("bloom.bin", std::ios::binary);
    if (!bf.is_open()) {
        std::cerr << "Error: Could not create bloom.bin\n";
        return 1;
    }

    bf.write("BLM1", 4);
    bf.put(static_cast<char>(k));
    put32(bf, sizeBits);
    put32(bf, seed1);
    put32(bf, seed2);
    put32(bf, count);
    bf.write(reinterpret_cast<const char*>(store.data()), store.size());
    bf.close();

    std::cout << "Names: " << count << "\n";
    std::cout << "Board bytes: " << store.size() << "\n";
    std::cout << "File bytes should be: " << 21 + store.size() << "\n";
}