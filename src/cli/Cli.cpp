#include "Cli.h"

#include <llvm/ADT/Twine.h>
#include <llvm/Support/raw_ostream.h>

#include <limits>

namespace kga {

void print_help() {
    llvm::outs() << "Usage: keyguard-analyze input.ll "
                 "--function <name> --secret-arg <N> [--csv <path>] [--help]\n\n"
              << "Static analyzer of secret-dependent operations in LLVM IR.\n\n"
              << "Options:\n"
              << "  input.ll               Path to textual LLVM IR (required)\n"
              << "  --function <name>      Function to analyze\n"
              << "  --secret-arg <N>       Secret argument index (zero-based)\n"
              << "  --check-cleanup          Exit with status 2 on an uncleared_buffer finding\n"
              << "  --cleanup-details      Include per-buffer cleanup observations in CSV\n"
              << "  --csv <path>           Write findings and constraints to CSV\n"
              << "  --help, -h             Show this help\n"
              << "A value option can also be written as --function=name.\n";
}

namespace {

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

}  // анонимное пространство имён

std::string parse_cli(const std::vector<llvm::StringRef>& args, Options& options) {
    for (std::size_t i = 0; i < args.size(); ++i) {
        const llvm::StringRef arg = args[i];
        if (arg == "--help" || arg == "-h") {
            options.show_help = true;
            return {};
        }

        if (arg == "--check-cleanup") {
            options.check_cleanup = true;
            continue;
        }
        if (arg == "--cleanup-details") {
            options.cleanup_details = true;
            continue;
        }
        if (!arg.starts_with("--")) {
            if (!options.input_path.empty()) {
                return ("Multiple input files: " + arg).str();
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
            return ("Unknown option: " + arg).str();
        }

        if (equals == llvm::StringRef::npos) {
            if (i + 1 >= args.size() || args[i + 1].starts_with("--")) {
                return ("Option " + name + " requires a value.").str();
            }
            value = args[++i];
        }
        if (value.empty())
            return ("Option " + name + " requires a value.").str();

        if (name == "--function") {
            options.function_name = value;
        } else if (name == "--csv") {
            options.csv_path = value;
        } else if (unsigned parsed = 0; parse_unsigned(value, parsed)) {
            options.secret_arg = parsed;
        } else {
            return ("Invalid secret argument index: " + value).str();
        }
    }

    if (options.input_path.empty()) {
        return "Missing required input file (input.ll).";
    }
    if (options.function_name.empty()) {
        return "Missing function to analyze (--function).";
    }
    if (!options.secret_arg.has_value()) {
        return "Missing secret argument index (--secret-arg).";
    }
    return {};
}

}  // пространство имён kga
