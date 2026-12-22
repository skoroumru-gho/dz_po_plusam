#pragma once

#include <cstdint>
#include <vector>

std::vector<uint8_t> haffman_compress(const std::vector<uint8_t>& input);
std::vector<uint8_t> haffman_decompress(const std::vector<uint8_t>& input);
