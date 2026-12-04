#pragma once

#include <vector>
#include <llvm/ADT/ArrayRef.h>
#include <llvm/IR/Instructions.h>

namespace kga {

// Состояние диапазонов, в которые на данном пути записывался секрет.
enum class Residue { Unseen, Zero, Public, Secret };
struct CleanupPoint {
    const llvm::Instruction* instruction;
    Residue residue;
};
std::vector<CleanupPoint> check_cleanup(
    const llvm::AllocaInst& buffer, llvm::ArrayRef<const llvm::Instruction*> writes);

}
