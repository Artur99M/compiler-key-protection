#pragma once

#include <string>

#include <llvm/ADT/StringRef.h>
#include <llvm/IR/Module.h>

namespace kga {

// Результат загрузки модуля. При неудаче сообщение об ошибке (на русском),
// а указатели остаются пустыми.
struct LoadOutcome {
  bool ok = false;
  std::string error;                 // причина неудачи (русский текст)
  std::unique_ptr<llvm::LLVMContext> context;
  std::unique_ptr<llvm::Module> module;
};

// Загружает текстовый LLVM IR из файла `ir_path` (поддерживаются пути с
// пробелами). Проверяет читаемость файла и корректность IR. При ошибке
// возвращает ok=false и понятную диагностику.
LoadOutcome load_module(const llvm::StringRef ir_path);

// Находит функцию `fn_name` и проверяет, что у неё есть тело, а аргумент
// `secret_arg` (с нуля) существует и имеет целочисленный тип.
// Возвращает false и понятную диагностику при нарушении любого условия.
bool validate_function(llvm::Function& fn, unsigned secret_arg,
                       std::string& error);

}  // namespace kga