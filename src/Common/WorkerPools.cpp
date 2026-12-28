/*******************************************************************************
 * Copyright (c) 2018-2026 openblack developers
 *
 * For a complete list of all authors, please refer to contributors.md
 * Interested in contributing? Visit https://github.com/openblack/openblack
 *
 * openblack is licensed under the GNU General Public License version 3.
 *******************************************************************************/

#include "WorkerPools.h"

#include <algorithm>

#include "Locator.h"

using namespace openblack;

WorkerPools::WorkerPools(std::optional<size_t> sharedThreads)
    : _shared(sharedThreads ? std::make_shared<WorkerThreads>(*sharedThreads) : nullptr)
{
}

std::optional<size_t> WorkerPools::SharedThreadCount()
{
	// openblack: every pool shares one set of threads on every platform, so the systems' pools together never run more
	// threads than the rule's (docs/wiki/open-work/conflicts.md)
	return WorkerPool::DefaultThreadCount();
}

std::unique_ptr<WorkerPool> WorkerPools::Make() const
{
	if (_shared)
	{
		return std::make_unique<WorkerPool>(_shared);
	}
	return std::make_unique<WorkerPool>(WorkerPool::DefaultThreadCount());
}

std::unique_ptr<WorkerPool> openblack::MakeWorkerPool()
{
	if (Locator::workerPools::has_value())
	{
		return Locator::workerPools::value().Make();
	}
	// openblack: with no service (a test's own locator), the calling thread does all the jobs
	// (docs/wiki/open-work/conflicts.md)
	return std::make_unique<WorkerPool>(0);
}
