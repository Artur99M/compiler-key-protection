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

std::string kind_to_string(Kind kind) {
  switch (kind) {
    case Kind::SecretBranch:
      return "secret_branch";
    case Kind::SecretSwitch:
      return "secret_switch";
    case Kind::SecretAddress:
      return "secret_address";
    case Kind::UnknownCall:
      return "unknown_call";
    case Kind::InlineAsm:
      return "inline_asm";
    case Kind::UnsupportedMemoryAccess:
      return "unsupported_memory_access";
    case Kind::AnalysisLimit:
      return "analysis_limit";
  }
  return "unknown";
}

}  // namespace kga