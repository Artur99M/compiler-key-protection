#ifdef HAVE_MEMSET_S
#define __STDC_WANT_LIB_EXT1__ 1
#endif
#include <string.h>
#include "test_buffer.hpp"

#include <iostream>

int main() {
    examples::TestBuffer buffer;
    examples::fill_buffer(buffer);
    const auto result = examples::checksum(buffer);
#ifdef HAVE_MEMSET_S
    if (memset_s(buffer.data(), buffer.size(), 0, buffer.size()) != 0)
        return 1;
#else
    explicit_bzero(buffer.data(), buffer.size());
#endif
    std::cout << result << '\n';
}
