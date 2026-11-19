#include <string>

int main(int argc, char* argv[]) {
    return argc == 2 && std::string(argv[1]) == "smoke" ? 0 : 1;
}
