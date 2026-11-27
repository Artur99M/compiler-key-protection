#include "CompilerSupport.h"

#include <llvm/IR/Function.h>
#include <llvm/IR/LLVMContext.h>
#include <llvm/IR/Module.h>
#include <llvm/IR/Verifier.h>
#include <llvm/IRReader/IRReader.h>
#include <llvm/Support/SourceMgr.h>
#include <llvm/Support/raw_ostream.h>

#include <fstream>

namespace kga {

LoadOutcome load_module(const std::string& ir_path) {
    LoadOutcome outcome;

    // Проверяем читаемость файла до обращения к LLVM, чтобы дать понятную
    // диагностику для несуществующего или недоступного пути.
    if (std::ifstream input(ir_path, std::ios::binary); !input.good()) {
        outcome.error = "Не удалось открыть файл: " + ir_path;
        return outcome;
    }

    auto context = std::make_unique<llvm::LLVMContext>();
    llvm::SMDiagnostic diagnostic;

    std::unique_ptr<llvm::Module> module = llvm::parseIRFile(ir_path, diagnostic, *context);

    if (!module) {
        std::string text;
        llvm::raw_string_ostream stream(text);
        diagnostic.print(nullptr, stream);
        stream.flush();
        outcome.error = "Не удалось разобрать LLVM IR: " + text;
        return outcome;
    }

    // Дополнительная проверка корректности модуля.
    if (llvm::verifyModule(*module, &llvm::errs())) {
        outcome.error = "Модуль не прошёл проверку корректности LLVM: " + ir_path;
        return outcome;
    }

    outcome.ok = true;
    outcome.context = std::move(context);
    outcome.module = std::move(module);
    return outcome;
}

bool validate_function(llvm::Function& fn, unsigned secret_arg, std::string& error) {
    if (fn.isDeclaration()) {
        error = "Функция «" + fn.getName().str() + "» объявлена, но не имеет тела.";
        return false;
    }

    if (const auto arg_count = fn.arg_size(); secret_arg >= arg_count) {
        error = "Функция «" + fn.getName().str() + "» имеет " + std::to_string(arg_count) +
                " аргументов, а запрошен номер " + std::to_string(secret_arg) + " (нумерация с нуля).";
        return false;
    }

    if (const auto* type = fn.getArg(secret_arg)->getType(); !type->isIntegerTy()) {
        std::string type_name;
        llvm::raw_string_ostream stream(type_name);
        type->print(stream);
        stream.flush();
        error = "Аргумент №" + std::to_string(secret_arg) + " функции «" + fn.getName().str() +
                "» не является целочисленным: " + type_name;
        return false;
    }

    return true;
}

} // namespace kga