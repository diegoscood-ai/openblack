/******************************************************************************
 * Copyright (c) 2018-2026 openblack developers
 *
 * For a complete list of all authors, please refer to contributors.md
 * Interested in contributing? Visit https://github.com/openblack/openblack
 *
 * openblack is licensed under the GNU General Public License version 3.
 *******************************************************************************/

#include "Sha1.h"

#include <bit>

using namespace openblack;

sha1::Digest sha1::Of(std::span<const uint8_t> bytes)
{
	std::array<uint32_t, 5> h = {0x67452301u, 0xEFCDAB89u, 0x98BADCFEu, 0x10325476u, 0xC3D2E1F0u};
	// the message, a 1 bit, zeros to 56 bytes of 64, and its length in bits, big endian
	const uint64_t bits = static_cast<uint64_t>(bytes.size()) * 8;
	const size_t padded = ((bytes.size() + 8) / 64 + 1) * 64;
	std::array<uint8_t, 64> block {};
	std::array<uint32_t, 80> w {};
	for (size_t offset = 0; offset < padded; offset += 64)
	{
		for (size_t i = 0; i < 64; ++i)
		{
			const size_t at = offset + i;
			if (at < bytes.size())
			{
				block[i] = bytes[at];
			}
			else if (at == bytes.size())
			{
				block[i] = 0x80;
			}
			else if (at >= padded - 8)
			{
				block[i] = static_cast<uint8_t>(bits >> ((padded - 1 - at) * 8));
			}
			else
			{
				block[i] = 0;
			}
		}
		for (size_t i = 0; i < 16; ++i)
		{
			w[i] = (static_cast<uint32_t>(block[i * 4]) << 24) | (static_cast<uint32_t>(block[(i * 4) + 1]) << 16) |
			       (static_cast<uint32_t>(block[(i * 4) + 2]) << 8) | static_cast<uint32_t>(block[(i * 4) + 3]);
		}
		for (size_t i = 16; i < 80; ++i)
		{
			w[i] = std::rotl(w[i - 3] ^ w[i - 8] ^ w[i - 14] ^ w[i - 16], 1);
		}
		auto [a, b, c, d, e] = h;
		for (size_t i = 0; i < 80; ++i)
		{
			uint32_t f = 0;
			uint32_t k = 0;
			if (i < 20)
			{
				f = (b & c) | (~b & d);
				k = 0x5A827999u;
			}
			else if (i < 40)
			{
				f = b ^ c ^ d;
				k = 0x6ED9EBA1u;
			}
			else if (i < 60)
			{
				f = (b & c) | (b & d) | (c & d);
				k = 0x8F1BBCDCu;
			}
			else
			{
				f = b ^ c ^ d;
				k = 0xCA62C1D6u;
			}
			const uint32_t next = std::rotl(a, 5) + f + e + k + w[i];
			e = d;
			d = c;
			c = std::rotl(b, 30);
			b = a;
			a = next;
		}
		h[0] += a;
		h[1] += b;
		h[2] += c;
		h[3] += d;
		h[4] += e;
	}
	Digest digest {};
	for (size_t i = 0; i < 20; ++i)
	{
		digest[i] = static_cast<uint8_t>(h[i / 4] >> (24 - ((i % 4) * 8)));
	}
	return digest;
}

std::string sha1::HexOf(const Digest& digest)
{
	constexpr std::string_view k_Digits = "0123456789abcdef";
	std::string hex;
	for (const auto byte : digest)
	{
		hex.push_back(k_Digits[byte >> 4]);
		hex.push_back(k_Digits[byte & 0xF]);
	}
	return hex;
}
