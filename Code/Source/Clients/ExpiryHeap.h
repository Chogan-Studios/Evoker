/*
 * Copyright (c) 2026 Chogan Studios
 * See the LICENSE file in the project root for full license terms.
 *
 * SPDX-License-Identifier: Apache-2.0
 */

#pragma once

#include <AzCore/std/containers/vector.h>
#include <AzCore/std/containers/queue.h>
#include <AzCore/std/limits.h>
#include "SlotTable.h"

namespace Evoker::Internal
{
    struct ExpiryEntry
    {
        AZ::u64 expiryTime = 0; // Changed to AZ::u64
        SlotIndex slotIndex = 0;
        AZ::u32 generation = 0;

        bool operator>(const ExpiryEntry& other) const
        {
            return expiryTime > other.expiryTime;
        }
    };

    class ExpiryHeap
    {
    public:
        void Push(AZ::u64 expiryTime, SlotIndex slotIndex, AZ::u32 generation);
        // Adds at most maxCount expired slots to outDespawnQueue, oldest first. The rest stay for a later call.
        void PopExpired(
            AZ::u64 currentTime,
            const SlotTable& slotTable,
            AZStd::vector<SlotIndex>& outDespawnQueue,
            size_t maxCount = AZStd::numeric_limits<size_t>::max());
        void Clear();

    private:
        AZStd::priority_queue<ExpiryEntry, AZStd::vector<ExpiryEntry>, AZStd::greater<ExpiryEntry>> m_heap;
    };
}