#include <llvm/Support/raw_ostream.h>

#include <filesystem>
#include <iostream>
#include <limits>
#include <optional>
#include <string>
#include <vector>

#include "analysis/Analysis.h"
#include "compiler/CompilerSupport.h"
#include "reporting/Reporting.h"

using kga::AnalysisResult;
using kga::LoadOutcome;

namespace {

struct Options {
    std::string input_path;
    std::string function_name;
    std::optional<unsigned> secret_arg;
    std::optional<std::string> csv_path;
    bool show_help = false;
};

void print_help() {
    std::cout << "Использование: keyguard-analyze input.ll "
                 "--function <имя> --secret-arg <N> [--csv <путь>] [--help]\n\n"
              << "Статический анализатор секретозависимых операций в LLVM IR.\n\n"
              << "Параметры:\n"
              << "  input.ll               Обязательный путь к текстовому LLVM IR\n"
              << "  --function <имя>       Имя функции для анализа\n"
              << "  --secret-arg <N>       Номер секретного аргумента (с нуля)\n"
              << "  --csv <путь>           Сохранить находки и ограничения в CSV\n"
              << "  --help, -h             Показать это описание\n"
              << "Параметр со значением можно записать и как --function=имя.\n";
}

bool parse_unsigned(const std::string& text, unsigned& value) {
    if (text.empty())
        return false;
    unsigned long long parsed = 0;
    for (char c : text) {
        if (c < '0' || c > '9')
            return false; // отрицательные и шестнадцатеричные
                          // значения не допускаются
        parsed = parsed * 10 + static_cast<unsigned long long>(c - '0');
        if (parsed > std::numeric_limits<unsigned>::max())
            return false;
    }
    value = static_cast<unsigned>(parsed);
    return true;
}

// Возвращает текст ошибки (пустой при успехе). --help обрабатывается отдельно,
// поэтому он работает даже без обязательных параметров.
std::string parse_cli(const std::vector<std::string>& args, Options& options) {
    for (std::size_t i = 0; i < args.size(); ++i) {
        const std::string& arg = args[i];
        if (arg == "--help" || arg == "-h") {
            options.show_help = true;
            return {};
        }

        if (arg.rfind("--", 0) != 0) {
            if (!options.input_path.empty()) {
                return "Несколько входных файлов: " + arg;
            }
            options.input_path = arg;
            continue;
        }

        const std::size_t equals = arg.find('=');
        const std::string name = arg.substr(0, equals);
        std::string value;
        if (equals != std::string::npos)
            value = arg.substr(equals + 1);

        if (name != "--function" && name != "--secret-arg" && name != "--csv") {
            return "Неизвестный параметр: " + arg;
        }

        if (equals == std::string::npos) {
            if (i + 1 >= args.size() || args[i + 1].rfind("--", 0) == 0) {
                return "Параметр " + name + " требует значения.";
            }
            value = args[++i];
        }
        if (value.empty())
            return "Параметр " + name + " требует значения.";

        if (name == "--function") {
            options.function_name = value;
        } else if (name == "--csv") {
            options.csv_path = value;
        } else {
            unsigned parsed = 0;
            if (!parse_unsigned(value, parsed)) {
                return "Некорректный номер секретного аргумента: " + value;
            }
            options.secret_arg = parsed;
        }
    }

    if (options.input_path.empty()) {
        return "Не указан обязательный входной файл (input.ll).";
    }
    if (options.function_name.empty()) {
        return "Не указана функция для анализа (--function).";
    }
    if (!options.secret_arg.has_value()) {
        return "Не указан номер секретного аргумента (--secret-arg).";
    }
    return {};
}

} // namespace

int main(int argc, char* argv[]) {
    const std::vector<std::string> args(argv + 1, argv + argc);
    Options options;

    if (const std::string error = parse_cli(args, options); !error.empty()) {
        std::cerr << "Ошибка: " << error << "\n";
        print_help();
        return 1;
    }
    if (options.show_help) {
        print_help();
        return 0;
    }

    LoadOutcome load = kga::load_module(options.input_path);
    if (!load.ok) {
        std::cerr << "Ошибка загрузки: " << load.error << "\n";
        return 1;
    }

    llvm::Module& module = *load.module;
    llvm::Function* function = module.getFunction(options.function_name);
    if (function == nullptr) {
        std::cerr << "Ошибка: функция «" << options.function_name << "» не найдена в модуле.\n";
        return 1;
    }

    if (std::string validation_error;
        !kga::validate_function(*function, *options.secret_arg, validation_error)) {
        std::cerr << "Ошибка: " << validation_error << "\n";
        return 1;
    }

    AnalysisResult result = kga::analyze_function(*function, *options.secret_arg);
    result.module_name = options.input_path;
    result.secret_arg = *options.secret_arg;

    kga::print_console_summary(result);

    if (options.csv_path.has_value()) {
        if (std::error_code error;
            std::filesystem::exists(*options.csv_path, error) &&
            std::filesystem::equivalent(options.input_path, *options.csv_path, error)) {
            std::cerr << "Ошибка: путь CSV указывает на входной файл.\n";
            return 1;
        } else if (error) {
            std::cerr << "Ошибка проверки пути CSV: " << error.message() << "\n";
            return 1;
        }
        if (std::string csv_error; !kga::write_csv(result, *options.csv_path, csv_error)) {
            std::cerr << "Ошибка: " << csv_error << "\n";
            return 1;
        }
    }

    return 0;
}
