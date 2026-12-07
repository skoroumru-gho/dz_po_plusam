#include "Arithmetic.h"

#include <algorithm>
#include <array>
#include <cstddef>
#include <optional>
#include <stdexcept>

namespace {

constexpr std::size_t alphabetSize = 256;
constexpr uint32_t maxFrequencySum = 16000;
constexpr uint64_t half = uint64_t{1} << 31;
constexpr uint64_t quarter = half / 2;
constexpr uint64_t threeQuarters = half + quarter;
constexpr uint64_t maxCode = 2 * half - 1;

using Bytes = std::vector<uint8_t>;
using Frequencies = std::array<uint32_t, alphabetSize>;
using Cumulative = std::array<uint32_t, alphabetSize + 1>;

Cumulative cumulativeFrequencies(const Frequencies& frequencies) {
    Cumulative cumulative{};
    for (std::size_t symbol = 0; symbol < frequencies.size(); ++symbol) {
        cumulative[symbol + 1] = cumulative[symbol] + frequencies[symbol];
    }
    return cumulative;
}

void writeNumber(Bytes& output, uint64_t value, unsigned byteCount) {
    for (unsigned i = 0; i < byteCount; ++i) {
        output.push_back(static_cast<uint8_t>(value & 0xFF));
        value >>= 8;
    }
}

uint64_t readNumber(const Bytes& input, std::size_t& offset, unsigned byteCount) {
    if (input.size() - offset < byteCount) {
        throw std::invalid_argument("Incomplete arithmetic coding header");
    }
    uint64_t value = 0;
    for (unsigned i = 0; i < byteCount; ++i) {
        value |= uint64_t{input[offset++]} << (8 * i);
    }
    return value;
}

struct Interval {
    uint64_t low = 0;
    uint64_t high = maxCode;

    uint64_t width() const {
        return high - low + 1;
    }

    void select(std::size_t symbol, const Cumulative& cumulative) {
        const uint64_t range = width();
        high = low + range * cumulative[symbol + 1] / cumulative.back() - 1;
        low += range * cumulative[symbol] / cumulative.back();
    }

    // Сжатие и распаковка расширяют интервал по одним и тем же правилам
    std::optional<uint64_t> shiftOrigin() const {
        if (high < half) {
            return 0;
        }
        if (low >= half) {
            return half;
        }
        if (low >= quarter && high < threeQuarters) {
            return quarter;
        }
        return std::nullopt;
    }

    void shift(uint64_t origin) {
        low = 2 * (low - origin);
        high = 2 * (high - origin) + 1;
    }
};

}

std::vector<uint8_t> arithmetic_compress(const std::vector<uint8_t>& input) {
    if (input.empty()) {
        return {};
    }

    std::array<uint64_t, alphabetSize> counts{};
    for (uint8_t symbol : input) {
        ++counts[symbol];
    }

    // Уменьшаем большие частоты, сохраняя каждый встретившийся байт.
    const uint64_t scale = input.size() / maxFrequencySum + 1;
    Frequencies frequencies{};
    unsigned symbolCount = 0;
    for (std::size_t symbol = 0; symbol < counts.size(); ++symbol) {
        if (counts[symbol] != 0) {
            frequencies[symbol] = static_cast<uint32_t>(
                std::max(uint64_t{1}, counts[symbol] / scale));
            ++symbolCount;
        }
    }

    // Заголовок хранит исходный размер и пары «байт, частота».
    Bytes output;
    writeNumber(output, input.size(), 8);
    writeNumber(output, symbolCount, 2);
    for (std::size_t symbol = 0; symbol < frequencies.size(); ++symbol) {
        if (frequencies[symbol] != 0) {
            output.push_back(static_cast<uint8_t>(symbol));
            writeNumber(output, frequencies[symbol], 2);
        }
    }

    unsigned bitPosition = 0;
    const auto writeBit = [&](bool bit) {
        if (bitPosition == 0) {
            output.push_back(0);
        }
        output.back() |= static_cast<uint8_t>(bit << (7 - bitPosition));
        bitPosition = (bitPosition + 1) % 8;
    };

    std::size_t pending = 0;
    const auto writeResolvedBit = [&](bool bit) {
        writeBit(bit);
        while (pending != 0) {
            writeBit(!bit);
            --pending;
        }
    };

    const auto cumulative = cumulativeFrequencies(frequencies);
    Interval interval;
    for (uint8_t symbol : input) {
        interval.select(symbol, cumulative);
        while (const auto origin = interval.shiftOrigin()) {
            if (*origin == quarter) {
                // Интервал пересекает середину, поэтому откладываем запись бита.
                ++pending;
            } else {
                writeResolvedBit(*origin == half);
            }
            interval.shift(*origin);
        }
    }

    ++pending;
    writeResolvedBit(interval.low >= quarter);
    // Четыре нулевых байта дополняют 32-битное окно декодера в конце потока.
    output.insert(output.end(), 4, 0);
    return output;
}

std::vector<uint8_t> arithmetic_decompress(const std::vector<uint8_t>& input) {
    if (input.empty()) {
        return {};
    }

    std::size_t offset = 0;
    const uint64_t originalSize = readNumber(input, offset, 8);
    const uint64_t symbolCount = readNumber(input, offset, 2);
    Bytes output;
    if (originalSize > output.max_size() || symbolCount == 0 ||
        symbolCount > alphabetSize || symbolCount > originalSize) {
        throw std::invalid_argument("Invalid arithmetic coding header");
    }

    Frequencies frequencies{};
    for (uint64_t i = 0; i < symbolCount; ++i) {
        const auto symbol = readNumber(input, offset, 1);
        const auto frequency = readNumber(input, offset, 2);
        if (frequency == 0 || frequencies[symbol] != 0) {
            throw std::invalid_argument("Invalid arithmetic coding frequency");
        }
        frequencies[symbol] = static_cast<uint32_t>(frequency);
    }
    const auto cumulative = cumulativeFrequencies(frequencies);
    if (cumulative.back() > maxFrequencySum + alphabetSize ||
        input.size() - offset < 5) {
        throw std::invalid_argument("Invalid arithmetic coding stream");
    }

    unsigned bitPosition = 0;
    const auto readBit = [&]() {
        if (offset == input.size()) {
            throw std::invalid_argument("Incomplete arithmetic coding payload");
        }
        const uint64_t bit = (input[offset] >> (7 - bitPosition)) & 1;
        bitPosition = (bitPosition + 1) % 8;
        if (bitPosition == 0) {
            ++offset;
        }
        return bit;
    };

    uint64_t code = 0;
    for (unsigned i = 0; i < 32; ++i) {
        code = (code << 1) | readBit();
    }

    Interval interval;
    for (uint64_t i = 0; i < originalSize; ++i) {
        const uint64_t index =
            ((code - interval.low + 1) * cumulative.back() - 1) / interval.width();
        const auto next = std::upper_bound(cumulative.begin(), cumulative.end(), index);
        const auto symbol = static_cast<std::size_t>(next - cumulative.begin() - 1);
        output.push_back(static_cast<uint8_t>(symbol));
        interval.select(symbol, cumulative);

        while (const auto origin = interval.shiftOrigin()) {
            interval.shift(*origin);
            code = 2 * (code - *origin) + readBit();
        }
    }
    return output;
}
