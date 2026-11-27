#include "Reporting.h"

#include <llvm/Support/raw_ostream.h>

#include <fstream>
#include <string>

namespace kga {

namespace {

const char kLineEnding[] = "\r\n"; // RFC 4180

} // namespace

std::string csv_escape(const std::string& field) {
    bool needs_quoting = false;
    for (char c : field) {
        if (c == ',' || c == '"' || c == '\n' || c == '\r') {
            needs_quoting = true;
            break;
        }
    }
    if (!needs_quoting)
        return field;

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
    llvm::outs() << "Модуль: " << result.module_name << "\n";
    llvm::outs() << "Функция: " << result.function_name << "\n";
    llvm::outs() << "Секретный аргумент: №" << result.secret_arg << "\n";

    if (const auto finding_count = result.findings(); finding_count == 0) {
        llvm::outs() << "Зависимости не обнаружены в пределах модели анализа.\n";
    } else {
        llvm::outs() << "Найдено секретозависимых операций: " << finding_count << "\n";
        // Фиксированный порядок классов обеспечивает воспроизводимость сводки.
        const Kind finding_kinds[] = {Kind::SecretBranch, Kind::SecretSwitch, Kind::SecretAddress};
        for (Kind kind : finding_kinds) {
            std::size_t count = 0;
            for (const Record& record : result.records) {
                if (record.type == RecordType::Finding && record.kind == kind)
                    ++count;
            }
            if (count != 0) {
                llvm::outs() << "  " << kind_to_string(kind) << ": " << count << "\n";
            }
        }
    }

    const auto constraint_count = result.constraints();
    llvm::outs() << "Ограничений анализа: " << constraint_count << "\n";
    if (constraint_count != 0) {
        const Kind constraint_kinds[] = {Kind::UnknownCall, Kind::InlineAsm, Kind::UnsupportedMemoryAccess,
                                         Kind::AnalysisLimit};
        for (Kind kind : constraint_kinds) {
            std::size_t count = 0;
            for (const Record& record : result.records) {
                if (record.type == RecordType::Constraint && record.kind == kind) {
                    ++count;
                }
            }
            if (count != 0) {
                llvm::outs() << "  " << kind_to_string(kind) << ": " << count << "\n";
            }
        }
    }
}

bool write_csv(const AnalysisResult& result, const std::string& csv_path, std::string& error) {
    // Бинарный режим и явные CRLF дают одинаковый файл на всех платформах.
    std::ofstream output(csv_path, std::ios::out | std::ios::trunc | std::ios::binary);
    if (!output.is_open()) {
        error = "Не удалось открыть файл для записи: " + csv_path;
        return false;
    }

    output << "record_type,function,kind,instruction,source_file,source_line,"
              "description"
           << kLineEnding;

    for (const Record& record : result.records) {
        const std::string record_type = record.type == RecordType::Finding ? "finding" : "constraint";
        output << csv_escape(record_type) << ',' << csv_escape(record.function) << ','
               << csv_escape(kind_to_string(record.kind)) << ',' << csv_escape(record.instruction) << ','
               << csv_escape(record.source_file) << ',' << std::to_string(record.source_line) << ','
               << csv_escape(record.description) << kLineEnding;
        if (!output) {
            error = "Ошибка при записи CSV-файла: " + csv_path;
            return false;
        }
    }

    output.flush();
    if (!output) {
        error = "Ошибка при записи CSV-файла: " + csv_path;
        return false;
    }
    return true;
}

} // namespace kga
