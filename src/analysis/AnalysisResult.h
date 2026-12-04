#pragma once

#include <llvm/ADT/StringRef.h>

#include <cstddef>
#include <string>
#include <vector>

namespace kga {

enum class RecordType { Finding, Constraint, Observation };

enum class Kind {
  SecretBranch,                // секретозависимое условие условного перехода (br)
  SecretSwitch,                // секретозависимое выбирающее значение switch
  SecretAddress,               // секретозависимый адрес чтения или записи
  SecretSelect,
  SecretIndirectCall,
  SecretMemoryLength,
  UnclearedBuffer,
  BufferCleanup,
  SecretOutput,
  SecretOutputLength,
  SecretMask,
  SecretAllocationSize,
  UnknownCall,                 // ограничение: неизвестный вызов
  InlineAsm,                   // ограничение: ассемблерная вставка
  UnsupportedMemoryAccess      // ограничение: неподдерживаемый доступ к памяти
};

// У одной записи есть тип (находка или ограничение), класс зависимости,
// инструкция и описание.
// Для ограничений kind — вид ограничения
//   unknown_call / inline_asm / unsupported_memory_access.
struct Record {
  RecordType type = RecordType::Finding;
  Kind kind = Kind::SecretBranch;
  std::string function;      // имя анализируемой функции
  std::string instruction;   // текстовое представление IR-инструкции
  std::string source_file;   // из отладочной информации, иначе пустая строка
  unsigned source_line = 0;  // из отладочной информации, иначе 0
  std::string description;   // человекочитаемое описание
};

struct AnalysisResult {
  std::string module_name;    // имя модуля (файла)
  std::string function_name;  // имя анализируемой функции
  unsigned secret_arg = 0;    // номер секретного аргумента (с нуля)
  std::vector<Record> records;

  std::size_t findings() const;
  std::size_t constraints() const;
  void append_record(const Record& record);
};

// Человекочитаемые строки классов/ограничений (для CSV и консоли).
llvm::StringRef kind_to_string(Kind kind);

}  // пространство имён kga
