#include <gtest/gtest.h>

#include "analysis/Analysis.h"
#include "compiler/CompilerSupport.h"

TEST(AnalysisTest, FindsBranchOnlyForSecretCondition) {
    auto load = kga::load_module("tests/fixtures/01_secret_branch.ll");
    ASSERT_TRUE(load.ok) << load.error;

    auto* function = load.module->getFunction("secret_cond");
    ASSERT_NE(function, nullptr);

    const auto secret_result = kga::analyze_function(*function, 0);
    ASSERT_EQ(secret_result.records.size(), 1u);
    EXPECT_EQ(secret_result.records.front().type, kga::RecordType::Finding);
    EXPECT_EQ(secret_result.records.front().kind, kga::Kind::SecretBranch);

    const auto public_result = kga::analyze_function(*function, 1);
    EXPECT_TRUE(public_result.records.empty());
}

TEST(AnalysisTest, TracksSecretBranches) {
    auto load = kga::load_module("tests/fixtures/propagation.ll");
    ASSERT_TRUE(load.ok) << load.error;
    for (const char* name : {"hint", "lanes", "alias"}) {
        SCOPED_TRACE(name);
        auto* function = load.module->getFunction(name);
        ASSERT_NE(function, nullptr);
        const auto result = kga::analyze_function(*function, 0);
        EXPECT_EQ(result.constraints(), 0u);
        ASSERT_EQ(result.records.size(), 1u);
        EXPECT_EQ(result.records.front().kind, kga::Kind::SecretBranch);
    }
}

TEST(AnalysisTest, MemsetFillHasPublicAddress) {
    auto load = kga::load_module("tests/fixtures/propagation.ll");
    ASSERT_TRUE(load.ok) << load.error;

    auto* function = load.module->getFunction("fill");
    ASSERT_NE(function, nullptr);
    EXPECT_TRUE(kga::analyze_function(*function, 0).records.empty());
}

namespace {

struct NumberedFixture {
    const char* file;
    const char* function_name;
    std::vector<kga::Kind> expected;
};

const NumberedFixture numbered_fixtures[] = {
    {"02_public_branch.ll", "public_cond", {}},
    {"03_secret_switch.ll", "secret_switch", {kga::Kind::SecretSwitch}},
    {"04_secret_index.ll", "secret_index", {kga::Kind::SecretAddress}},
    {"05_secret_store_address.ll", "secret_store", {kga::Kind::SecretAddress}},
    {"06_arith_compare.ll", "arith_compare", {kga::Kind::SecretBranch}},
    {"07_select.ll", "select_secret", {kga::Kind::SecretSelect, kga::Kind::SecretBranch}},
    {"08_loop_phi.ll", "loop_phi", {kga::Kind::SecretBranch}},
    {"09_local_memory.ll", "local_memory", {kga::Kind::SecretBranch}},
    {"10_unknown_call.ll", "call_unknown", {kga::Kind::UnknownCall, kga::Kind::SecretBranch}},
    {"11_external_store.ll", "secret_to_external", {kga::Kind::UnsupportedMemoryAccess}},
    {"12_inline_asm.ll", "asm_secret", {kga::Kind::InlineAsm, kga::Kind::SecretBranch}},
    {"13_public_call.ll", "call_public", {}},
    {"14_secret_index_local.ll", "secret_index_local", {kga::Kind::SecretAddress, kga::Kind::SecretBranch}},
    {"15_invoke_secret.ll", "invoke_secret", {kga::Kind::UnknownCall, kga::Kind::SecretBranch}},
    {"16_memcpy_local.ll", "memcpy_secret", {kga::Kind::SecretBranch}},
    {"17_cast_chain.ll", "cast_chain", {kga::Kind::SecretBranch}},
    {"18_inttoptr_address.ll", "inttoptr_address", {kga::Kind::SecretAddress, kga::Kind::SecretAddress}},
};

class NumberedFixtureTest : public testing::TestWithParam<NumberedFixture> {};

TEST_P(NumberedFixtureTest, ChecksNumberedFixtures) {
    const auto& example = GetParam();
    SCOPED_TRACE(example.file);
    auto load = kga::load_module(std::string("tests/fixtures/") + example.file);
    ASSERT_TRUE(load.ok) << load.error;
    auto* function = load.module->getFunction(example.function_name);
    ASSERT_NE(function, nullptr);

    std::vector<kga::Kind> kinds;
    for (const auto& record : kga::analyze_function(*function, 0).records)
        kinds.push_back(record.kind);
    EXPECT_EQ(kinds, example.expected);
}

INSTANTIATE_TEST_SUITE_P(Analysis, NumberedFixtureTest, testing::ValuesIn(numbered_fixtures),
                         [](const testing::TestParamInfo<NumberedFixture>& info) {
                             return info.param.function_name;
                         });

} // анонимное пространство имён

