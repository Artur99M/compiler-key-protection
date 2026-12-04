#include "Reporting.h"

#include <llvm/ADT/Twine.h>
#include <llvm/Support/FileSystem.h>
#include <llvm/Support/raw_ostream.h>

#include <algorithm>
#include <string>

namespace kga {

namespace {

const char kLineEnding[] = "\r\n"; // Окончание строки по RFC 4180.

} // анонимное пространство имён

std::string csv_escape(llvm::StringRef field) {
    if (const auto special = field.find_first_of(",\"\n\r"); special == llvm::StringRef::npos)
        return field.str();

    std::string escaped;
    escaped.reserve(field.size() + 2);
    escaped.push_back('"');
    for (char c : field) {
        if (c == '"') {
            escaped.push_back('"');
            escaped.push_back('"');
        } else {
            escaped.push_back(c);
        }
    }
    escaped.push_back('"');
    return escaped;
}

void print_console_summary(const AnalysisResult& result) {
    llvm::outs() << "Module: " << result.module_name << "\n";
    llvm::outs() << "Function: " << result.function_name << "\n";
    llvm::outs() << "Secret argument: #" << result.secret_arg << "\n";

    if (const auto finding_count = result.findings(); finding_count == 0) {
        llvm::outs() << "No dependencies detected within the analysis model.\n";
    } else {
        llvm::outs() << "Secret-dependent operations found: " << finding_count << "\n";
        // Фиксированный порядок классов обеспечивает воспроизводимость сводки.
        const Kind finding_kinds[] = {Kind::SecretBranch, Kind::SecretSwitch, Kind::SecretAddress,
                                      Kind::SecretSelect, Kind::SecretIndirectCall, Kind::SecretMemoryLength,
                                      Kind::UnclearedBuffer, Kind::SecretOutput, Kind::SecretOutputLength,
                                      Kind::SecretMask, Kind::SecretAllocationSize};
        for (Kind kind : finding_kinds) {
            if (const auto count = std::count_if(result.records.begin(), result.records.end(), [kind](const Record& record) {
                    return record.type == RecordType::Finding && record.kind == kind;
                }); count != 0) {
                llvm::outs() << "  " << kind_to_string(kind) << ": " << count << "\n";
            }
        }
    }

    const auto constraint_count = result.constraints();
    llvm::outs() << "Analysis constraints: " << constraint_count << "\n";
    if (constraint_count != 0) {
        const Kind constraint_kinds[] = {Kind::UnknownCall, Kind::InlineAsm, Kind::UnsupportedMemoryAccess};
        for (Kind kind : constraint_kinds) {
            if (const auto count = std::count_if(result.records.begin(), result.records.end(), [kind](const Record& record) {
                    return record.type == RecordType::Constraint && record.kind == kind;
                }); count != 0) {
                llvm::outs() << "  " << kind_to_string(kind) << ": " << count << "\n";
            }
        }
    }
}

bool write_csv(const AnalysisResult& result, llvm::StringRef csv_path, std::string& error) {
    // Бинарный режим и явные CRLF дают одинаковый файл на всех платформах.
    if (int fd; llvm::sys::fs::openFileForWrite(csv_path, fd)) {
        error = ("Could not open file for writing: " + csv_path).str();
        return false;
    } else {
        llvm::raw_fd_ostream output(fd, /*shouldClose=*/true);
        output << "record_type,function,kind,instruction,source_file,source_line,"
                  "description"
               << kLineEnding;

        for (const Record& record : result.records) {
            const llvm::StringRef record_type = record.type == RecordType::Observation ? "observation" :
                                                record.type == RecordType::Finding ? "finding" : "constraint";
            output << csv_escape(record_type) << ',' << csv_escape(record.function) << ','
                   << csv_escape(kind_to_string(record.kind)) << ',' << csv_escape(record.instruction) << ','
                   << csv_escape(record.source_file) << ',' << record.source_line << ','
                   << csv_escape(record.description) << kLineEnding;
        }

        output.close();
        if (output.has_error()) {
            output.clear_error();
            error = ("Error writing CSV file: " + csv_path).str();
            return false;
        }
        return true;
    }
}

} // пространство имён kga
