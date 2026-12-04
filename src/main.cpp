#include <llvm/Support/raw_ostream.h>
#include <llvm/ADT/StringRef.h>

#include <filesystem>
#include <string>
#include <vector>

#include "analysis/Analysis.h"
#include "cli/Cli.h"
#include "compiler/CompilerSupport.h"
#include "reporting/Reporting.h"

using kga::AnalysisResult;
using kga::LoadOutcome;
namespace fs = std::filesystem;

int main(int argc, char* argv[]) {
    const std::vector<llvm::StringRef> args(argv + 1, argv + argc);
    kga::Options options;

    if (const std::string error = kga::parse_cli(args, options); !error.empty()) {
        llvm::errs() << "Error: " << error << "\n";
        kga::print_help();
        return 1;
    }
    if (options.show_help) {
        kga::print_help();
        return 0;
    }

    AnalysisResult result;
    if (LoadOutcome load = kga::load_module(options.input_path); !load.ok) {
        llvm::errs() << "Load error: " << load.error << "\n";
        return 1;
    } else if (auto* function = load.module->getFunction(options.function_name); function == nullptr) {
        llvm::errs() << "Error: function '" << options.function_name << "' not found in module.\n";
        return 1;
    } else if (std::string validation_error;
               !kga::validate_function(*function, *options.secret_arg, validation_error)) {
        llvm::errs() << "Error: " << validation_error << "\n";
        return 1;
    } else {
        result = kga::analyze_function(*function, *options.secret_arg, options.cleanup_details);
    }
    result.module_name = options.input_path.str();
    result.secret_arg = *options.secret_arg;

    kga::print_console_summary(result);

    if (const auto& csv = options.csv_path; csv.has_value()) {
        const fs::path csv_path(csv->begin(), csv->end());
        if (std::error_code error;
            fs::exists(csv_path, error) &&
            fs::equivalent(result.module_name, csv_path, error)) {
            llvm::errs() << "Error: CSV path points to the input file.\n";
            return 1;
        } else if (error) {
            llvm::errs() << "Error checking CSV path: " << error.message() << "\n";
            return 1;
        }
        if (std::string csv_error; !kga::write_csv(result, *csv, csv_error)) {
            llvm::errs() << "Error: " << csv_error << "\n";
            return 1;
        }
    }

    if (options.check_cleanup) {
        for (const auto& record : result.records) {
            if (record.type == kga::RecordType::Finding && record.kind == kga::Kind::UnclearedBuffer)
                return 2;
        }
    }
    return 0;
}
