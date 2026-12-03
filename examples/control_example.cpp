#include "test_buffer.hpp"

#include <iostream>

int main() {
    examples::TestBuffer buffer;
    examples::fill_buffer(buffer);
    const auto result = examples::checksum(buffer);
    std::cout << result << '\n';
}
