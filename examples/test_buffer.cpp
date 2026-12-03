#include "test_buffer.hpp"

namespace examples {

void fill_buffer(TestBuffer& buffer) {
    unsigned value = 1;
    for (auto& byte : buffer) {
        byte = static_cast<unsigned char>(value++);
    }
}

unsigned checksum(const TestBuffer& buffer) {
    unsigned result = 0;
    for (const auto byte : buffer)
        result += byte;
    return result;
}

}
