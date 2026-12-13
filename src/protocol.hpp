#pragma once
#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

constexpr uint32_t MAX_FRAME = 1024 * 1024;
inline uint32_t decode_le32(const unsigned char h[4]) {
    return uint32_t(h[0]) | (uint32_t(h[1]) << 8) | (uint32_t(h[2]) << 16) | (uint32_t(h[3]) << 24);
}
inline void encode_le32(uint32_t n, unsigned char h[4]) {
    h[0] = n & 255; h[1] = (n >> 8) & 255; h[2] = (n >> 16) & 255; h[3] = (n >> 24) & 255;
}
inline std::vector<unsigned char> frame(const std::string& s) {
    std::vector<unsigned char> out(4 + s.size());
    encode_le32(static_cast<uint32_t>(s.size()), out.data());
    for (size_t i = 0; i < s.size(); ++i) out[4 + i] = static_cast<unsigned char>(s[i]);
    return out;
}
