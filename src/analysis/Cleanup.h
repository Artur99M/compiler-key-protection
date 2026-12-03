#pragma once

#include <vector>
#include <llvm/ADT/ArrayRef.h>
#include <llvm/IR/Instructions.h>

namespace kga {

// Обычные выходы, достижимые с незатёртыми байтами локального буфера.
std::vector<const llvm::ReturnInst*> uncleared_returns(
    const llvm::AllocaInst& buffer, llvm::ArrayRef<const llvm::Instruction*> writes);

}
