#include "Analysis.h"
#include "Cleanup.h"

#include <llvm/ADT/STLFunctionalExtras.h>
#include <llvm/Analysis/ValueTracking.h>
#include <llvm/Analysis/LoopInfo.h>
#include <llvm/IR/Dominators.h>
#include <llvm/IR/Constants.h>
#include <llvm/IR/IntrinsicInst.h>
#include <llvm/IR/DebugInfoMetadata.h>
#include <llvm/IR/DebugLoc.h>
#include <llvm/IR/Function.h>
#include <llvm/IR/Module.h>
#include <llvm/IR/InstrTypes.h>
#include <llvm/IR/Instructions.h>
#include <llvm/IR/Value.h>
#include <llvm/Support/raw_ostream.h>

#include <map>
#include <optional>
#include <string>
#include <algorithm>
#include <unordered_map>
#include <unordered_set>
#include <vector>

namespace kga {

namespace {

llvm::SmallVector<const llvm::Value*, 4> base_objects(const llvm::Value* address) {
    llvm::SmallVector<const llvm::Value*, 4> objects;
    if (address->getType()->isPointerTy()) {
        llvm::getUnderlyingObjects(address, objects, nullptr, 0);
        // При -O0 Clang сохраняет параметры-указатели в локальных ячейках.
        std::unordered_set<const llvm::Value*> seen(objects.begin(), objects.end());
        for (std::size_t i = 0; i < objects.size(); ++i) {
            const auto* load = llvm::dyn_cast<llvm::LoadInst>(objects[i]);
            if (!load || !llvm::isa<llvm::AllocaInst>(load->getPointerOperand()))
                continue;
            const auto* slot = load->getPointerOperand();
            for (const auto* user : slot->users()) {
                const auto* store = llvm::dyn_cast<llvm::StoreInst>(user);
                if (!store || store->getPointerOperand() != slot || !store->getValueOperand()->getType()->isPointerTy())
                    continue;
                llvm::SmallVector<const llvm::Value*, 4> sources;
                llvm::getUnderlyingObjects(store->getValueOperand(), sources, nullptr, 0);
                for (const auto* source : sources) {
                    if (seen.insert(source).second)
                        objects.push_back(source);
                }
            }
        }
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
    if (const llvm::DebugLoc& loc = instruction->getDebugLoc(); !loc) {
        return;
    } else if (const llvm::DILocation* dil = loc.get()) {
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

llvm::StringRef called_name(const llvm::CallBase& call) {
    if (const llvm::Function* callee = call.getCalledFunction())
        return callee->getName();
    return {};
}

bool is_debug_intrinsic(const llvm::CallBase& call) {
    const llvm::StringRef name = called_name(call);
    return name.starts_with("llvm.dbg.") || name.starts_with("llvm.lifetime.") || name == "llvm.assume" ||
           name == "llvm.prefetch" || name == "llvm.sideeffect" || name.starts_with("llvm.invariant.");
}

struct MaskedAccess {
    const llvm::Value* address;
    const llvm::Value* mask;
    bool store;
};

std::optional<MaskedAccess> masked_access(const llvm::CallBase& call) {
    switch (call.getIntrinsicID()) {
    case llvm::Intrinsic::masked_load:
    case llvm::Intrinsic::masked_gather:
        return MaskedAccess{call.getArgOperand(0), call.getArgOperand(call.arg_size() - 2), false};
    case llvm::Intrinsic::masked_store:
    case llvm::Intrinsic::masked_scatter:
        return MaskedAccess{call.getArgOperand(1), call.getArgOperand(call.arg_size() - 1), true};
    default:
        return std::nullopt;
    }
}

using ValueSet = std::unordered_set<const llvm::Value*>;

struct FunctionAnalysis {
    ValueSet secret_arguments;
    ValueSet tainted_arguments;
    std::vector<Record> records;
    std::unordered_set<unsigned> written_parameters;
    std::vector<llvm::Function*> callers;
    bool queued = false;
};

std::vector<Record> analyze_body(
    llvm::Function& fn, ValueSet secret_values, ValueSet tainted_objects,
    std::unordered_set<unsigned>& written_parameters,
    const std::unordered_map<llvm::Function*, FunctionAnalysis>& states,
    llvm::function_ref<void(llvm::Function&, unsigned, bool, bool)> schedule_call, bool cleanup_details) {
    std::vector<Record> records;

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

    // Добавляет находку или ограничение в результат анализа.
    auto add_record = [&fn, &records](RecordType type, Kind kind, const llvm::Instruction* instruction,
                                     llvm::StringRef description) {
        Record record;
        record.type = type;
        record.kind = kind;
        record.function = fn.getName().str();
        record.instruction = dump_instruction(instruction);
        if (instruction != nullptr) {
            fill_source_location(instruction, record.source_file, record.source_line);
        }
        record.description = description.str();
        records.push_back(std::move(record));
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

    std::map<const llvm::AllocaInst*, std::vector<const llvm::Instruction*>> buffer_writes;
    const llvm::Instruction* current_write = nullptr;
    auto taint_object = [&tainted_objects, &written_parameters, &buffer_writes, &current_write](const llvm::Value* address) {
        bool changed = false;
        for (const auto* object : base_objects(address)) {
            if (const auto* argument = llvm::dyn_cast<llvm::Argument>(object)) {
                if (!argument->hasByValAttr())
                    written_parameters.insert(argument->getArgNo());
            } else if (!llvm::isa<llvm::AllocaInst>(object)) {
                continue;
            }
            if (const auto* buffer = llvm::dyn_cast<llvm::AllocaInst>(object);
                buffer && (buffer->getAllocatedType()->isArrayTy() || buffer->isArrayAllocation())) {
                auto& writes = buffer_writes[buffer];
                if (!llvm::is_contained(writes, current_write))
                    writes.push_back(current_write);
            }
            if (tainted_objects.insert(object).second)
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
            if (const llvm::Value* arg = call.getArgOperand(i); is_secret(arg) || is_tainted_object(arg))
                return true;
        }
        return false;
    };

    // Ассемблерная вставка может записать секрет в переданные локальные объекты.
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
        // memset принимает байт заполнения, а memcpy и memmove — адрес источника.
        const bool secret_source =
            is_secret(second) || (!llvm::isa<llvm::AnyMemSetInst>(call) && is_tainted_object(second));
        const bool secret_range = is_secret(dest) || is_secret(call.getArgOperand(2));
        return (secret_source || secret_range) && taint_object(dest);
    };

    // Итерационная неподвижная точка: распространяем метки, пока есть изменения.
    bool changed = true;
    while (changed) {
        changed = false;

        for (llvm::Instruction* instruction : instructions) {
            current_write = instruction;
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
                if (const bool secret = std::any_of(instruction->op_begin(), instruction->op_end(), is_secret);
                    secret && mark_secret(instruction))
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
                if (const bool secret = is_secret(instruction->getOperand(0)) ||
                                        is_secret(instruction->getOperand(1)) ||
                                        is_secret(instruction->getOperand(2));
                    secret && mark_secret(instruction))
                    changed = true;
                break;
            }

            case llvm::Instruction::Load: {
                // Чтение по секретному адресу даёт значение, зависящее от секрета,
                // даже если содержимое внешней памяти за пределами модели.
                if (const llvm::Value* address = instruction->getOperand(0);
                    (is_secret(address) || is_tainted_object(address)) && mark_secret(instruction)) {
                    changed = true;
                }
                break;
            }

            case llvm::Instruction::Store: {
                const llvm::Value* address = instruction->getOperand(1);
                if (const llvm::Value* stored = instruction->getOperand(0); is_secret(stored) && taint_object(address))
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
                if (auto* call = llvm::dyn_cast<llvm::CallBase>(instruction); call == nullptr) {
                    break;
                } else if (call->isInlineAsm()) {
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
                } else if (const auto access = masked_access(*call)) {
                    if (access->store) {
                        if (has_secret_input(*call) && taint_object(access->address))
                            changed = true;
                    } else if (has_secret_input(*call) && mark_secret(call)) {
                        changed = true;
                    }
                } else if (has_secret_input(*call)) {
                    if (mark_secret(call))
                        changed = true;
                    if (const auto state = states.find(call->getCalledFunction()); state != states.end()) {
                        for (unsigned index = 0; index < call->getCalledFunction()->arg_size(); ++index) {
                            if (!state->second.written_parameters.contains(index))
                                continue;
                            if (!call->paramHasAttr(index, llvm::Attribute::ByVal) && taint_object(call->getArgOperand(index)))
                                changed = true;
                        }
                    }
                }
                break;
            }

            default:
                // Прочие инструкции не распространяют секрет в рамках модели.
                break;
            }
        }
    }

    // --- Сбор находок и ограничений --------------------------------------------

    const llvm::LoopInfo loops{llvm::DominatorTree(fn)};
    for (llvm::BasicBlock& block : fn) {
        for (llvm::Instruction& instruction : block) {
            switch (instruction.getOpcode()) {
            case llvm::Instruction::Alloca: {
                const auto& allocation = llvm::cast<llvm::AllocaInst>(instruction);
                if (is_secret(allocation.getArraySize()))
                    add_record(RecordType::Finding, Kind::SecretAllocationSize, &instruction,
                               "Stack allocation size depends on secret");
                break;
            }
            case llvm::Instruction::CondBr: {
                if (auto* branch = llvm::dyn_cast<llvm::CondBrInst>(&instruction);
                    branch && is_secret(branch->getCondition())) {
                    add_record(RecordType::Finding, Kind::SecretBranch, &instruction,
                               loops.getLoopFor(&block) && loops.getLoopFor(&block)->isLoopExiting(&block)
                                       ? "Loop exit condition depends on secret"
                                       : "Conditional branch condition depends on secret");
                }
                break;
            }

            case llvm::Instruction::Select: {
                if (is_secret(instruction.getOperand(0)))
                    add_record(RecordType::Finding, Kind::SecretSelect, &instruction,
                               "Select condition depends on secret");
                break;
            }

            case llvm::Instruction::Switch: {
                if (is_secret(instruction.getOperand(0))) {
                    add_record(RecordType::Finding, Kind::SecretSwitch, &instruction,
                               "Switch selector depends on secret");
                }
                break;
            }

            case llvm::Instruction::Load: {
                if (is_secret(instruction.getOperand(0))) {
                    add_record(RecordType::Finding, Kind::SecretAddress, &instruction,
                               "Read address depends on secret");
                }
                break;
            }

            case llvm::Instruction::Store: {
                const auto* stored = instruction.getOperand(0);
                if (is_secret(stored) || is_tainted_object(stored)) {
                    for (const auto* base : base_objects(instruction.getOperand(1))) {
                        if (llvm::isa<llvm::GlobalVariable>(base)) {
                            add_record(RecordType::Finding, Kind::SecretOutput, &instruction,
                                       "Secret is stored in global memory");
                            break;
                        }
                    }
                }
                if (const llvm::Value* address = instruction.getOperand(1); is_secret(address)) {
                    add_record(RecordType::Finding, Kind::SecretAddress, &instruction,
                               "Write address depends on secret");
                } else if (is_secret(instruction.getOperand(0)) && !is_local_object(address)) {
                    // Запись секретного значения по публичному внешнему адресу:
                    // модель памяти это не уточняет.
                    add_record(RecordType::Constraint, Kind::UnsupportedMemoryAccess, &instruction,
                               "Storing a secret value to external memory is not modeled");
                }
                break;
            }

            case llvm::Instruction::Call:
            case llvm::Instruction::Invoke:
            case llvm::Instruction::CallBr: {
                if (auto* call = llvm::dyn_cast<llvm::CallBase>(&instruction); call == nullptr) {
                    break;
                } else if (call->isInlineAsm()) {
                    add_record(RecordType::Constraint, Kind::InlineAsm, call,
                               "Arbitrary inline assembly detected");
                } else if (is_expect(*call) || is_debug_intrinsic(*call)) {
                    // Без ограничений.
                } else if (llvm::isa<llvm::AnyMemIntrinsic>(call)) {
                    const unsigned address_count = llvm::isa<llvm::AnyMemSetInst>(call) ? 1 : 2;
                    if (is_secret(call->getArgOperand(2))) {
                        add_record(RecordType::Finding, Kind::SecretMemoryLength, call,
                                   "Memory operation length depends on secret");
                    }
                    if (is_secret(call->getArgOperand(2)) && !is_local_object(call->getArgOperand(0))) {
                        add_record(RecordType::Constraint, Kind::UnsupportedMemoryAccess, call,
                                   "Writing to external memory with a secret length is not modeled");
                    }
                    for (unsigned i = 0; i < address_count; ++i) {
                        if (is_secret(call->getArgOperand(i))) {
                            add_record(RecordType::Constraint, Kind::UnsupportedMemoryAccess, call,
                                       "Secret address in an llvm.mem* operation is not modeled "
                                       "as a separate address finding");
                            break;
                        }
                    }
                } else if (const auto access = masked_access(*call)) {
                    if (is_secret(access->mask))
                        add_record(RecordType::Finding, Kind::SecretMask, call,
                                   "Memory access mask depends on secret");
                    if (is_secret(access->address))
                        add_record(RecordType::Finding, Kind::SecretAddress, call,
                                   "Vector memory access address depends on secret");
                } else if (auto* callee = call->getCalledFunction(); callee && !callee->isDeclaration()) {
                    for (unsigned i = 0; i < callee->arg_size(); ++i) {
                        const llvm::Value* arg = call->getArgOperand(i);
                        const bool secret_value = is_secret(arg);
                        const bool tainted_memory = is_tainted_object(arg);
                        if (secret_value || tainted_memory)
                            schedule_call(*callee, i, secret_value, tainted_memory);
                    }
                } else {
                    auto name = called_name(*call);
                    // Явные имена символов Darwin могут иметь вид "\01_write".
                    if (name.consume_front("\01") && fn.getParent()->getDataLayout().getGlobalPrefix() == '_')
                        name.consume_front("_");
                    if (name == "malloc" || name == "calloc" || name == "realloc") {
                        const unsigned count = name == "malloc" ? 1 : 2;
                        if (call->arg_size() == count &&
                            ((name != "realloc" && is_secret(call->getArgOperand(0))) ||
                             (count == 2 && is_secret(call->getArgOperand(1)))))
                            add_record(RecordType::Finding, Kind::SecretAllocationSize, call,
                                       "Memory allocation size depends on secret");
                    }
                    if (name == "write" && call->arg_size() == 3) {
                        if (is_tainted_object(call->getArgOperand(1)))
                            add_record(RecordType::Finding, Kind::SecretOutput, call,
                                       "write outputs the contents of a secret buffer (argument 1)");
                        if (is_secret(call->getArgOperand(2)))
                            add_record(RecordType::Finding, Kind::SecretOutputLength, call,
                                       "write output length depends on secret (argument 2)");
                    }
                    if (name == "printf" || name == "fprintf" || name == "syslog") {
                        const unsigned format = name == "printf" ? 0 : 1;
                        for (unsigned i = format; i < call->arg_size(); ++i) {
                            const auto* arg = call->getArgOperand(i);
                            if (is_secret(arg) || is_tainted_object(arg))
                                add_record(RecordType::Finding, Kind::SecretOutput, call,
                                           name.str() + ": secret output argument " + std::to_string(i));
                        }
                    }
                    if (call->isIndirectCall() && is_secret(call->getCalledOperand()))
                        add_record(RecordType::Finding, Kind::SecretIndirectCall, call,
                                   "Call target address depends on secret");
                    if (!has_secret_input(*call))
                        break;
                    add_record(RecordType::Constraint, Kind::UnknownCall, call,
                               "Unknown call: side effects and return value are not modeled; "
                               "secret inputs conservatively taint the result");
                }
                break;
            }

            default:
                break;
            }
        }
    }

    for (llvm::Instruction* instruction : instructions) {
        if (const auto* buffer = llvm::dyn_cast<llvm::AllocaInst>(instruction);
            buffer && buffer_writes.contains(buffer)) {
            Residue worst = Residue::Unseen;
            for (const auto& point : check_cleanup(*buffer, buffer_writes.at(buffer))) {
                worst = std::max(worst, point.residue);
                if (point.residue == Residue::Secret)
                    add_record(RecordType::Finding, Kind::UnclearedBuffer, point.instruction,
                               "Data may remain uncleared: " + dump_instruction(buffer));
            }
            if (cleanup_details) {
                llvm::StringRef status = "unknown";
                switch (worst) {
                case Residue::Secret: status = "secret"; break;
                case Residue::Public: status = "public_overwrite"; break;
                case Residue::Zero: status = "zeroed"; break;
                case Residue::Unseen: break;
                }
                add_record(RecordType::Observation, Kind::BufferCleanup, buffer, status);
            }
        }
    }
    return records;
}

} // анонимное пространство имён

AnalysisResult analyze_function(llvm::Function& fn, unsigned secret_arg, bool cleanup_details) {
    AnalysisResult result;
    result.function_name = fn.getName().str();
    if (secret_arg >= fn.arg_size())
        return result;

    std::unordered_map<llvm::Function*, FunctionAnalysis> states;
    std::vector<llvm::Function*> functions;
    std::vector<llvm::Function*> pending;

    auto schedule_call = [&states, &functions, &pending](llvm::Function& callee, unsigned index,
                                                        bool secret_value, bool tainted_memory) {
        auto [entry, added] = states.try_emplace(&callee);
        if (added)
            functions.push_back(&callee);

        FunctionAnalysis& state = entry->second;
        const llvm::Argument* argument = callee.getArg(index);
        const bool new_secret = secret_value && state.secret_arguments.insert(argument).second;
        const bool new_taint = tainted_memory && state.tainted_arguments.insert(argument).second;
        if ((new_secret || new_taint) && !state.queued) {
            state.queued = true;
            pending.push_back(&callee);
        }
    };

    schedule_call(fn, secret_arg, true, false);
    // Повторяем анализ при новых входных метках или эффектах записи у вызываемых функций.
    for (std::size_t i = 0; i < pending.size(); ++i) {
        llvm::Function* function = pending[i];
        FunctionAnalysis& state = states.at(function);
        state.queued = false;
        const auto previous_writes = state.written_parameters.size();
        auto visit_call = [&schedule_call, &states, function](llvm::Function& callee, unsigned index,
                                                              bool secret_value, bool tainted_memory) {
            schedule_call(callee, index, secret_value, tainted_memory);
            auto& callers = states.at(&callee).callers;
            if (std::find(callers.begin(), callers.end(), function) == callers.end())
                callers.push_back(function);
        };
        state.records = analyze_body(*function, state.secret_arguments, state.tainted_arguments,
                                    state.written_parameters, states, visit_call, cleanup_details);
        if (state.written_parameters.size() != previous_writes) {
            for (auto* caller : state.callers) {
                if (auto& queued = states.at(caller).queued; !queued) {
                    queued = true;
                    pending.push_back(caller);
                }
            }
        }
    }

    for (llvm::Function* function : functions) {
        for (Record& record : states.at(function).records)
            result.records.push_back(std::move(record));
    }
    return result;
}

} // пространство имён kga
