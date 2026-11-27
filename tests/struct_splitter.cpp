// Tests specific to PartitionedContainer (P2996 struct splitting).
#include "struct_splitter_layout.h"

#include <gtest/gtest.h>

TEST(StructSplitter, to_string) {
  EXPECT_EQ(decltype(SplitAoS::c)::to_string(), "PartitionedContainer1203");
  EXPECT_EQ(decltype(SplitSoA::c)::to_string(), "PartitionedContainer0_1_2_3");
  EXPECT_EQ(decltype(SplitSoAoS::c)::to_string(), "PartitionedContainer0_21_3");
}
