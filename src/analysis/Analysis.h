#pragma once

#include <llvm/IR/Function.h>

#include "AnalysisResult.h"

namespace kga {

// Проводит анализ функции `fn` с секретным аргументом `secret_arg` (с нуля)
// и прямых вызовов, которым передаётся секретный вход.
// Возвращает результат: набор находок (секретозависимые переходы и адреса) и
// ограничений (неизвестные вызовы, ассемблерные вставки, неподдерживаемая память).
AnalysisResult analyze_function(llvm::Function& fn, unsigned secret_arg, bool cleanup_details = false);

}  // пространство имён kga