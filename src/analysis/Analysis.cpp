#include "Analysis.h"

#include <llvm/Analysis/ValueTracking.h>
#include <llvm/IR/Constants.h>
#include <llvm/IR/IntrinsicInst.h>
#include <llvm/IR/DebugInfoMetadata.h>
#include <llvm/IR/DebugLoc.h>
#include <llvm/IR/Function.h>
#include <llvm/IR/InstrTypes.h>
#include <llvm/IR/Instructions.h>
#include <llvm/IR/Value.h>
#include <llvm/Support/raw_ostream.h>

#include <string>
#include <algorithm>
#include <unordered_set>
#include <vector>

namespace kga {

namespace {

constexpr int kMaxIterations = 10000;

llvm::SmallVector<const llvm::Value*, 4> base_objects(const llvm::Value* address) {
    llvm::SmallVector<const llvm::Value*, 4> objects;
    if (address->getType()->isPointerTy()) {
        llvm::getUnderlyingObjects(address, objects, nullptr, 0);
    }
    return objects;
}

bool is_expect(const llvm::CallBase& call) {
    const auto id = call.getIntrinsicID();
    return id == llvm::Intrinsic::expect || id == llvm::Intrinsic::expect_with_probability;
}

void fill_source_location(const llvm::Instruction* instruction, std::string& source_file,
                          unsigned& source_line) {
    if (instruction == nullptr)
        return;
    const llvm::DebugLoc& loc = instruction->getDebugLoc();
    if (!loc)
        return;
    const llvm::DILocation* dil = loc.get();
    if (dil == nullptr)
        return;
    if (const llvm::DILocation* inlined = dil->getInlinedAt()) {
        dil = inlined;
    }
    if (const llvm::DIScope* scope = dil->getScope()) {
        if (const llvm::DIFile* file = scope->getFile()) {
            source_file = file->getFilename().str();
        }
    }
    source_line = dil->getLine();
}

std::string dump_instruction(const llvm::Instruction* instruction) {
    if (instruction == nullptr)
        return "<analysis>";
    std::string text;
    llvm::raw_string_ostream stream(text);
    instruction->print(stream);
    stream.flush();
    return text;
}

std::string called_name(const llvm::CallBase& call) {
    const llvm::Function* callee = call.getCalledFunction();
    return callee == nullptr ? std::string() : callee->getName().str();
}

bool is_debug_intrinsic(const llvm::CallBase& call) {
    const std::string name = called_name(call);
    return name.rfind("llvm.dbg.", 0) == 0 || name.rfind("llvm.lifetime.", 0) == 0 || name == "llvm.assume" ||
           name == "llvm.prefetch" || name == "llvm.sideeffect" || name.rfind("llvm.invariant.", 0) == 0;
}

} // namespace

AnalysisResult analyze_function(llvm::Function& fn, unsigned secret_arg) {
    AnalysisResult result;
    result.function_name = fn.getName().str();
    if (secret_arg >= fn.arg_size())
        return result; // защита от неверного входа

    llvm::Argument* secret_argument = fn.getArg(secret_arg);

    // Значения, производные от секретного входа. Множество монотонно растёт,
    // поэтому итерационный алгоритм достигает неподвижной точки за конечное
    // число шагов.
    std::unordered_set<const llvm::Value*> secret_values;
    secret_values.insert(secret_argument);

    // Локальные объекты, которые могут содержать секрет.
    std::unordered_set<const llvm::Value*> tainted_objects;

    std::vector<llvm::Instruction*> instructions;
    for (llvm::BasicBlock& block : fn) {
        for (llvm::Instruction& instruction : block) {
            instructions.push_back(&instruction);
        }
    }

    // Возвращает true, если значение производно от секрета.
    auto is_secret = [&secret_values](const llvm::Value* value) -> bool {
        return value != nullptr && secret_values.count(value) != 0;
    };

    auto add_record = [&fn, &result](RecordType type, Kind kind, const llvm::Instruction* instruction,
                                     const std::string& description) {
        Record record;
        record.type = type;
        record.kind = kind;
        record.function = fn.getName().str();
        record.instruction = dump_instruction(instruction);
        if (instruction != nullptr) {
            fill_source_location(instruction, record.source_file, record.source_line);
        }
        record.description = description;
        result.records.push_back(record);
    };

    // Является ли адрес локальным объектом, описанным моделью памяти.
    auto is_local_object = [](const llvm::Value* address) {
        const auto objects = base_objects(address);
        return !objects.empty() && std::all_of(objects.begin(), objects.end(), [](const llvm::Value* object) {
            return llvm::isa<llvm::AllocaInst>(object);
        });
    };

    auto is_tainted_object = [&tainted_objects](const llvm::Value* address) {
        for (const auto* object : base_objects(address)) {
            if (tainted_objects.contains(object))
                return true;
        }
        return false;
    };

    auto taint_object = [&tainted_objects](const llvm::Value* address) {
        bool changed = false;
        for (const auto* object : base_objects(address)) {
            if (llvm::isa<llvm::AllocaInst>(object) && tainted_objects.insert(object).second)
                changed = true;
        }
        return changed;
    };

    auto mark_secret = [&secret_values](const llvm::Value* value) -> bool {
        return value != nullptr && secret_values.insert(value).second;
    };

    // Есть ли у вызова секретный вход: секретный аргумент или указатель на
    // помеченный локальный объект.
    auto has_secret_input = [is_secret, is_tainted_object](const llvm::CallBase& call) -> bool {
        for (unsigned i = 0; i < call.arg_size(); ++i) {
            const llvm::Value* arg = call.getArgOperand(i);
            if (is_secret(arg) || is_tainted_object(arg))
                return true;
        }
        return false;
    };

    // Inline assembly может записать секрет в переданные локальные объекты.
    auto taint_pointed_objects = [taint_object](const llvm::CallBase& call) -> bool {
        bool changed = false;
        for (unsigned i = 0; i < call.arg_size(); ++i) {
            if (taint_object(call.getArgOperand(i)))
                changed = true;
        }
        return changed;
    };

    // Обработка поддерживаемых операций с памятью (llvm.memcpy/memmove/memset).
    auto handle_memory_intrinsic = [is_secret, is_tainted_object,
                                    taint_object](llvm::CallBase& call) -> bool {
        const llvm::Value* dest = call.getArgOperand(0);
        const llvm::Value* second = call.getArgOperand(1);
        // memset takes a fill byte; memcpy and memmove take a source address.
        const bool secret_source =
            is_secret(second) || (!llvm::isa<llvm::AnyMemSetInst>(call) && is_tainted_object(second));
        const bool secret_range = is_secret(dest) || is_secret(call.getArgOperand(2));
        return (secret_source || secret_range) && taint_object(dest);
    };

    // Итерационная неподвижная точка: распространяем метки, пока есть изменения.
    bool changed = true;
    int iteration = 0;
    while (changed && iteration < kMaxIterations) {
        changed = false;
        ++iteration;

        for (llvm::Instruction* instruction : instructions) {
            switch (instruction->getOpcode()) {
            // Арифметика, побитовые операции, сравнения, агрегаты, указатели.
            // Метка переносится, если секретен любой операнд.
            case llvm::Instruction::Add:
            case llvm::Instruction::FAdd:
            case llvm::Instruction::Sub:
            case llvm::Instruction::FSub:
            case llvm::Instruction::Mul:
            case llvm::Instruction::FMul:
            case llvm::Instruction::UDiv:
            case llvm::Instruction::SDiv:
            case llvm::Instruction::FDiv:
            case llvm::Instruction::URem:
            case llvm::Instruction::SRem:
            case llvm::Instruction::FRem:
            case llvm::Instruction::Shl:
            case llvm::Instruction::LShr:
            case llvm::Instruction::AShr:
            case llvm::Instruction::And:
            case llvm::Instruction::Or:
            case llvm::Instruction::Xor:
            case llvm::Instruction::FNeg:
            case llvm::Instruction::ICmp:
            case llvm::Instruction::FCmp:
            case llvm::Instruction::PHI:
            case llvm::Instruction::GetElementPtr:
            case llvm::Instruction::Freeze:
            case llvm::Instruction::PtrToInt:
            case llvm::Instruction::IntToPtr:
            case llvm::Instruction::ExtractElement:
            case llvm::Instruction::InsertElement:
            case llvm::Instruction::ShuffleVector:
            case llvm::Instruction::ExtractValue:
            case llvm::Instruction::InsertValue: {
                bool secret = false;
                for (unsigned i = 0; i < instruction->getNumOperands(); ++i) {
                    if (is_secret(instruction->getOperand(i))) {
                        secret = true;
                        break;
                    }
                }
                if (secret && mark_secret(instruction))
                    changed = true;
                break;
            }

            // Преобразования типов.
            case llvm::Instruction::Trunc:
            case llvm::Instruction::ZExt:
            case llvm::Instruction::SExt:
            case llvm::Instruction::FPTrunc:
            case llvm::Instruction::FPExt:
            case llvm::Instruction::FPToUI:
            case llvm::Instruction::FPToSI:
            case llvm::Instruction::UIToFP:
            case llvm::Instruction::SIToFP:
            case llvm::Instruction::BitCast:
            case llvm::Instruction::AddrSpaceCast: {
                if (is_secret(instruction->getOperand(0)) && mark_secret(instruction)) {
                    changed = true;
                }
                break;
            }

            // select: учитываются условие и оба выбираемых значения.
            case llvm::Instruction::Select: {
                bool secret = is_secret(instruction->getOperand(0)) ||
                              is_secret(instruction->getOperand(1)) || is_secret(instruction->getOperand(2));
                if (secret && mark_secret(instruction))
                    changed = true;
                break;
            }

            case llvm::Instruction::Load: {
                const llvm::Value* address = instruction->getOperand(0);
                // Чтение по секретному адресу даёт значение, зависящее от секрета,
                // даже если содержимое внешней памяти за пределами модели.
                if ((is_secret(address) || is_tainted_object(address)) && mark_secret(instruction)) {
                    changed = true;
                }
                break;
            }

            case llvm::Instruction::Store: {
                const llvm::Value* address = instruction->getOperand(1);
                const llvm::Value* stored = instruction->getOperand(0);
                if (is_secret(stored) && taint_object(address))
                    changed = true;
                // Запись по секретному адресу внутри локального объекта также
                // делает весь объект секретным.
                if (is_secret(address) && taint_object(address))
                    changed = true;
                break;
            }

            case llvm::Instruction::Call:
            case llvm::Instruction::Invoke:
            case llvm::Instruction::CallBr: {
                auto* call = llvm::dyn_cast<llvm::CallBase>(instruction);
                if (call == nullptr)
                    break;
                if (call->isInlineAsm()) {
                    // Барьер сохраняет секретность входа на выходе и может записать
                    // секрет в переданные локальные объекты.
                    if (has_secret_input(*call)) {
                        if (mark_secret(call))
                            changed = true;
                        if (taint_pointed_objects(*call))
                            changed = true;
                    }
                } else if (is_expect(*call)) {
                    if (is_secret(call->getArgOperand(0)) && mark_secret(call))
                        changed = true;
                } else if (is_debug_intrinsic(*call)) {
                    // Нейтрально для анализа.
                } else if (llvm::isa<llvm::AnyMemIntrinsic>(call)) {
                    if (handle_memory_intrinsic(*call))
                        changed = true;
                } else if (has_secret_input(*call) && mark_secret(call)) {
                    // Неизвестный вызов консервативно заражает возвращаемое значение.
                    changed = true;
                }
                break;
            }

            default:
                // Прочие инструкции не распространяют секрет в рамках модели.
                break;
            }
        }
    }

    if (changed) {
        add_record(RecordType::Constraint, Kind::AnalysisLimit, nullptr,
                   "Достигнут предел итераций (" + std::to_string(kMaxIterations) +
                       "); неподвижная точка не подтверждена");
    }

    // --- Сбор находок и ограничений --------------------------------------------

    for (llvm::BasicBlock& block : fn) {
        for (llvm::Instruction& instruction : block) {
            switch (instruction.getOpcode()) {
            case llvm::Instruction::CondBr: {
                if (auto* branch = llvm::dyn_cast<llvm::CondBrInst>(&instruction)) {
                    if (is_secret(branch->getCondition())) {
                        add_record(RecordType::Finding, Kind::SecretBranch, &instruction,
                                   "Условие условного перехода зависит от секрета");
                    }
                }
                break;
            }

            case llvm::Instruction::Switch: {
                if (is_secret(instruction.getOperand(0))) {
                    add_record(RecordType::Finding, Kind::SecretSwitch, &instruction,
                               "Выбирающее значение switch зависит от секрета");
                }
                break;
            }

            case llvm::Instruction::Load: {
                if (is_secret(instruction.getOperand(0))) {
                    add_record(RecordType::Finding, Kind::SecretAddress, &instruction,
                               "Адрес чтения зависит от секрета");
                }
                break;
            }

            case llvm::Instruction::Store: {
                if (const llvm::Value* address = instruction.getOperand(1); is_secret(address)) {
                    add_record(RecordType::Finding, Kind::SecretAddress, &instruction,
                               "Адрес записи зависит от секрета");
                } else if (is_secret(instruction.getOperand(0)) && !is_local_object(address)) {
                    // Запись секретного значения по публичному внешнему адресу:
                    // модель памяти это не уточняет.
                    add_record(RecordType::Constraint, Kind::UnsupportedMemoryAccess, &instruction,
                               "Запись секретного значения во внешнюю память не "
                               "моделируется");
                }
                break;
            }

            case llvm::Instruction::Call:
            case llvm::Instruction::Invoke:
            case llvm::Instruction::CallBr: {
                auto* call = llvm::dyn_cast<llvm::CallBase>(&instruction);
                if (call == nullptr)
                    break;
                if (call->isInlineAsm()) {
                    add_record(RecordType::Constraint, Kind::InlineAsm, call,
                               "Обнаружен произвольный inline assembly");
                } else if (is_expect(*call) || is_debug_intrinsic(*call)) {
                    // Без ограничений.
                } else if (llvm::isa<llvm::AnyMemIntrinsic>(call)) {
                    const unsigned address_count = llvm::isa<llvm::AnyMemSetInst>(call) ? 1 : 2;
                    if (is_secret(call->getArgOperand(2)) && !is_local_object(call->getArgOperand(0))) {
                        add_record(RecordType::Constraint, Kind::UnsupportedMemoryAccess, call,
                                   "Запись во внешнюю память с секретной длиной не моделируется");
                    }
                    for (unsigned i = 0; i < address_count; ++i) {
                        if (is_secret(call->getArgOperand(i))) {
                            add_record(RecordType::Constraint, Kind::UnsupportedMemoryAccess, call,
                                       "Секретный адрес в операции llvm.mem* не "
                                       "моделируется как отдельная находка адреса");
                            break;
                        }
                    }
                } else if (has_secret_input(*call)) {
                    add_record(RecordType::Constraint, Kind::UnknownCall, call,
                               "Неизвестный вызов: побочные эффекты и возвращаемое "
                               "значение не моделируются; секретные входы "
                               "консервативно заражают результат");
                }
                break;
            }

            default:
                break;
            }
        }
    }

    return result;
}

} // namespace kga
