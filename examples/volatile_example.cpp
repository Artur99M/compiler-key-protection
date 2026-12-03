#include "test_buffer.hpp"

#include <iostream>

int main() {
    examples::TestBuffer buffer;
    examples::fill_buffer(buffer);
    const auto result = examples::checksum(buffer);
    volatile unsigned char* bytes = buffer.data();
    for (std::size_t i = 0; i < buffer.size(); ++i)
        bytes[i] = 0;
    std::cout << result << '\n';
}
