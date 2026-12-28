/******************************************************************************
 * Copyright (c) 2018-2026 openblack developers
 *
 * For a complete list of all authors, please refer to contributors.md
 * Interested in contributing? Visit https://github.com/openblack/openblack
 *
 * openblack is licensed under the GNU General Public License version 3.
 *******************************************************************************/

#include "ModModelOptimise.h"

#include <cmath>
#include <cstring>

#include <algorithm>
#include <array>
#include <deque>
#include <limits>
#include <map>
#include <optional>

namespace openblack::mod_model
{
namespace
{
/// A vertex's fields as bytes, for the weld's equality bit for bit
struct VertexKey
{
	std::array<uint32_t, 8> fields {};
	uint16_t joint {k_ModSdkNoJoint};
	uint16_t secondJoint {k_ModSdkNoJoint};
	uint32_t share {0};

	auto operator<=>(const VertexKey&) const = default;
};

uint32_t BitsOf(float value)
{
	uint32_t bits = 0;
	std::memcpy(&bits, &value, sizeof(bits));
	return bits;
}

constexpr size_t k_CacheSize = 32;

/// A vertex's score: its place in the cache (the three newest the same, then falling off) and a bonus for few
/// triangles left, so that a vertex is finished before it falls out
float ScoreOf(int cachePlace, size_t trianglesLeft)
{
	if (trianglesLeft == 0)
	{
		return -1.0f;
	}
	float score = 0.0f;
	if (cachePlace >= 0)
	{
		constexpr int k_LastTriangle = 3;
		constexpr float k_LastTriangleScore = 0.75f;
		constexpr float k_DecayPower = 1.5f;
		if (cachePlace < k_LastTriangle)
		{
			score = k_LastTriangleScore;
		}
		else
		{
			const float scaler = 1.0f / static_cast<float>(k_CacheSize - k_LastTriangle);
			score = std::pow(1.0f - (static_cast<float>(cachePlace - k_LastTriangle) * scaler), k_DecayPower);
		}
	}
	constexpr float k_ValenceScale = 2.0f;
	constexpr float k_ValencePower = 0.5f;
	score += k_ValenceScale * std::pow(static_cast<float>(trianglesLeft), -k_ValencePower);
	return score;
}
} // namespace

OptimisedPrimitive Optimise(const ModSdkPrimitive& primitive)
{
	// the weld: each vertex's first equal
	std::map<VertexKey, uint16_t> firstOf;
	std::vector<uint16_t> welded(primitive.vertexCount, 0);
	for (uint32_t v = 0; v < primitive.vertexCount; ++v)
	{
		const auto& vertex = primitive.vertices[v];
		VertexKey key {.fields = {BitsOf(vertex.position[0]), BitsOf(vertex.position[1]), BitsOf(vertex.position[2]),
		                          BitsOf(vertex.texCoord[0]), BitsOf(vertex.texCoord[1]), BitsOf(vertex.normal[0]),
		                          BitsOf(vertex.normal[1]), BitsOf(vertex.normal[2])}};
		if (primitive.joints != nullptr)
		{
			key.joint = primitive.joints[v];
		}
		if (primitive.secondJoints != nullptr && primitive.secondShares != nullptr)
		{
			key.secondJoint = primitive.secondJoints[v];
			key.share = BitsOf(primitive.secondShares[v]);
		}
		welded[v] = firstOf.try_emplace(key, static_cast<uint16_t>(v)).first->second;
	}
	const size_t triangleCount = primitive.indexCount / 3;
	std::vector<std::array<uint16_t, 3>> triangles(triangleCount);
	for (size_t t = 0; t < triangleCount; ++t)
	{
		for (size_t c = 0; c < 3; ++c)
		{
			const auto index = primitive.indices[(t * 3) + c];
			triangles[t].at(c) = index < primitive.vertexCount ? welded[index] : index;
		}
	}
	// the cache's order: each vertex's triangles left and score, the best triangle next among the cache's vertices'
	std::vector<std::vector<size_t>> trianglesOf(primitive.vertexCount);
	for (size_t t = 0; t < triangleCount; ++t)
	{
		for (const auto corner : triangles[t])
		{
			if (corner < primitive.vertexCount)
			{
				trianglesOf[corner].push_back(t);
			}
		}
	}
	std::vector<size_t> left(primitive.vertexCount, 0);
	for (uint32_t v = 0; v < primitive.vertexCount; ++v)
	{
		left[v] = trianglesOf[v].size();
	}
	std::vector<int> cachePlace(primitive.vertexCount, -1);
	std::vector<float> vertexScore(primitive.vertexCount, 0.0f);
	for (uint32_t v = 0; v < primitive.vertexCount; ++v)
	{
		vertexScore[v] = ScoreOf(-1, left[v]);
	}
	const auto triangleScore = [&](size_t t) {
		float score = 0.0f;
		for (const auto corner : triangles[t])
		{
			score += corner < primitive.vertexCount ? vertexScore[corner] : 0.0f;
		}
		return score;
	};
	std::vector<bool> done(triangleCount, false);
	std::vector<uint16_t> cache;
	std::vector<size_t> order;
	order.reserve(triangleCount);
	size_t scan = 0;
	while (order.size() < triangleCount)
	{
		// the best triangle of the cache's vertices, the lowest numbered of equals; with none, the first not done
		std::optional<size_t> best;
		float bestScore = std::numeric_limits<float>::lowest();
		for (const auto vertex : cache)
		{
			// a vertex's triangles left (the done ones taken out as they are made), each scored once
			for (const auto t : trianglesOf[vertex])
			{
				const float score = triangleScore(t);
				if (score > bestScore || (score == bestScore && t < *best))
				{
					bestScore = score;
					best = t;
				}
			}
		}
		if (!best.has_value())
		{
			while (done[scan])
			{
				++scan;
			}
			best = scan;
		}
		done[*best] = true;
		order.push_back(*best);
		for (const auto corner : triangles[*best])
		{
			if (corner < primitive.vertexCount)
			{
				auto& live = trianglesOf[corner];
				if (const auto at = std::ranges::find(live, *best); at != live.end())
				{
					*at = live.back();
					live.pop_back();
				}
			}
		}
		// its vertices to the cache's front, the rest pushed back, the oldest falling out
		std::vector<uint16_t> next;
		for (const auto corner : triangles[*best])
		{
			if (corner < primitive.vertexCount)
			{
				--left[corner];
				if (std::ranges::find(next, corner) == next.end())
				{
					next.push_back(corner);
				}
			}
		}
		for (const auto vertex : cache)
		{
			if (std::ranges::find(next, vertex) == next.end())
			{
				next.push_back(vertex);
			}
		}
		for (const auto vertex : cache)
		{
			cachePlace[vertex] = -1;
		}
		if (next.size() > k_CacheSize)
		{
			for (size_t i = k_CacheSize; i < next.size(); ++i)
			{
				vertexScore[next[i]] = ScoreOf(-1, left[next[i]]);
			}
			next.resize(k_CacheSize);
		}
		cache = std::move(next);
		for (size_t i = 0; i < cache.size(); ++i)
		{
			cachePlace[cache[i]] = static_cast<int>(i);
			vertexScore[cache[i]] = ScoreOf(static_cast<int>(i), left[cache[i]]);
		}
	}
	// the vertices in the order the triangles first use them
	OptimisedPrimitive out;
	std::vector<std::optional<uint16_t>> numberOf(primitive.vertexCount);
	for (const auto t : order)
	{
		for (const auto corner : triangles[t])
		{
			if (corner >= primitive.vertexCount)
			{
				out.indices.push_back(corner);
				continue;
			}
			if (!numberOf[corner].has_value())
			{
				numberOf[corner] = static_cast<uint16_t>(out.vertices.size());
				out.vertices.push_back(primitive.vertices[corner]);
				if (primitive.joints != nullptr)
				{
					out.joints.push_back(primitive.joints[corner]);
				}
				if (primitive.secondJoints != nullptr && primitive.secondShares != nullptr)
				{
					out.secondJoints.push_back(primitive.secondJoints[corner]);
					out.secondShares.push_back(primitive.secondShares[corner]);
				}
			}
			out.indices.push_back(*numberOf[corner]);
		}
	}
	return out;
}

void Optimise(const ModSdkModel& model, OptimisedModel& kept)
{
	kept.optimised.clear();
	kept.primitives.clear();
	kept.submeshes.clear();
	size_t count = 0;
	for (uint32_t s = 0; s < model.submeshCount; ++s)
	{
		count += model.submeshes[s].primitiveCount;
	}
	kept.optimised.reserve(count);
	kept.primitives.reserve(count);
	for (uint32_t s = 0; s < model.submeshCount; ++s)
	{
		const auto& submesh = model.submeshes[s];
		const auto first = kept.primitives.size();
		for (uint32_t p = 0; p < submesh.primitiveCount; ++p)
		{
			const auto& primitive = submesh.primitives[p];
			auto& made = kept.optimised.emplace_back(Optimise(primitive));
			auto copy = primitive;
			copy.vertices = made.vertices.data();
			copy.vertexCount = static_cast<uint32_t>(made.vertices.size());
			copy.indices = made.indices.data();
			copy.indexCount = static_cast<uint32_t>(made.indices.size());
			copy.joints = primitive.joints != nullptr ? made.joints.data() : nullptr;
			const bool shares = primitive.secondJoints != nullptr && primitive.secondShares != nullptr;
			copy.secondJoints = shares ? made.secondJoints.data() : nullptr;
			copy.secondShares = shares ? made.secondShares.data() : nullptr;
			kept.primitives.push_back(copy);
		}
		auto made = submesh;
		made.primitives = kept.primitives.data() + first;
		kept.submeshes.push_back(made);
	}
	kept.model = model;
	kept.model.submeshes = kept.submeshes.data();
}

size_t CacheMisses(std::span<const uint16_t> indices, size_t cacheSize)
{
	std::deque<uint16_t> cache;
	size_t misses = 0;
	for (const auto index : indices)
	{
		if (std::ranges::find(cache, index) == cache.end())
		{
			++misses;
			cache.push_back(index);
			if (cache.size() > cacheSize)
			{
				cache.pop_front();
			}
		}
	}
	return misses;
}

} // namespace openblack::mod_model
