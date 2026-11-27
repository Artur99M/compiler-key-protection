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
    for (const char* name : {"hint", "lanes", "alias", "length"}) {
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
