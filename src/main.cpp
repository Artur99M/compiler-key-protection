#include <llvm/ADT/Twine.h>
#include <llvm/Support/raw_ostream.h>
#include <llvm/ADT/StringRef.h>

#include <filesystem>
#include <limits>
#include <optional>
#include <string>
#include <vector>

#include "analysis/Analysis.h"
#include "compiler/CompilerSupport.h"
#include "reporting/Reporting.h"

using kga::AnalysisResult;
using kga::LoadOutcome;
namespace fs = std::filesystem;

namespace {

// Text fields borrow command-line arguments for the lifetime of main.
struct Options {
    llvm::StringRef input_path;
    llvm::StringRef function_name;
    std::optional<unsigned> secret_arg;
    std::optional<llvm::StringRef> csv_path;
    bool show_help = false;
};

void print_help() {
    llvm::outs() << "Использование: keyguard-analyze input.ll "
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

bool parse_unsigned(llvm::StringRef text, unsigned& value) {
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
std::string parse_cli(const std::vector<llvm::StringRef>& args, Options& options) {
    for (std::size_t i = 0; i < args.size(); ++i) {
        const llvm::StringRef arg = args[i];
        if (arg == "--help" || arg == "-h") {
            options.show_help = true;
            return {};
        }

        if (!arg.starts_with("--")) {
            if (!options.input_path.empty()) {
                return ("Несколько входных файлов: " + arg).str();
            }
            options.input_path = arg;
            continue;
        }

        const std::size_t equals = arg.find('=');
        const llvm::StringRef name = arg.substr(0, equals);
        llvm::StringRef value;
        if (equals != llvm::StringRef::npos)
            value = arg.substr(equals + 1);

        if (name != "--function" && name != "--secret-arg" && name != "--csv") {
            return ("Неизвестный параметр: " + arg).str();
        }

        if (equals == llvm::StringRef::npos) {
            if (i + 1 >= args.size() || args[i + 1].starts_with("--")) {
                return ("Параметр " + name + " требует значения.").str();
            }
            value = args[++i];
        }
        if (value.empty())
            return ("Параметр " + name + " требует значения.").str();

        if (name == "--function") {
            options.function_name = value;
        } else if (name == "--csv") {
            options.csv_path = value;
        } else if (unsigned parsed = 0; parse_unsigned(value, parsed)) {
            options.secret_arg = parsed;
        } else {
            return ("Некорректный номер секретного аргумента: " + value).str();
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
    const std::vector<llvm::StringRef> args(argv + 1, argv + argc);
    Options options;

    if (const std::string error = parse_cli(args, options); !error.empty()) {
        llvm::errs() << "Ошибка: " << error << "\n";
        print_help();
        return 1;
    }
    if (options.show_help) {
        print_help();
        return 0;
    }

    AnalysisResult result;
    if (LoadOutcome load = kga::load_module(options.input_path); !load.ok) {
        llvm::errs() << "Ошибка загрузки: " << load.error << "\n";
        return 1;
    } else if (auto* function = load.module->getFunction(options.function_name); function == nullptr) {
        llvm::errs() << "Ошибка: функция «" << options.function_name << "» не найдена в модуле.\n";
        return 1;
    } else if (std::string validation_error;
               !kga::validate_function(*function, *options.secret_arg, validation_error)) {
        llvm::errs() << "Ошибка: " << validation_error << "\n";
        return 1;
    } else {
        result = kga::analyze_function(*function, *options.secret_arg);
    }
    result.module_name = options.input_path.str();
    result.secret_arg = *options.secret_arg;

    kga::print_console_summary(result);

    if (const auto& csv = options.csv_path; csv.has_value()) {
        const fs::path csv_path(csv->begin(), csv->end());
        if (std::error_code error;
            fs::exists(csv_path, error) &&
            fs::equivalent(result.module_name, csv_path, error)) {
            llvm::errs() << "Ошибка: путь CSV указывает на входной файл.\n";
            return 1;
        } else if (error) {
            llvm::errs() << "Ошибка проверки пути CSV: " << error.message() << "\n";
            return 1;
        }
        if (std::string csv_error; !kga::write_csv(result, *csv, csv_error)) {
            llvm::errs() << "Ошибка: " << csv_error << "\n";
            return 1;
        }
    }

    return 0;
}
