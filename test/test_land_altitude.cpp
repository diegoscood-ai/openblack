/*******************************************************************************
 * Copyright (c) 2018-2026 openblack developers
 *
 * For a complete list of all authors, please refer to contributors.md
 * Interested in contributing? Visit https://github.com/openblack/openblack
 *
 * openblack is licensed under the GNU General Public License version 3.
 *******************************************************************************/

#include <cstdint>
#include <cstring>

#include <array>

#include <gtest/gtest.h>

#include "3D/LandHeights.h"

using namespace openblack;

namespace
{
/// One point in a cell: the cell's four corner altitudes and its split bit, the point's fractions in the cell, and the
/// height the original's land altitude lookup gives there, as float bits (read from the frozen exe through the oracle,
/// the cell put at the map's corner of a block of its own)
struct Case
{
	int64_t a00;
	int64_t a01;
	int64_t a10;
	int64_t a11;
	bool split;
	uint32_t fractionX;
	uint32_t fractionZ;
	uint32_t bits;
};

constexpr std::array<Case, 354> k_Cases = {{
    {0, 0, 3, 255, true, 0xD623, 0x8D09, 0x4284244Du},        {0, 1, 255, 255, true, 0x0C95, 0x7B00, 0x41002333u},
    {0, 3, 255, 1, false, 0x75D2, 0x7EC5, 0x00000000u},       {0, 4, 1, 3, false, 0xDBD0, 0x1685, 0x00000000u},
    {0, 5, 3, 255, true, 0xDFA9, 0x807B, 0x427F5534u},        {0, 255, 4, 3, false, 0xD815, 0x4D39, 0x3FBA4290u},
    {1, 0, 4, 5, false, 0x3381, 0x6C0F, 0x3F2AD99Au},         {1, 1, 4, 3, false, 0x1DD9, 0x5896, 0x00000000u},
    {1, 3, 0, 5, false, 0x6087, 0xAE60, 0x3FA0CCCDu},         {1, 4, 5, 1, true, 0x29EA, 0x92E7, 0x40042852u},
    {1, 5, 5, 4, false, 0x55D9, 0xFE0F, 0x40467CCDu},         {1, 255, 3, 255, false, 0x635D, 0x87A7, 0x42B43180u},
    {3, 0, 4, 1, false, 0x487C, 0xB74B, 0x00000000u},         {3, 1, 5, 3, true, 0x4148, 0x9856, 0x3F59C000u},
    {3, 3, 255, 5, false, 0x8E99, 0xEB67, 0x3FEDD99Au},       {3, 4, 255, 5, true, 0xA889, 0x1B99, 0x42E0CE52u},
    {3, 5, 3, 0, true, 0x3D9A, 0x52EB, 0x3F89599Au},          {3, 255, 1, 1, false, 0xEB77, 0x35A4, 0x00000000u},
    {4, 0, 1, 255, true, 0x2302, 0xC474, 0x3E860000u},        {4, 1, 4, 1, false, 0x8AAB, 0x707C, 0x3FC0F5C3u},
    {4, 3, 3, 255, true, 0x0FCA, 0xBF5E, 0x3F060000u},        {4, 4, 3, 4, true, 0xF853, 0x79C0, 0x3FA223D7u},
    {4, 5, 0, 5, true, 0x3BE3, 0xAB7D, 0x4020A1ECu},          {4, 255, 0, 255, true, 0xC0FA, 0xCDBD, 0x4308D040u},
    {5, 0, 3, 0, false, 0x7369, 0x3808, 0x4013BC29u},         {5, 1, 0, 1, false, 0x859B, 0xAD07, 0x3FC4FAE2u},
    {5, 3, 1, 255, false, 0x06D1, 0xDED4, 0x40C4A51Fu},       {5, 4, 5, 0, true, 0x016B, 0x1F1B, 0x4051351Fu},
    {5, 5, 0, 255, false, 0xF9A9, 0xFF3C, 0x4326451Au},       {5, 255, 3, 3, true, 0x6072, 0xBD79, 0x42D711ECu},
    {255, 0, 3, 0, true, 0x5132, 0x7562, 0x421D6071u},        {255, 1, 1, 0, true, 0x671C, 0xE9BA, 0x3EEBD70Bu},
    {255, 3, 0, 4, true, 0xBEBD, 0xDFD3, 0x400A5AE2u},        {255, 4, 0, 0, false, 0x03BD, 0xBD30, 0x423AA5B9u},
    {255, 5, 4, 3, false, 0xC863, 0x7F2D, 0x421C8A0Au},       {255, 255, 4, 1, true, 0x1C8D, 0x376C, 0x431874D7u},
    {10, 200, 50, 120, false, 0x0000, 0x0000, 0x40D66667u},   {10, 200, 50, 120, true, 0x0000, 0x0000, 0x40D66667u},
    {10, 200, 50, 120, false, 0xFFFF, 0xFFFF, 0x42A03967u},   {10, 200, 50, 120, true, 0xFFFF, 0xFFFF, 0x42A0DA33u},
    {10, 200, 50, 120, false, 0x0000, 0xFFFF, 0x430580B3u},   {10, 200, 50, 120, true, 0x0000, 0xFFFF, 0x430580B3u},
    {10, 200, 50, 120, false, 0xFFFF, 0x0000, 0x420594CDu},   {10, 200, 50, 120, true, 0xFFFF, 0x0000, 0x420594CDu},
    {10, 200, 50, 120, false, 0x8000, 0x7FFF, 0x422D779Au},   {10, 200, 50, 120, true, 0x8000, 0x7FFF, 0x42A68167u},
    {10, 200, 50, 120, false, 0x7FFF, 0x8000, 0x422F099Au},   {10, 200, 50, 120, true, 0x7FFF, 0x8000, 0x42A74A67u},
    {10, 200, 50, 120, false, 0x8000, 0x8000, 0x422E3333u},   {10, 200, 50, 120, true, 0x8000, 0x8000, 0x42A78000u},
    {10, 200, 50, 120, false, 0x1234, 0xEDCB, 0x42F19100u},   {10, 200, 50, 120, true, 0x1234, 0xEDCB, 0x42FCDF67u},
    {10, 200, 50, 120, false, 0x1234, 0xEDCC, 0x42F19100u},   {10, 200, 50, 120, true, 0x1234, 0xEDCC, 0x42FD8034u},
    {130, 245, 225, 236, true, 0x2D34, 0x53CC, 0x42F68A00u},  {19, 168, 191, 133, false, 0x1D0E, 0x33D5, 0x41EFB148u},
    {3, 5, 7, 5, true, 0xF87F, 0x923F, 0x407B4000u},          {0, 172, 128, 165, true, 0x999D, 0x7290, 0x42C55F62u},
    {200, 29, 53, 136, true, 0x6433, 0x81D6, 0x42172DE2u},    {3, 6, 1, 7, true, 0x07B3, 0x856D, 0x4005AA3Eu},
    {255, 169, 225, 68, true, 0x4803, 0xDBFA, 0x42DACD57u},   {83, 108, 1, 227, true, 0x2DDD, 0xC495, 0x426B1B71u},
    {88, 205, 242, 183, true, 0x13D2, 0xD728, 0x43047408u},   {6, 1, 1, 0, true, 0xCD02, 0x3811, 0x3F282B85u},
    {103, 233, 191, 115, true, 0x93C5, 0x0412, 0x42D07429u},  {2, 4, 3, 4, false, 0x2E6D, 0x6B9A, 0x3F8F6148u},
    {237, 31, 23, 95, true, 0x13DE, 0xBEAE, 0x4236D8E2u},     {7, 4, 4, 6, true, 0x846C, 0x95C1, 0x4033E51Fu},
    {150, 103, 91, 244, true, 0x070F, 0x9907, 0x42A132A4u},   {29, 70, 173, 55, false, 0x9A1D, 0x160C, 0x428D595Cu},
    {143, 126, 94, 64, false, 0x08AB, 0xEC61, 0x42A80600u},   {59, 171, 192, 4, true, 0x8CEF, 0xC019, 0x42A9BD85u},
    {4, 6, 5, 1, true, 0x8619, 0x6ABB, 0x4065799Au},          {67, 88, 159, 179, true, 0xB6AD, 0x374B, 0x42B77857u},
    {204, 118, 190, 62, true, 0x33ED, 0x1613, 0x4301DC10u},   {21, 94, 64, 184, false, 0x347D, 0xAE60, 0x426E3F71u},
    {242, 179, 32, 42, true, 0x5A55, 0xF829, 0x42AEE6C3u},    {77, 36, 31, 172, false, 0xBF4B, 0xE4DA, 0x42BE379Au},
    {235, 95, 111, 203, true, 0x4571, 0x9CCA, 0x429BCBC3u},   {177, 105, 99, 63, false, 0x1348, 0xFA8D, 0x428AC8C3u},
    {17, 130, 132, 172, true, 0x7159, 0x5073, 0x428A1E95u},   {208, 240, 166, 58, true, 0xA75E, 0x5D41, 0x42FEA700u},
    {224, 200, 92, 43, true, 0xB2A3, 0xE887, 0x427FC067u},    {245, 96, 196, 101, true, 0x81A0, 0x9F60, 0x42B4403Eu},
    {15, 200, 132, 115, false, 0xA94F, 0xE381, 0x42A4B9CDu},  {4, 1, 1, 5, true, 0xBD62, 0x9CEE, 0x3F951333u},
    {4, 6, 7, 0, false, 0x7710, 0x34E6, 0x402A58F6u},         {230, 68, 21, 228, false, 0xD64D, 0xE69E, 0x43123233u},
    {148, 154, 236, 36, true, 0x7A12, 0x3A23, 0x43002B3Eu},   {13, 22, 228, 116, true, 0x4944, 0xCAEF, 0x42421C90u},
    {165, 192, 3, 62, true, 0xEFFA, 0x048C, 0x4118019Au},     {65, 45, 57, 49, true, 0xC51E, 0x94FF, 0x4209E4F6u},
    {0, 7, 5, 1, true, 0xCD02, 0xCF52, 0x3FC9AB85u},          {250, 75, 173, 52, false, 0xC9F8, 0xE9E4, 0x4242BD5Cu},
    {243, 13, 101, 136, true, 0x58D2, 0x1A66, 0x42E4E8E2u},   {252, 209, 97, 98, false, 0xE18E, 0xE491, 0x429BA239u},
    {201, 203, 76, 12, true, 0x4727, 0x36CC, 0x42DF7343u},    {76, 220, 193, 107, true, 0x40DE, 0x7B52, 0x42E9BF0Bu},
    {128, 57, 97, 159, false, 0x209B, 0x8F21, 0x428775DCu},   {5, 0, 1, 4, false, 0x5917, 0x5B52, 0x4045D148u},
    {7, 6, 3, 5, false, 0x5941, 0x843C, 0x4083923Eu},         {4, 4, 2, 7, true, 0x77C8, 0x1662, 0x3FB7947Bu},
    {218, 70, 208, 205, true, 0x5C64, 0xB0B8, 0x42A01133u},   {139, 128, 3, 155, false, 0xAA2D, 0xC64F, 0x42C6E2A4u},
    {161, 137, 96, 138, true, 0x4A62, 0x8311, 0x42AE1B15u},   {77, 201, 207, 94, false, 0x1307, 0x2032, 0x42629DF6u},
    {6, 1, 4, 2, false, 0xA13E, 0xCDF9, 0x3FE11EB9u},         {20, 75, 16, 210, false, 0xD7FB, 0x6D3B, 0x4284FC0Au},
    {92, 158, 233, 131, false, 0x911C, 0x77F2, 0x42A6C310u},  {6, 4, 1, 6, true, 0x6ADA, 0xBA91, 0x401467AEu},
    {5, 7, 6, 2, true, 0x88BD, 0x094D, 0x407031ECu},          {3, 6, 7, 3, true, 0x3299, 0xBE7B, 0x40799334u},
    {1, 5, 2, 2, false, 0x94A9, 0x0B41, 0x00000000u},         {0, 3, 2, 2, true, 0x0FF7, 0x47A9, 0x00000000u},
    {2, 3, 2, 5, true, 0x1158, 0x9144, 0x00000000u},          {50, 134, 53, 90, false, 0xAA77, 0xA750, 0x424C0685u},
    {2, 5, 7, 6, false, 0x1394, 0x286B, 0x3F12BAE2u},         {39, 92, 155, 8, false, 0x80A5, 0xA895, 0x41AA58F6u},
    {201, 77, 211, 44, true, 0x1901, 0x1799, 0x42FFB85Du},    {104, 116, 155, 241, false, 0xD2BA, 0xB839, 0x430B1FDCu},
    {15, 143, 119, 25, true, 0xB22B, 0xF09B, 0x42331971u},    {26, 125, 112, 252, false, 0xA535, 0x8C73, 0x42D3B5A4u},
    {207, 104, 123, 210, false, 0x0D85, 0x1C54, 0x4306BF9Fu}, {3, 3, 6, 4, false, 0xC8C3, 0x237F, 0x403D4667u},
    {6, 6, 7, 4, true, 0x9AAB, 0xB1DA, 0x40756334u},          {63, 237, 204, 16, false, 0xAEA8, 0x4EFD, 0x42881552u},
    {1, 3, 1, 7, false, 0xAF75, 0xF68F, 0x404D3000u},         {0, 4, 3, 4, true, 0x5482, 0x20EA, 0x3EAB851Fu},
    {195, 129, 161, 205, true, 0x9C87, 0xBB07, 0x42DB06F6u},  {119, 7, 151, 107, false, 0x594E, 0x3A28, 0x42A10267u},
    {139, 171, 39, 181, false, 0xE8FA, 0xE168, 0x42E80F90u},  {191, 118, 49, 226, true, 0x050A, 0x008D, 0x42FC393Eu},
    {1, 4, 2, 6, true, 0x43A1, 0xBFF7, 0x4000A3D7u},          {244, 204, 56, 199, true, 0xDC33, 0x08B8, 0x4259951Fu},
    {207, 246, 30, 214, false, 0x9C4E, 0x38BF, 0x42BAC890u},  {119, 223, 222, 84, false, 0x1110, 0xE477, 0x43079AB6u},
    {197, 157, 137, 227, false, 0xCC1D, 0x34D9, 0x42E0687Bu}, {82, 94, 102, 92, false, 0xB125, 0xEC77, 0x4275B39Au},
    {89, 112, 209, 151, true, 0x807E, 0x8AE7, 0x42D408B9u},   {158, 205, 116, 1, true, 0x9158, 0xD269, 0x42938E9Au},
    {4, 7, 7, 5, false, 0xEAE8, 0xAFAF, 0x40667AE2u},         {181, 29, 17, 179, false, 0x9D33, 0xBE92, 0x42D6A40Bu},
    {240, 43, 194, 4, true, 0x7B76, 0x3E1D, 0x42E40D1Fu},     {1, 2, 7, 4, true, 0xF9F5, 0x761E, 0x406C2CCDu},
    {237, 63, 75, 74, false, 0x49FD, 0x0C5F, 0x42FF9D90u},    {5, 2, 3, 2, false, 0x41AC, 0x35B1, 0x4037BF5Cu},
    {3, 248, 230, 160, true, 0x158B, 0x2664, 0x421538B9u},    {15, 4, 132, 101, true, 0xC846, 0x0B76, 0x428DF376u},
    {84, 250, 198, 245, false, 0xD5BB, 0x320D, 0x42FBF63Eu},  {15, 82, 47, 196, false, 0x0D91, 0x21B8, 0x419DB8E2u},
    {249, 104, 53, 229, true, 0x5AE6, 0x1C3E, 0x42DC12F6u},   {10, 105, 232, 19, false, 0xF0E8, 0xDD7B, 0x41B78F1Fu},
    {201, 15, 23, 42, true, 0xE84A, 0x4922, 0x418AC0B9u},     {7, 3, 4, 3, true, 0x0789, 0x3E15, 0x407F1A3Eu},
    {229, 115, 109, 130, false, 0xC74E, 0xC0DC, 0x42CAF7D7u}, {102, 24, 58, 177, false, 0x6DC7, 0x094B, 0x426A5D29u},
    {4, 1, 3, 7, true, 0x6354, 0x89DF, 0x3E566667u},          {248, 66, 60, 191, true, 0xFA8D, 0x8F0D, 0x42AE879Fu},
    {17, 70, 192, 10, true, 0x1197, 0x027B, 0x419BA0E2u},     {107, 43, 125, 44, false, 0x71A1, 0x4FA9, 0x4271105Du},
    {89, 177, 43, 160, true, 0xF7F0, 0xD9EE, 0x42BF5100u},    {131, 196, 47, 163, true, 0xE12D, 0xD66A, 0x42C645DCu},
    {160, 155, 227, 29, true, 0xC80D, 0x461A, 0x4306485Cu},   {4, 6, 4, 4, true, 0x0574, 0x6049, 0x404BAE15u},
    {230, 99, 98, 242, false, 0x4BAD, 0xA214, 0x42FD4139u},   {5, 6, 6, 2, false, 0x66C8, 0x8498, 0x40282B85u},
    {206, 188, 55, 81, false, 0x361C, 0xE97F, 0x42DFD7C3u},   {177, 119, 27, 4, true, 0xDA8E, 0xAD3F, 0x4198E815u},
    {157, 219, 132, 125, true, 0xF2D7, 0xA997, 0x42B19380u},  {141, 99, 32, 36, true, 0xEA66, 0xDFFD, 0x41DB3734u},
    {50, 187, 237, 23, false, 0xDF2A, 0xC9A7, 0x41F08252u},   {229, 46, 230, 56, false, 0x1564, 0x024E, 0x431892FEu},
    {16, 84, 234, 71, false, 0xC6F3, 0xCBC9, 0x422071AEu},    {6, 35, 39, 56, true, 0x6393, 0x4A08, 0x41917EA4u},
    {22, 28, 218, 55, true, 0xB055, 0x3A85, 0x42D3DDD7u},     {60, 152, 253, 65, false, 0xD2F8, 0xEC6E, 0x4244D55Cu},
    {4, 3, 1, 3, true, 0x62B0, 0x33AC, 0x3F8F6148u},          {8, 217, 20, 229, true, 0xA808, 0x707E, 0x428FCC7Bu},
    {108, 65, 254, 98, false, 0x0601, 0x5B26, 0x427A8C71u},   {247, 104, 110, 61, false, 0x9897, 0xA135, 0x42B041D2u},
    {208, 4, 53, 21, true, 0x1A91, 0xA012, 0x422D8D0Bu},      {173, 195, 48, 179, true, 0x6617, 0x6CC0, 0x42B184C3u},
    {5, 6, 6, 4, true, 0xE291, 0xCA1A, 0x4047A8F6u},          {1, 6, 6, 6, false, 0xA795, 0x20B0, 0x4027D5C3u},
    {5, 4, 1, 0, true, 0xF786, 0xA92C, 0x3EA4D1ECu},          {236, 85, 143, 191, false, 0xB727, 0x103B, 0x42E72D1Au},
    {7, 7, 5, 4, false, 0x1A40, 0xCB50, 0x408F8C29u},         {3, 7, 0, 7, false, 0xF4C8, 0xB461, 0x40530CCDu},
    {5, 4, 7, 1, true, 0xA2EF, 0xD789, 0x400351ECu},          {221, 108, 13, 220, true, 0x5E5C, 0xAD81, 0x425BCA9Au},
    {7, 5, 6, 5, false, 0x14DA, 0x878B, 0x407EEF5Du},         {239, 74, 35, 22, false, 0x5918, 0x071F, 0x42E0BF95u},
    {3, 4, 4, 2, true, 0xE4E4, 0x5FA6, 0x3FFD4290u},          {27, 129, 245, 74, false, 0xE00E, 0x2CB1, 0x42FC66CDu},
    {230, 120, 177, 243, false, 0x502A, 0x5452, 0x431BAB9Au}, {0, 0, 5, 2, true, 0xFFA7, 0x2E18, 0x402FE000u},
    {228, 166, 185, 153, true, 0x3DF2, 0xB2C6, 0x42EA0610u},  {6, 7, 1, 4, false, 0xD520, 0x621F, 0x40002333u},
    {13, 247, 201, 15, false, 0xE472, 0x10B4, 0x42E23571u},   {47, 6, 144, 217, true, 0x2E6D, 0x5E04, 0x42045333u},
    {111, 114, 15, 75, false, 0x03C3, 0xC40E, 0x42973495u},   {40, 54, 219, 163, true, 0x3831, 0x1147, 0x4256A15Du},
    {77, 7, 175, 213, false, 0xB173, 0x9A95, 0x42E09B67u},    {243, 32, 70, 127, false, 0x04AF, 0x3BF2, 0x43033921u},
    {4, 5, 2, 0, false, 0xBFE9, 0x0FBC, 0x3F2E3333u},         {38, 92, 157, 192, false, 0x2E94, 0x6E77, 0x42542E3Eu},
    {2, 2, 5, 2, false, 0x0C71, 0x4E22, 0x00000000u},         {1, 0, 4, 2, false, 0xF8C2, 0x0D50, 0x401D7333u},
    {69, 250, 233, 130, true, 0x075B, 0x494B, 0x42A7A180u},   {159, 225, 235, 167, false, 0x9ADD, 0x2058, 0x43037771u},
    {125, 125, 57, 205, true, 0xE5E2, 0x5DD3, 0x42891EA4u},   {5, 7, 3, 6, false, 0x3826, 0xFFC8, 0x409138F6u},
    {81, 183, 79, 100, false, 0x53C6, 0xA8F2, 0x42A22D39u},   {87, 178, 147, 188, true, 0x1CB9, 0x4DEC, 0x42A20D10u},
    {125, 18, 96, 66, false, 0x4069, 0x08AA, 0x429C875Cu},    {105, 253, 153, 251, true, 0xF295, 0xAADC, 0x43122F85u},
    {5, 3, 3, 0, true, 0xAF01, 0x65EE, 0x3FED2E15u},          {139, 82, 110, 194, true, 0xD563, 0x498F, 0x429A49D7u},
    {221, 63, 9, 30, false, 0x2592, 0x054E, 0x42FFA195u},     {191, 89, 141, 106, true, 0x5014, 0x8648, 0x42A37585u},
    {212, 121, 242, 172, true, 0x3B9F, 0x8F82, 0x42E13ADDu},  {3, 1, 3, 5, false, 0x5967, 0x95BD, 0x3F951333u},
    {1, 81, 13, 102, true, 0x48F8, 0x214C, 0x4117207Bu},      {158, 142, 136, 237, false, 0xCD31, 0xF0BD, 0x4312C79Cu},
    {20, 75, 35, 252, true, 0x3279, 0x6058, 0x41E97400u},     {235, 21, 143, 17, true, 0xFE5F, 0x9E58, 0x422EE971u},
    {4, 1, 4, 3, true, 0x73D2, 0x1D8A, 0x4018170Au},          {2, 7, 2, 2, false, 0x06B7, 0x52C4, 0x3FB23852u},
    {132, 30, 89, 58, true, 0x2E52, 0xC8C5, 0x41EEFB0Bu},     {107, 119, 151, 151, false, 0xB73A, 0xB02A, 0x42B986F6u},
    {3, 4, 3, 3, false, 0xD7B0, 0x4D2B, 0x00000000u},         {5, 1, 0, 7, false, 0xD09C, 0xED68, 0x40845333u},
    {6, 3, 7, 1, true, 0x0875, 0x7B35, 0x4044D000u},          {239, 120, 232, 57, false, 0x6B9B, 0x2596, 0x430D3933u},
    {126, 199, 217, 159, false, 0x7651, 0x639F, 0x42C2FDAEu}, {19, 27, 176, 203, true, 0x6A34, 0x9C2C, 0x426F663Eu},
    {0, 1, 6, 0, true, 0xFF76, 0x9CAC, 0x3FC90000u},          {6, 7, 5, 5, false, 0x9864, 0xECB9, 0x4075E3D7u},
    {232, 244, 185, 202, false, 0xD03E, 0x0994, 0x4302413Bu}, {239, 253, 24, 219, true, 0xA00A, 0x9F6B, 0x42D3896Cu},
    {160, 25, 137, 49, false, 0x94FC, 0xDEBD, 0x42183C90u},   {146, 26, 58, 127, true, 0x20C8, 0x9452, 0x422FE000u},
    {0, 0, 0, 7, false, 0x0A8F, 0xE557, 0x3E3B999Au},         {6, 7, 4, 3, false, 0x2284, 0xB932, 0x4084BE67u},
    {3, 2, 0, 2, false, 0xDDD6, 0x852B, 0x00000000u},         {238, 179, 97, 112, false, 0xB398, 0xBEC1, 0x42C57780u},
    {7, 2, 2, 1, true, 0xC17D, 0x27B7, 0x3FD3B852u},          {136, 173, 18, 179, true, 0x470C, 0xAAF3, 0x42AB4F85u},
    {5, 150, 19, 102, false, 0x98DA, 0xF3BE, 0x4298F176u},    {46, 125, 199, 176, false, 0xB688, 0x5CE8, 0x42C4520Bu},
    {7, 0, 2, 1, false, 0x7765, 0x4F62, 0x403B43D7u},         {0, 3, 2, 3, false, 0x47C6, 0x5048, 0x00000000u},
    {252, 167, 59, 196, true, 0xFFB9, 0xB96B, 0x42D392CDu},   {5, 3, 7, 2, false, 0x1732, 0x4D8E, 0x4038C0A4u},
    {213, 51, 230, 208, false, 0x4DCB, 0x5CA2, 0x430757B6u},  {94, 76, 209, 176, true, 0xF1AC, 0xE9DD, 0x42E7F61Au},
    {217, 190, 181, 162, false, 0x2D71, 0x7F0D, 0x43051E36u}, {97, 224, 29, 84, true, 0x651A, 0xA175, 0x42C6CBDCu},
    {108, 4, 139, 25, false, 0x85DE, 0x21A1, 0x42929C10u},    {6, 7, 2, 2, true, 0x4B96, 0x428B, 0x405A15C3u},
    {156, 73, 21, 34, false, 0x3ABA, 0x6712, 0x42987380u},    {205, 204, 106, 159, false, 0x9197, 0x43D3, 0x42DA25D7u},
    {16, 9, 219, 124, true, 0xE2A9, 0xCC2D, 0x42ADF590u},     {172, 18, 63, 15, true, 0x01C2, 0xA632, 0x4240321Fu},
    {149, 193, 13, 154, true, 0x561A, 0x1404, 0x428F0B85u},   {52, 181, 80, 195, true, 0xEB21, 0x546A, 0x429C39A4u},
    {25, 121, 122, 103, true, 0x5A49, 0x6793, 0x4282F41Fu},   {137, 188, 36, 198, false, 0x2F6B, 0x9BF8, 0x42E36AFBu},
    {12, 50, 29, 176, true, 0x3CAD, 0x90F4, 0x41C83F0Bu},     {5, 4, 7, 2, false, 0x2AA5, 0x25CE, 0x40457B85u},
    {7, 6, 4, 1, false, 0x4780, 0x84D9, 0x405A9667u},         {40, 38, 9, 247, false, 0x4298, 0xA1BA, 0x42783C29u},
    {7, 2, 3, 0, true, 0xF22F, 0x0265, 0x40085852u},          {151, 196, 145, 225, false, 0x5F72, 0x2487, 0x42D66E71u},
    {199, 101, 34, 2, false, 0xF6F1, 0x5DB0, 0x419A7A15u},    {6, 3, 1, 6, false, 0x302E, 0xC63D, 0x4035E7AEu},
    {157, 150, 40, 21, true, 0xD995, 0xC620, 0x41F0F83Eu},    {31, 61, 165, 204, true, 0x527B, 0x5328, 0x42602D85u},
    {3, 5, 0, 2, true, 0x42BB, 0x5786, 0x3F91B99Au},          {224, 180, 234, 240, true, 0xF241, 0xDD8F, 0x431E0D4Du},
    {187, 181, 221, 50, true, 0x6B8D, 0x08A6, 0x4306AF8Au},   {7, 0, 7, 3, false, 0xD08E, 0x99BC, 0x4045A667u},
    {5, 7, 6, 0, true, 0xF995, 0x297F, 0x40604852u},          {108, 61, 160, 230, false, 0x6F32, 0x93CA, 0x42CEBF52u},
    {86, 222, 183, 226, false, 0x885C, 0x0B0D, 0x42BAC48Bu},  {229, 86, 206, 61, false, 0x5F7B, 0x578C, 0x42E56429u},
    {4, 3, 2, 5, false, 0xB4DD, 0xF26A, 0x40202148u},         {7, 7, 2, 7, false, 0x7CB9, 0xEA8E, 0x4096147Bu},
    {180, 40, 69, 114, false, 0xD30E, 0xE0B0, 0x429EC790u},   {3, 0, 1, 7, true, 0x89CA, 0x867C, 0x3E8CB333u},
    {26, 229, 252, 155, true, 0x0124, 0xB3DE, 0x42E23976u},   {23, 67, 225, 233, false, 0xF03F, 0x8E54, 0x431143AEu},
    {2, 7, 7, 3, true, 0x42E7, 0x490F, 0x4022FA3Eu},          {70, 51, 110, 190, true, 0x0807, 0x5DE6, 0x422C73A4u},
    {1, 4, 0, 1, false, 0x1940, 0xEF20, 0x400F6148u},         {5, 2, 3, 3, true, 0xADC8, 0x494A, 0x3FEF8667u},
    {147, 102, 147, 180, true, 0x4C59, 0xE59D, 0x42A30BA9u},  {53, 72, 187, 146, false, 0x00D8, 0x88BE, 0x4229175Cu},
    {14, 67, 86, 223, false, 0xB565, 0x233B, 0x4260257Bu},    {4, 3, 4, 0, false, 0x3E5C, 0x7F1A, 0x3FACDC29u},
    {158, 120, 140, 173, true, 0x3100, 0xD66F, 0x42A7238Bu},  {128, 24, 236, 131, false, 0x69B7, 0xE18E, 0x4257B00Bu},
    {134, 37, 11, 95, true, 0x414C, 0x3336, 0x425FA229u},     {15, 152, 211, 137, false, 0xBDA7, 0x4367, 0x42BC0CD7u},
    {189, 249, 243, 177, true, 0x2853, 0x8517, 0x43192B15u},  {212, 252, 199, 227, true, 0x977F, 0xFE26, 0x431ED045u},
    {19, 10, 2, 223, false, 0xBA4E, 0x3C30, 0x421CA229u},     {221, 76, 30, 123, false, 0xD4E5, 0x9A26, 0x429F280Au},
    {192, 203, 71, 66, true, 0xC3D4, 0x0B1C, 0x42866885u},    {197, 215, 238, 252, true, 0x5EB4, 0xD6AB, 0x43179D1Au},
    {220, 65, 238, 56, true, 0x3010, 0x3E0A, 0x42F90529u},    {229, 152, 41, 145, true, 0x6C17, 0x78F3, 0x42983733u},
    {140, 157, 63, 115, true, 0xE080, 0x4281, 0x425AD6B9u},   {3, 1, 3, 1, true, 0xA4AD, 0x4F0A, 0x00000000u},
    {34, 120, 138, 143, false, 0x1DC9, 0x46EA, 0x42211FE2u},  {90, 63, 153, 61, true, 0x053F, 0x5D57, 0x425A35ECu},
    {75, 37, 187, 34, false, 0xC15F, 0x6926, 0x42818E57u},    {0, 6, 6, 3, false, 0x4DFF, 0x71E4, 0x3F10B852u},
    {107, 243, 41, 31, true, 0x3838, 0x368A, 0x42A2799Au},    {7, 6, 7, 6, false, 0x3614, 0xD316, 0x408468A4u},
    {130, 168, 220, 191, false, 0x25B5, 0x6620, 0x42C6F162u}, {113, 146, 82, 71, false, 0x7BCF, 0xD6F3, 0x428C191Au},
    {4, 2, 6, 1, true, 0x524E, 0x84AC, 0x3FDD199Au},          {190, 215, 246, 130, false, 0x0878, 0xDAC9, 0x430BC8B3u},
    {105, 148, 105, 202, true, 0x044B, 0x7CD2, 0x42A89C15u},  {226, 169, 24, 174, true, 0x6962, 0x4B31, 0x42A97124u},
    {124, 186, 126, 79, false, 0xBFEA, 0xC84E, 0x42782EC3u},  {57, 121, 63, 13, true, 0x6974, 0xC2C7, 0x426E047Bu},
    {236, 93, 220, 226, false, 0x3EB6, 0x8B8A, 0x42FF5BE7u},  {220, 101, 174, 44, false, 0x311E, 0x0C01, 0x43096B05u},
    {129, 5, 77, 24, true, 0x5239, 0x6926, 0x4224C733u},      {192, 75, 238, 255, false, 0x4081, 0x4EAB, 0x4306E7D2u},
    {32, 87, 50, 201, false, 0xAE2B, 0x31D3, 0x424401A4u},    {63, 221, 68, 145, false, 0x17A1, 0x6010, 0x429AAA52u},
    {6, 5, 2, 5, false, 0x00BB, 0xC3B3, 0x40609E15u},         {41, 63, 224, 254, true, 0x189E, 0xEF38, 0x42537D5Du},
    {16, 146, 182, 102, true, 0xBE11, 0x0706, 0x42BF4BA4u},   {161, 25, 41, 72, true, 0xD324, 0x9931, 0x42096452u},
    {214, 246, 49, 255, true, 0x99E9, 0xB941, 0x43022517u},   {1, 4, 5, 7, false, 0xBCDE, 0x8FAA, 0x404D5AE2u},
    {7, 0, 0, 1, false, 0xBBB7, 0xE421, 0x3F804E15u},         {5, 1, 2, 3, true, 0xD2DB, 0x72C3, 0x3FB2E3D7u},
    {95, 6, 117, 103, false, 0x3691, 0xC2DB, 0x4200AE90u},    {2, 3, 2, 3, true, 0x3151, 0xF4D8, 0x00000000u},
    {37, 24, 18, 8, false, 0xC3EA, 0xE43E, 0x410DDF5Cu},      {5, 6, 3, 5, false, 0x5479, 0x65B8, 0x40593F5Du},
    {48, 62, 19, 245, true, 0x095F, 0x224E, 0x4202E40Au},     {1, 4, 5, 3, false, 0xAAB1, 0x6EEA, 0x3F490000u},
    {0, 5, 2, 1, true, 0xE8F6, 0x4F5E, 0x3EA0CCCDu},          {6, 4, 1, 3, true, 0xA59B, 0xE367, 0x40062AE1u},
    {7, 2, 3, 5, false, 0x4AE8, 0xFA58, 0x3FFFF0A4u},         {0, 0, 3, 6, true, 0x8CF8, 0x70FC, 0x00000000u},
    {128, 88, 201, 129, false, 0xE9E3, 0x57EC, 0x42E3C36Cu},  {6, 7, 3, 5, true, 0xDF4D, 0x514B, 0x4026D47Bu},
}};

uint32_t BitsOf(float value)
{
	uint32_t bits = 0;
	std::memcpy(&bits, &value, sizeof(bits));
	return bits;
}
} // namespace

