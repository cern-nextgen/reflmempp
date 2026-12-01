// Tests specific to PartitionedContainer (P2996 struct splitting).
#include "struct_splitter_layout.h"

#include <gtest/gtest.h>

TEST(StructSplitter, to_string) {
  EXPECT_EQ(decltype(SplitAoS<Point>::c)::to_string(), "PartitionedContainer1230");
  EXPECT_EQ(decltype(SplitSoA<Point>::c)::to_string(), "PartitionedContainer0_1_2_3");
  EXPECT_EQ(decltype(SplitSoAoS<Point>::c)::to_string(), "PartitionedContainer0_321");
}
