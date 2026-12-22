#pragma once
#include <vector>
#include <cstdint>
#include <string>
#include "Arithmetic.h" 
#include "Haffman.h" 
#include "LZ77.h" 
#include "deflate.h" 
#include "RLE.h" 

struct Algorithm {
    std::string name;
    std::vector<uint8_t> (*compress)(const std::vector<uint8_t>&);
    std::vector<uint8_t> (*decompress)(const std::vector<uint8_t>&);
};


inline std::vector<Algorithm> GetAlgorithms() {
    return {
        {"Haffman",    haffman_compress,    haffman_decompress},
        {"LZ77",       lz77_compress,       lz77_decompress},
       {"DEFLATE",    deflate_compress,    deflate_decompress},
        {"Arithmetic", arithmetic_compress, arithmetic_decompress},
        {"RLE", rle_compress, rle_decompress}
    };
}
