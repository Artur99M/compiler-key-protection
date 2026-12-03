#include <cstring>
#include "test_buffer.hpp"

#include <iostream>

int main() {
    examples::TestBuffer buffer;
    examples::fill_buffer(buffer);
    const auto result = examples::checksum(buffer);
    std::memset(buffer.data(), 0, buffer.size());
    std::cout << result << '\n';
}
