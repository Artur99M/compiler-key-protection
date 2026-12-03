#include "CompilerSupport.h"

#include <llvm/ADT/Twine.h>
#include <llvm/IR/Function.h>
#include <llvm/IR/LLVMContext.h>
#include <llvm/IR/Module.h>
#include <llvm/IR/Verifier.h>
#include <llvm/IRReader/IRReader.h>
#include <llvm/Support/MemoryBuffer.h>
#include <llvm/Support/SourceMgr.h>
#include <llvm/Support/raw_ostream.h>

namespace kga {

LoadOutcome load_module(const llvm::StringRef ir_path) {
    LoadOutcome outcome;

    if (auto buffer = llvm::MemoryBuffer::getFile(ir_path); buffer) {
        auto context = std::make_unique<llvm::LLVMContext>();
        llvm::SMDiagnostic diagnostic;
        if (auto module = llvm::parseIR((*buffer)->getMemBufferRef(), diagnostic, *context); !module) {
            llvm::raw_string_ostream stream(outcome.error);
            stream << "Не удалось разобрать LLVM IR: ";
            diagnostic.print(nullptr, stream);
        } else if (llvm::verifyModule(*module, &llvm::errs())) {
            outcome.error = ("Модуль не прошёл проверку корректности LLVM: " + ir_path).str();
        } else {
            outcome.ok = true;
            outcome.context = std::move(context);
            outcome.module = std::move(module);
        }
    } else {
        outcome.error = ("Не удалось открыть файл: " + ir_path + ": " + buffer.getError().message()).str();
    }
    return outcome;
}

bool validate_function(llvm::Function& fn, unsigned secret_arg, std::string& error) {
    const llvm::StringRef function_name = fn.getName();
    if (fn.isDeclaration()) {
        error = ("Функция «" + function_name + "» объявлена, но не имеет тела.").str();
        return false;
    }

    if (const auto arg_count = fn.arg_size(); secret_arg >= arg_count) {
        error = ("Функция «" + function_name + "» имеет " + llvm::Twine(arg_count) +
                 " аргументов, а запрошен номер " + llvm::Twine(secret_arg) + " (нумерация с нуля).").str();
        return false;
    }

    if (const auto* type = fn.getArg(secret_arg)->getType(); !type->isIntegerTy()) {
        error.clear();
        llvm::raw_string_ostream stream(error);
        stream << "Аргумент №" << secret_arg << " функции «" << function_name << "» не является целочисленным: ";
        type->print(stream);
        return false;
    }

    return true;
}

} // namespace kga