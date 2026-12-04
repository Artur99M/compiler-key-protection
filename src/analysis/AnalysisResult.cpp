#include "AnalysisResult.h"

namespace kga {

std::size_t AnalysisResult::findings() const {
  std::size_t count = 0;
  for (const Record& record : records) {
    if (record.type == RecordType::Finding) ++count;
  }
  return count;
}

std::size_t AnalysisResult::constraints() const {
  std::size_t count = 0;
  for (const Record& record : records) {
    if (record.type == RecordType::Constraint) ++count;
  }
  return count;
}

void AnalysisResult::append_record(const Record& record) {
  records.push_back(record);
}

llvm::StringRef kind_to_string(Kind kind) {
  switch (kind) {
    case Kind::SecretBranch:
      return "secret_branch";
    case Kind::SecretSwitch:
      return "secret_switch";
    case Kind::SecretAddress:
      return "secret_address";
    case Kind::SecretSelect:
      return "secret_select";
    case Kind::SecretIndirectCall:
      return "secret_indirect_call";
    case Kind::SecretMemoryLength:
      return "secret_memory_length";
    case Kind::UnclearedBuffer:
      return "uncleared_buffer";
    case Kind::BufferCleanup:
      return "buffer_cleanup";
    case Kind::SecretOutput:
      return "secret_output";
    case Kind::SecretOutputLength:
      return "secret_output_length";
    case Kind::SecretMask:
      return "secret_mask";
    case Kind::SecretAllocationSize:
      return "secret_allocation_size";
    case Kind::UnknownCall:
      return "unknown_call";
    case Kind::InlineAsm:
      return "inline_asm";
    case Kind::UnsupportedMemoryAccess:
      return "unsupported_memory_access";
  }
  return "unknown";
}

}  // пространство имён kga