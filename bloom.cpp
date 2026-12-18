#include "bloom.h"
#include "xxhash.h"
#include <cstring>
BloomFilter::BloomFilter(uint8_t *b, size_t s, int kk)
    : bits(b), sizeBits(s), k(kk) {}

void BloomFilter::add(const char *name) {
  uint32_t h1 = XXH32(name, strlen(name), 3);
  uint32_t h2 = XXH32(name, strlen(name), 4);
  for (int i = 0; i < k; ++i) {
    size_t p = (h1 + i * h2) % sizeBits;
    bits[p / 8] |= (1 << (p % 8));
  }
}

bool BloomFilter::maybe(const char *name) {
  uint32_t h1 = XXH32(name, strlen(name), 3);
  uint32_t h2 = XXH32(name, strlen(name), 4);
  for (int i = 0; i < k; ++i) {
    size_t p = (h1 + i * h2) % sizeBits;
    if (!(bits[p / 8] & (1 << (p % 8)))) {
      return false;
    }
  }
  return true;
}