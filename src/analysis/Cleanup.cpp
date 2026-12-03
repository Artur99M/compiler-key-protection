#include "Cleanup.h"

#include <algorithm>
#include <map>
#include <set>
#include <llvm/Analysis/ValueTracking.h>
#include <llvm/IR/CFG.h>
#include <llvm/IR/IntrinsicInst.h>
#include <llvm/IR/Module.h>

namespace kga {
namespace {
struct Access {
    const llvm::Value* address = nullptr;
    uint64_t size = 0;
    bool zero = false;
};

Access memory_access(const llvm::Instruction& inst, const llvm::DataLayout& layout) {
    if (const auto* store = llvm::dyn_cast<llvm::StoreInst>(&inst)) {
        const auto* value = store->getValueOperand();
        const auto size = layout.getTypeStoreSize(value->getType());
        const auto* constant = llvm::dyn_cast<llvm::ConstantInt>(value);
        return {store->getPointerOperand(), size.isScalable() ? 0 : size.getFixedValue(),
                constant && constant->isZero()};
    }
    const auto* call = llvm::dyn_cast<llvm::CallBase>(&inst);
    if (!call)
        return {};
    if (const auto* mem = llvm::dyn_cast<llvm::AnyMemIntrinsic>(call)) {
        const auto* length = llvm::dyn_cast<llvm::ConstantInt>(mem->getLength());
        const auto* fill = llvm::dyn_cast<llvm::AnyMemSetInst>(mem);
        const auto* byte = fill ? llvm::dyn_cast<llvm::ConstantInt>(fill->getValue()) : nullptr;
        return {mem->getRawDest(), length ? length->getLimitedValue() : 0, byte && byte->isZero()};
    }
    if (const auto* fn = call->getCalledFunction(); fn && fn->isDeclaration() &&
        fn->getName() == "explicit_bzero" && call->arg_size() == 2) {
        if (const auto* size = llvm::dyn_cast<llvm::ConstantInt>(call->getArgOperand(1)))
            return {call->getArgOperand(0), size->getLimitedValue(), true};
    }
    return {};
}
}

std::vector<const llvm::ReturnInst*> uncleared_returns(
    const llvm::AllocaInst& buffer, llvm::ArrayRef<const llvm::Instruction*> writes) {
    const auto& layout = buffer.getModule()->getDataLayout();
    const auto size = buffer.getAllocationSize(layout);
    if (!size || size->isScalable() || !size->getFixedValue())
        return {};
    const uint64_t end = size->getFixedValue();
    struct Event {
        uint64_t first, last;
        bool dirty;
    };
    std::map<const llvm::Instruction*, Event> events;
    std::set<uint64_t> boundaries{0, end};
    const auto& fn = *buffer.getFunction();
    for (const auto& block : fn) {
        for (const auto& inst : block) {
            const bool dirty = llvm::is_contained(writes, &inst);
            const auto access = memory_access(inst, layout);
            if (!dirty && !access.zero)
                continue;
            int64_t offset = 0;
            Event event{0, end, dirty};
            if (access.address && access.address->getType()->isPointerTy() && access.size &&
                llvm::GetPointerBaseWithConstantOffset(access.address, offset, layout) == &buffer &&
                offset >= 0 && static_cast<uint64_t>(offset) < end) {
                event.first = offset;
                event.last = event.first + std::min(access.size, end - event.first);
            } else if (!dirty) {
                continue;
            }
            events.emplace(&inst, event);
            boundaries.insert(event.first);
            boundaries.insert(event.last);
        }
    }

    // Байты между соседними границами изменяются вместе на каждом пути.
    std::vector<const llvm::ReturnInst*> exits;
    for (uint64_t first : boundaries) {
        if (first == end)
            break;
        using State = std::pair<const llvm::BasicBlock*, bool>;
        std::vector<State> pending{{&fn.getEntryBlock(), false}};
        std::set<State> visited;
        while (!pending.empty()) {
            auto [block, dirty] = pending.back();
            pending.pop_back();
            if (!visited.emplace(block, dirty).second)
                continue;
            for (const auto& inst : *block) {
                if (auto it = events.find(&inst); it != events.end() &&
                    it->second.first <= first && first < it->second.last)
                    dirty = it->second.dirty;
            }
            if (const auto* ret = llvm::dyn_cast<llvm::ReturnInst>(block->getTerminator());
                dirty && ret && !llvm::is_contained(exits, ret))
                exits.push_back(ret);
            for (const auto* next : llvm::successors(block))
                pending.emplace_back(next, dirty);
        }
    }
    return exits;
}
}