TEST(AnalysisTest, FollowsDirectCallsAndRevisitsRecursiveCalleeForNewSecretArgument) {
    auto load = kga::load_module("tests/fixtures/interprocedural.ll");
    ASSERT_TRUE(load.ok) << load.error;

    auto* function = load.module->getFunction("entry");
    ASSERT_NE(function, nullptr);

    const auto result = kga::analyze_function(*function, 0);
    ASSERT_EQ(result.records.size(), 2u);
    EXPECT_EQ(result.records[0].kind, kga::Kind::UnknownCall);
    EXPECT_EQ(result.records[0].function, "entry");
    EXPECT_EQ(result.records[1].kind, kga::Kind::SecretBranch);
    EXPECT_EQ(result.records[1].function, "forward");
    EXPECT_TRUE(kga::analyze_function(*function, 1).records.empty());
}

TEST(AnalysisTest, PassesTaintedMemoryToCalleeWithoutMarkingPointerSecret) {
    auto load = kga::load_module("tests/fixtures/interprocedural.ll");
    ASSERT_TRUE(load.ok) << load.error;

    auto* function = load.module->getFunction("through_memory");
    ASSERT_NE(function, nullptr);

    const auto result = kga::analyze_function(*function, 0);
    ASSERT_EQ(result.records.size(), 1u);
    EXPECT_EQ(result.records.front().kind, kga::Kind::SecretBranch);
    EXPECT_EQ(result.records.front().function, "read_slot");
}

TEST(AnalysisTest, ReportsSecretOperandsAndPropagatesWritesThroughCalls) {
    auto load = kga::load_module("tests/fixtures/secret_operations.ll");
    ASSERT_TRUE(load.ok) << load.error;
    using kga::Kind;
    struct Example {
        const char* name;
        unsigned argument;
        std::vector<Kind> findings;
    };
    const Example examples[] = {
        {"choose", 0, {Kind::SecretSelect}},
        {"choose", 1, {}},
        {"dispatch", 0, {Kind::SecretSelect, Kind::SecretIndirectCall}},
        {"check_output", 0, {Kind::SecretBranch}},
        {"check_output", 1, {}},
        {"copy", 0, {Kind::SecretMemoryLength, Kind::SecretMemoryLength}},
    };
    for (const auto& example : examples) {
        SCOPED_TRACE(example.name);
        auto* function = load.module->getFunction(example.name);
        ASSERT_NE(function, nullptr);
        std::vector<Kind> findings;
        for (const auto& record : kga::analyze_function(*function, example.argument).records) {
            if (record.type == kga::RecordType::Finding) {
                EXPECT_EQ(record.function, example.name);
                findings.push_back(record.kind);
            }
        }
        EXPECT_EQ(findings, example.findings);
    }
}

TEST(AnalysisTest, ReportsSecretMemsetLengthAndSubsequentBranch) {
    auto load = kga::load_module("tests/fixtures/propagation.ll");
    ASSERT_TRUE(load.ok) << load.error;
    auto* function = load.module->getFunction("length");
    ASSERT_NE(function, nullptr);
    const auto result = kga::analyze_function(*function, 0);
    ASSERT_EQ(result.records.size(), 2u);
    EXPECT_EQ(result.records[0].kind, kga::Kind::SecretMemoryLength);
    EXPECT_EQ(result.records[1].kind, kga::Kind::SecretBranch);
}

TEST(AnalysisTest, ChecksCleanupOutputMaskedAccessAndAllocationSizes) {
    auto load = kga::load_module("tests/fixtures/boundaries.ll");
    ASSERT_TRUE(load.ok) << load.error;
    using kga::Kind;
    struct Example {
        const char* name;
        unsigned argument;
        std::vector<Kind> findings;
    };
    const Example examples[] = {
        {"cleanup", 0, {Kind::UnclearedBuffer}},
        {"safe", 0, {}},
        {"write_after_cleanup", 0, {Kind::UnclearedBuffer}},
        {"write_slot", 0, {Kind::SecretAddress, Kind::UnclearedBuffer}},
        {"write_slot", 1, {Kind::UnclearedBuffer}},
        {"output", 0, {Kind::SecretOutput, Kind::SecretOutput, Kind::SecretOutput}},
        {"output", 1, {Kind::SecretOutputLength}},
        {"allocate", 0, {Kind::SecretAllocationSize, Kind::SecretAllocationSize}},
        {"allocate", 1, {}},
        {"scatter", 0, {Kind::SecretMask}},
        {"scatter", 1, {Kind::SecretAddress}},
        {"scatter", 2, {}},
    };
    for (const auto& example : examples) {
        SCOPED_TRACE(example.name);
        auto* function = load.module->getFunction(example.name);
        ASSERT_NE(function, nullptr);
        std::vector<Kind> findings;
        for (const auto& record : kga::analyze_function(*function, example.argument).records) {
            if (record.type == kga::RecordType::Finding)
                findings.push_back(record.kind);
        }
        EXPECT_EQ(findings, example.findings);
    }
}

TEST(AnalysisTest, DescribesSecretLoopExitAsBranch) {
    auto load = kga::load_module("tests/fixtures/08_loop_phi.ll");
    ASSERT_TRUE(load.ok) << load.error;
    auto* function = load.module->getFunction("loop_phi");
    ASSERT_NE(function, nullptr);
    const auto result = kga::analyze_function(*function, 0);
    ASSERT_EQ(result.records.size(), 1u);
    EXPECT_EQ(result.records.front().kind, kga::Kind::SecretBranch);
    EXPECT_EQ(result.records.front().description, "Loop exit condition depends on secret");
}
