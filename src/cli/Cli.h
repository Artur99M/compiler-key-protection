#pragma once

#include <llvm/ADT/StringRef.h>

#include <optional>
#include <string>
#include <vector>

namespace kga {

// Разобранные параметры командной строки для keyguard-analyze.
// Строковые поля ссылаются на аргументы командной строки до завершения main.
struct Options {
    llvm::StringRef input_path;
    llvm::StringRef function_name;
    std::optional<unsigned> secret_arg;
    std::optional<llvm::StringRef> csv_path;
    bool check_cleanup = false;
    bool cleanup_details = false;
    bool show_help = false;
};

// Выводит текст использования/справки в stdout.
void print_help();

// Разбирает аргументы командной строки в `options`. Возвращает пустую строку
// при успехе или текст ошибки при неудаче. --help обрабатывается отдельно,
// поэтому работает даже без обязательных параметров.
std::string parse_cli(const std::vector<llvm::StringRef>& args, Options& options);

}  // пространство имён kga
