#pragma once
#include <cstddef>
#include <cstdint>
#include <vector>
// PKWARE DCL "explode". Returns false on malformed input; `used` = consumed bytes.
bool dclExplode(const uint8_t* in, size_t n, std::vector<uint8_t>& out, size_t* used = nullptr);
