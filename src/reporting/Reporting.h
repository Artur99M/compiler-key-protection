#pragma once

#include <llvm/ADT/StringRef.h>

#include <string>

#include "analysis/AnalysisResult.h"

namespace kga {

// Выводит краткий итог анализа в консоль (на русском).
void print_console_summary(const AnalysisResult& result);

// Сохраняет находки и ограничения в CSV-файл по пути `csv_path`.
// Возвращает true при успешной записи, false — при ошибке (с сообщением в
// `error`).
bool write_csv(const AnalysisResult& result, llvm::StringRef csv_path,
               std::string& error);

// Экранирует поле CSV согласно RFC 4180 (кавычки, запятые, переводы строк).
std::string csv_escape(llvm::StringRef field);

}  // namespace kga