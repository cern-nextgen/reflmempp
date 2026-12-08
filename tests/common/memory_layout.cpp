#include "fixture.h"

TEST_F(Common, MemoryLayout) { expect_layout<Point>(l.c, n); }