// Every case, as the original gives it with its sea-level switch on (as the game leaves it): corners of 0 to 255, shore
// cells, both cuts and the diagonals' edges
TEST(LandAltitude, TheHeightInACellIsTheOriginalsToTheBit)
{
	for (const auto& c : k_Cases)
	{
		const land_heights::CellCorners corners {.u00 = c.a00, .u01 = c.a01, .u10 = c.a10, .u11 = c.a11, .split = c.split};
		EXPECT_EQ(BitsOf(land_heights::AltitudeInCell(c.fractionX, c.fractionZ, corners, true)), c.bits)
		    << c.a00 << " " << c.a01 << " " << c.a10 << " " << c.a11 << " split " << c.split << " at " << c.fractionX << ", "
		    << c.fractionZ;
	}
}

// Without the sea-level switch a shore corner keeps its own altitude
TEST(LandAltitude, WithoutTheSeaSwitchAShoreCornerKeepsItsAltitude)
{
	const land_heights::CellCorners shore {.u00 = 3, .u01 = 3, .u10 = 3, .u11 = 3};
	EXPECT_EQ(land_heights::AltitudeInCell(0, 0, shore, true), 0.0f);
	EXPECT_EQ(land_heights::AltitudeInCell(0, 0, shore, false), 3.0f * land_heights::k_HeightUnit);
	// the drawn mesh flattens such a corner whatever the first corner
	const land_heights::CellCorners high {.u00 = 10, .u01 = 3, .u10 = 10, .u11 = 10};
	EXPECT_EQ(land_heights::AltitudeInCell(0, 0xFFFF, high, false, true),
	          land_heights::AltitudeInCell(0, 0xFFFF, {.u00 = 10, .u10 = 10, .u11 = 10}, false));
}
