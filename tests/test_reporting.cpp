#include <gtest/gtest.h>

#include "reporting/Reporting.h"

TEST(ReportingTest, EscapesCsvSeparatorsAndQuotes) {
    EXPECT_EQ(kga::csv_escape("secret_branch"), "secret_branch");
    EXPECT_EQ(kga::csv_escape("a,b"), "\"a,b\"");
    EXPECT_EQ(kga::csv_escape("say \"yes\"\r\nnext"), "\"say \"\"yes\"\"\r\nnext\"");
}
