#pragma once

#include <cstdint>
#include <vector>

std::vector<uint8_t> lz77_compress(const std::vector<uint8_t>& input);
std::vector<uint8_t> lz77_decompress(const std::vector<uint8_t>& input);#pragma once
