#pragma once
#include <stdint.h>
#include <stddef.h>

class BloomFilter {
 public:
  BloomFilter(uint8_t* bits, size_t sizeBits, int k);
  void add(const char* name);
  bool maybe(const char* name);
 private:
  uint8_t* bits;
  size_t sizeBits;
  int k;
};