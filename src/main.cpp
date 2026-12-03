#include <filesystem>
#include <iostream>
#include <string>
#include <vector>

#include "analysis/Analysis.h"
#include "cli/Cli.h"
#include "compiler/CompilerSupport.h"
#include "reporting/Reporting.h"

using kga::AnalysisResult;
using kga::LoadOutcome;

int main(int argc, char* argv[]) {
    const std::vector<std::string> args(argv + 1, argv + argc);
    kga::Options options;

    if (const std::string error = kga::parse_cli(args, options); !error.empty()) {
        std::cerr << "Error: " << error << "\n";
        kga::print_help();
        return 1;
    }
    if (options.show_help) {
        kga::print_help();
        return 0;
    }

    LoadOutcome load = kga::load_module(options.input_path);
    if (!load.ok) {
        std::cerr << "Load error: " << load.error << "\n";
        return 1;
    }

    llvm::Module& module = *load.module;
    llvm::Function* function = module.getFunction(options.function_name);
    if (function == nullptr) {
        std::cerr << "Error: function '" << options.function_name << "' not found in module.\n";
        return 1;
    }

    if (std::string validation_error;
        !kga::validate_function(*function, *options.secret_arg, validation_error)) {
        std::cerr << "Error: " << validation_error << "\n";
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
            std::cerr << "Error: CSV path points to the input file.\n";
            return 1;
        } else if (error) {
            std::cerr << "Error checking CSV path: " << error.message() << "\n";
            return 1;
        }
        if (std::string csv_error; !kga::write_csv(result, *options.csv_path, csv_error)) {
            std::cerr << "Error: " << csv_error << "\n";
            return 1;
        }
    }

    return 0;
}
