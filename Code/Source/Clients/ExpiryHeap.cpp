/*
 * Copyright (c) 2026 Chogan Studios
 * See the LICENSE file in the project root for full license terms.
 *
 * SPDX-License-Identifier: Apache-2.0
 */

#include "ExpiryHeap.h"

namespace Evoker::Internal
{
    void ExpiryHeap::Push(AZ::u64 expiryTime, SlotIndex slotIndex, AZ::u32 generation)
    {
        m_heap.push({ expiryTime, slotIndex, generation });
    }

    void ExpiryHeap::PopExpired(
        AZ::u64 currentTime, const SlotTable& slotTable, AZStd::vector<SlotIndex>& outDespawnQueue, size_t maxCount)
    {
        size_t count = 0;
        while (count < maxCount && !m_heap.empty() && m_heap.top().expiryTime <= currentTime)
        {
            ExpiryEntry entry = m_heap.top();
            m_heap.pop();

            if (entry.generation != slotTable.m_generations[entry.slotIndex]) continue;
            if (!(slotTable.m_states[entry.slotIndex] & SlotState::Timed)) continue;
            if (entry.expiryTime != slotTable.m_expiryTimes[entry.slotIndex]) continue;

            outDespawnQueue.push_back(entry.slotIndex);
            ++count;
        }
    }

    void ExpiryHeap::Clear()
    {
        m_heap = AZStd::priority_queue<ExpiryEntry, AZStd::vector<ExpiryEntry>, AZStd::greater<ExpiryEntry>>();
    }
}