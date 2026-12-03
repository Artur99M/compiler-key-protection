#include "Cli.h"

#include <iostream>
#include <limits>

namespace kga {

void print_help() {
    std::cout << "Usage: keyguard-analyze input.ll "
                 "--function <name> --secret-arg <N> [--csv <path>] [--help]\n\n"
              << "Static analyzer of secret-dependent operations in LLVM IR.\n\n"
              << "Options:\n"
              << "  input.ll               Path to textual LLVM IR (required)\n"
              << "  --function <name>      Function to analyze\n"
              << "  --secret-arg <N>       Secret argument index (zero-based)\n"
              << "  --csv <path>           Write findings and constraints to CSV\n"
              << "  --help, -h             Show this help\n"
              << "A value option can also be written as --function=name.\n";
}

namespace {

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

}  // namespace

std::string parse_cli(const std::vector<std::string>& args, Options& options) {
    for (std::size_t i = 0; i < args.size(); ++i) {
        const std::string& arg = args[i];
        if (arg == "--help" || arg == "-h") {
            options.show_help = true;
            return {};
        }

        if (arg.rfind("--", 0) != 0) {
            if (!options.input_path.empty()) {
                return "Multiple input files: " + arg;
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
            return "Unknown option: " + arg;
        }

        if (equals == std::string::npos) {
            if (i + 1 >= args.size() || args[i + 1].rfind("--", 0) == 0) {
                return "Option " + name + " requires a value.";
            }
            value = args[++i];
        }
        if (value.empty())
            return "Option " + name + " requires a value.";

        if (name == "--function") {
            options.function_name = value;
        } else if (name == "--csv") {
            options.csv_path = value;
        } else {
            unsigned parsed = 0;
            if (!parse_unsigned(value, parsed)) {
                return "Invalid secret argument index: " + value;
            }
            options.secret_arg = parsed;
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

}  // namespace kga