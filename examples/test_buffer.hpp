#pragma once

#include <array>

namespace examples {

using TestBuffer = std::array<unsigned char, 32>;

void fill_buffer(TestBuffer& buffer);
unsigned checksum(const TestBuffer& buffer);

}
