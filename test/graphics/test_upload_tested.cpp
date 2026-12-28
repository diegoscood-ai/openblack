/******************************************************************************
 * Copyright (c) 2018-2026 openblack developers
 *
 * For a complete list of all authors, please refer to contributors.md
 * Interested in contributing? Visit https://github.com/openblack/openblack
 *
 * openblack is licensed under the GNU General Public License version 3.
 *******************************************************************************/

#include <vector>

#include <gtest/gtest.h>

#include "Graphics/UploadTested.h"

using namespace openblack::graphics;

namespace
{
using Runs = std::vector<instance_upload::Run>;
}

TEST(UploadTested, TheRunsGivenAreTestedOnceInTheirLayout)
{
	upload_tested::Tested tested;
	tested.Give({{.first = 4, .count = 2}}, 7);
	EXPECT_EQ(tested.Take(7, 100), (Runs {{.first = 4, .count = 2}}));
	// taken once: the next upload tests every row
	EXPECT_EQ(tested.Take(7, 100), (Runs {{.first = 0, .count = 100}}));
}

TEST(UploadTested, ARelayoutAfterTheRunsWereGivenTestsEveryRow)
{
	upload_tested::Tested tested;
	tested.Give({{.first = 4, .count = 2}}, 7);
	// the refill gave way and the layout was made again: the rows moved
	EXPECT_EQ(tested.Take(8, 100), (Runs {{.first = 0, .count = 100}}));
}

TEST(UploadTested, DroppedRunsAreNotTested)
{
	upload_tested::Tested tested;
	tested.Give({{.first = 4, .count = 2}}, 7);
	tested.Drop();
	EXPECT_EQ(tested.Take(7, 100), (Runs {{.first = 0, .count = 100}}));
}
