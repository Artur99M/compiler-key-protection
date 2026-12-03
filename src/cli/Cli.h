#pragma once

#include <optional>
#include <string>
#include <vector>

namespace kga {

// Разобранные параметры командной строки для keyguard-analyze.
struct Options {
    std::string input_path;
    std::string function_name;
    std::optional<unsigned> secret_arg;
    std::optional<std::string> csv_path;
    bool show_help = false;
};

// Выводит текст использования/справки в stdout.
void print_help();

// Разбирает аргументы командной строки в `options`. Возвращает пустую строку
// при успехе или текст ошибки при неудаче. --help обрабатывается отдельно,
// поэтому работает даже без обязательных параметров.
std::string parse_cli(const std::vector<std::string>& args, Options& options);

}  // namespace kga