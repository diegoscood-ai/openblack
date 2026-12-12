/******************************************************************************
 * Copyright (c) 2018-2026 openblack developers
 *
 * For a complete list of all authors, please refer to contributors.md
 * Interested in contributing? Visit https://github.com/openblack/openblack
 *
 * openblack is licensed under the GNU General Public License version 3.
 *******************************************************************************/

#include <string>

#include <gtest/gtest.h>

#include "ModLoader/Json.h"

using namespace mod_loader::json;

TEST(ModJson, ACatalogsValuesRead)
{
	std::string error;
	const auto value = Parse(R"( {"format": "bw-modular-catalog", "version": 1, "ok": true, "none": null,
	  "list": [1.5, -2e2, "a\"b\\c\u00e9\ud83d\ude00"], "nested": {"x": {}}} )",
	                         error);
	ASSERT_TRUE(value.has_value()) << error;
	EXPECT_EQ(value->Member("format")->TextOr(""), "bw-modular-catalog");
	EXPECT_EQ(value->Member("version")->number, 1.0);
	EXPECT_TRUE(value->Member("ok")->boolean);
	EXPECT_EQ(value->Member("none")->kind, Value::Kind::Null);
	const auto& list = value->Member("list")->items;
	ASSERT_EQ(list.size(), 3u);
	EXPECT_EQ(list[0].number, 1.5);
	EXPECT_EQ(list[1].number, -200.0);
	EXPECT_EQ(list[2].text, "a\"b\\c\xc3\xa9\xf0\x9f\x98\x80");
	EXPECT_EQ(value->Member("nested")->Member("x")->kind, Value::Kind::Object);
	EXPECT_EQ(value->Member("missing"), nullptr);
	EXPECT_EQ(list[0].Member("x"), nullptr);
}

TEST(ModJson, WhatIsNotJsonIsSaidWithItsPlace)
{
	std::string error;
	EXPECT_FALSE(Parse("{\"a\": }", error).has_value());
	EXPECT_NE(error.find("at byte"), std::string::npos);
	EXPECT_FALSE(Parse("[1, 2", error).has_value());
	EXPECT_FALSE(Parse("{} x", error).has_value());
	EXPECT_FALSE(Parse("\"open", error).has_value());
	EXPECT_FALSE(Parse(std::string(70, '[') + std::string(70, ']'), error).has_value());
	EXPECT_EQ(error.substr(0, 15), "nested too deep");
}
