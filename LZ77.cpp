#include "LZ77.h"

#include <cstdint>
#include <cstring>
#include <stdexcept>
#include <vector>

namespace {

    constexpr size_t WINDOW_SIZE = 4096;
    constexpr size_t MAX_MATCH = 255;

    struct Token {
        uint16_t offset;
        uint16_t length;
        uint8_t next;
    };

    std::vector<Token> lz77CompressImpl(const std::vector<uint8_t>& data) {
        std::vector<Token> tokens;
        size_t pos = 0;

        while (pos < data.size()) {
            size_t bestLength = 0;
            size_t bestOffset = 0;

            size_t windowStart = (pos > WINDOW_SIZE) ? pos - WINDOW_SIZE : 0;

            for (size_t i = windowStart; i < pos; ++i) {
                size_t length = 0;

                while (length < MAX_MATCH &&
                    pos + length + 1 < data.size() &&
                    data[i + length] == data[pos + length]) {
                    ++length;
                }

                if (length > bestLength) {
                    bestLength = length;
                    bestOffset = pos - i;
                }
            }

            Token token;
            token.offset = static_cast<uint16_t>(bestOffset);
            token.length = static_cast<uint16_t>(bestLength);
            token.next = data[pos + bestLength];
            tokens.push_back(token);

            pos += bestLength + 1;
        }

        return tokens;
    }

    std::vector<uint8_t> lz77DecompressImpl(const std::vector<Token>& tokens) {
        std::vector<uint8_t> result;

        for (const Token& token : tokens) {
            if (token.offset == 0 && token.length > 0) {
                throw std::runtime_error("файл повреждён: нулевое смещение");
            }
            if (token.offset > result.size()) {
                throw std::runtime_error("файл повреждён: смещение больше уже распакованных данных");
            }

            size_t start = result.size() - token.offset;

            for (size_t i = 0; i < token.length; ++i) {
                result.push_back(result[start + i]);
            }

            result.push_back(token.next);
        }

        return result;
    }

} // namespace

std::vector<uint8_t> lz77_compress(const std::vector<uint8_t>& input) {
    if (input.empty()) return {};

    std::vector<Token> tokens = lz77CompressImpl(input);

    // Формат: [кол-во токенов (4 байта)] + [токены по 5 байт]
    std::vector<uint8_t> output;
    output.reserve(4 + tokens.size() * 5);

    uint32_t tokenCount = static_cast<uint32_t>(tokens.size());
    for (int i = 0; i < 4; ++i) {
        output.push_back(static_cast<uint8_t>((tokenCount >> (8 * i)) & 0xFF));
    }

    for (const Token& t : tokens) {
        output.push_back(static_cast<uint8_t>(t.offset & 0xFF));
        output.push_back(static_cast<uint8_t>((t.offset >> 😍 & 0xFF));
        output.push_back(static_cast<uint8_t>(t.length & 0xFF));
        output.push_back(static_cast<uint8_t>((t.length >> 😍 & 0xFF));
        output.push_back(t.next);
    }

    return output;
}

std::vector<uint8_t> lz77_decompress(const std::vector<uint8_t>& input) {
    if (input.empty()) return {};

    if (input.size() < 4) {
        throw std::runtime_error("файл повреждён: слишком короткий");
    }

    uint32_t tokenCount = 0;
    for (int i = 0; i < 4; ++i) {
        tokenCount |= static_cast<uint32_t>(input[i]) << (8 * i);
    }

    if (input.size() != 4 + static_cast<size_t>(tokenCount) * 5) {
        throw std::runtime_error("файл повреждён: неверный размер");
    }

    std::vector<Token> tokens;
    tokens.reserve(tokenCount);

    size_t offset = 4;
    for (uint32_t i = 0; i < tokenCount; ++i) {
        Token t{};
        t.offset = static_cast<uint16_t>(input[offset] | (input[offset + 1] << 8));
        t.length = static_cast<uint16_t>(input[offset + 2] | (input[offset + 3] << 8));
        t.next = input[offset + 4];
        offset += 5;
        tokens.push_back(t);
    }

    return lz77DecompressImpl(tokens);
}