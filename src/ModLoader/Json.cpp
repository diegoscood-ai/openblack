/******************************************************************************
 * Copyright (c) 2018-2026 openblack developers
 *
 * For a complete list of all authors, please refer to contributors.md
 * Interested in contributing? Visit https://github.com/openblack/openblack
 *
 * openblack is licensed under the GNU General Public License version 3.
 *******************************************************************************/

#include "Json.h"

#include <charconv>
#include <cstdint>

namespace mod_loader::json
{
namespace
{
constexpr int k_DeepestNesting = 64;

class Reader
{
public:
	explicit Reader(std::string_view text)
	    : _text(text)
	{
	}

	std::optional<Value> Document(std::string& error)
	{
		auto value = Read(0);
		Spaces();
		if (value.has_value() && _at != _text.size())
		{
			_error = "text after the value";
			value.reset();
		}
		if (!value.has_value())
		{
			error = _error + " at byte " + std::to_string(_at);
		}
		return value;
	}

private:
	void Spaces()
	{
		while (_at < _text.size() && (_text[_at] == ' ' || _text[_at] == '\t' || _text[_at] == '\n' || _text[_at] == '\r'))
		{
			++_at;
		}
	}

	bool Word(std::string_view word)
	{
		if (_text.substr(_at, word.size()) != word)
		{
			return false;
		}
		_at += word.size();
		return true;
	}

	std::optional<Value> Read(int depth)
	{
		if (depth > k_DeepestNesting)
		{
			_error = "nested too deep";
			return std::nullopt;
		}
		Spaces();
		if (_at >= _text.size())
		{
			_error = "the text ends where a value is wanted";
			return std::nullopt;
		}
		const char c = _text[_at];
		if (c == '{')
		{
			return Object(depth);
		}
		if (c == '[')
		{
			return Array(depth);
		}
		if (c == '"')
		{
			auto text = Text();
			if (!text.has_value())
			{
				return std::nullopt;
			}
			return Value {.kind = Value::Kind::Text, .text = std::move(*text)};
		}
		if (Word("true"))
		{
			return Value {.kind = Value::Kind::Boolean, .boolean = true};
		}
		if (Word("false"))
		{
			return Value {.kind = Value::Kind::Boolean, .boolean = false};
		}
		if (Word("null"))
		{
			return Value {};
		}
		return Number();
	}

	std::optional<Value> Object(int depth)
	{
		++_at;
		Value object {.kind = Value::Kind::Object};
		Spaces();
		if (_at < _text.size() && _text[_at] == '}')
		{
			++_at;
			return object;
		}
		while (true)
		{
			Spaces();
			if (_at >= _text.size() || _text[_at] != '"')
			{
				_error = "a member's name is wanted";
				return std::nullopt;
			}
			auto name = Text();
			if (!name.has_value())
			{
				return std::nullopt;
			}
			Spaces();
			if (_at >= _text.size() || _text[_at] != ':')
			{
				_error = "a ':' is wanted";
				return std::nullopt;
			}
			++_at;
			auto value = Read(depth + 1);
			if (!value.has_value())
			{
				return std::nullopt;
			}
			object.members.emplace_back(std::move(*name), std::move(*value));
			Spaces();
			if (_at < _text.size() && _text[_at] == ',')
			{
				++_at;
				continue;
			}
			if (_at < _text.size() && _text[_at] == '}')
			{
				++_at;
				return object;
			}
			_error = "a ',' or a '}' is wanted";
			return std::nullopt;
		}
	}

	std::optional<Value> Array(int depth)
	{
		++_at;
		Value array {.kind = Value::Kind::Array};
		Spaces();
		if (_at < _text.size() && _text[_at] == ']')
		{
			++_at;
			return array;
		}
		while (true)
		{
			auto value = Read(depth + 1);
			if (!value.has_value())
			{
				return std::nullopt;
			}
			array.items.push_back(std::move(*value));
			Spaces();
			if (_at < _text.size() && _text[_at] == ',')
			{
				++_at;
				continue;
			}
			if (_at < _text.size() && _text[_at] == ']')
			{
				++_at;
				return array;
			}
			_error = "a ',' or a ']' is wanted";
			return std::nullopt;
		}
	}

