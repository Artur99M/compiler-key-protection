#pragma once

#include <string>

#include "analysis/AnalysisResult.h"

namespace kga {

// Выводит краткий итог анализа в консоль.
void print_console_summary(const AnalysisResult& result);

// Записывает находки и ограничения в CSV-файл по пути `csv_path`.
// Возвращает true при успехе, false — при ошибке (с сообщением в `error`).
bool write_csv(const AnalysisResult& result, const std::string& csv_path,
               std::string& error);

// Экранирует поле CSV по RFC 4180 (кавычки, запятые, переводы строк).
std::string csv_escape(const std::string& field);

}  // namespace kga