	/// A code point as UTF-8
	static void Append(std::string& text, uint32_t code)
	{
		if (code < 0x80)
		{
			text += static_cast<char>(code);
		}
		else if (code < 0x800)
		{
			text += static_cast<char>(0xC0 | (code >> 6));
			text += static_cast<char>(0x80 | (code & 0x3F));
		}
		else if (code < 0x10000)
		{
			text += static_cast<char>(0xE0 | (code >> 12));
			text += static_cast<char>(0x80 | ((code >> 6) & 0x3F));
			text += static_cast<char>(0x80 | (code & 0x3F));
		}
		else
		{
			text += static_cast<char>(0xF0 | (code >> 18));
			text += static_cast<char>(0x80 | ((code >> 12) & 0x3F));
			text += static_cast<char>(0x80 | ((code >> 6) & 0x3F));
			text += static_cast<char>(0x80 | (code & 0x3F));
		}
	}

	std::optional<uint32_t> Hex4()
	{
		if (_at + 4 > _text.size())
		{
			return std::nullopt;
		}
		uint32_t code = 0;
		const auto* first = _text.data() + _at;
		const auto [end, result] = std::from_chars(first, first + 4, code, 16);
		if (result != std::errc {} || end != first + 4)
		{
			return std::nullopt;
		}
		_at += 4;
		return code;
	}

	std::optional<std::string> Text()
	{
		++_at;
		std::string text;
		while (_at < _text.size())
		{
			const char c = _text[_at++];
			if (c == '"')
			{
				return text;
			}
			if (static_cast<unsigned char>(c) < 0x20)
			{
				_error = "a control character in a text";
				return std::nullopt;
			}
			if (c != '\\')
			{
				text += c;
				continue;
			}
			if (_at >= _text.size())
			{
				break;
			}
			const char escape = _text[_at++];
			switch (escape)
			{
			case '"':
			case '\\':
			case '/':
				text += escape;
				break;
			case 'b':
				text += '\b';
				break;
			case 'f':
				text += '\f';
				break;
			case 'n':
				text += '\n';
				break;
			case 'r':
				text += '\r';
				break;
			case 't':
				text += '\t';
				break;
			case 'u':
			{
				auto code = Hex4();
				if (!code.has_value())
				{
					_error = "a bad \\u escape";
					return std::nullopt;
				}
				// a surrogate pair
				if (*code >= 0xD800 && *code < 0xDC00 && Word("\\u"))
				{
					const auto low = Hex4();
					if (!low.has_value() || *low < 0xDC00 || *low >= 0xE000)
					{
						_error = "a bad surrogate pair";
						return std::nullopt;
					}
					*code = 0x10000 + ((*code - 0xD800) << 10) + (*low - 0xDC00);
				}
				Append(text, *code);
				break;
			}
			default:
				_error = "a bad escape";
				return std::nullopt;
			}
		}
		_error = "the text ends inside a text";
		return std::nullopt;
	}

	std::optional<Value> Number()
	{
		const auto start = _at;
		if (_at < _text.size() && _text[_at] == '-')
		{
			++_at;
		}
		while (_at < _text.size() && ((_text[_at] >= '0' && _text[_at] <= '9') || _text[_at] == '.' || _text[_at] == 'e' ||
		                              _text[_at] == 'E' || _text[_at] == '+' || _text[_at] == '-'))
		{
			++_at;
		}
		double number = 0.0;
		const auto* first = _text.data() + start;
		const auto* last = _text.data() + _at;
		const auto [end, result] = std::from_chars(first, last, number);
		if (start == _at || result != std::errc {} || end != last)
		{
			_error = "not a value";
			_at = start;
			return std::nullopt;
		}
		return Value {.kind = Value::Kind::Number, .number = number};
	}

	std::string_view _text;
	size_t _at {0};
	std::string _error;
};
} // namespace

const Value* Value::Member(std::string_view name) const
{
	if (kind != Kind::Object)
	{
		return nullptr;
	}
	for (const auto& [key, value] : members)
	{
		if (key == name)
		{
			return &value;
		}
	}
	return nullptr;
}

std::string_view Value::TextOr(std::string_view fallback) const
{
	return kind == Kind::Text ? std::string_view(text) : fallback;
}

std::optional<Value> Parse(std::string_view text, std::string& error)
{
	return Reader(text).Document(error);
}

} // namespace mod_loader::json
