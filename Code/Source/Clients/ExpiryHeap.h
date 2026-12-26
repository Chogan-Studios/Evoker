/*
 * Copyright (c) 2026 Chogan Studios
 * See the LICENSE file in the project root for full license terms.
 *
 * SPDX-License-Identifier: Apache-2.0
 */

#pragma once

#include <AzCore/std/containers/vector.h>
#include <AzCore/std/containers/queue.h>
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
        void PopExpired(AZ::u64 currentTime, const SlotTable& slotTable, AZStd::vector<SlotIndex>& outDespawnQueue);
        void Clear();

    private:
        AZStd::priority_queue<ExpiryEntry, AZStd::vector<ExpiryEntry>, AZStd::greater<ExpiryEntry>> m_heap;
    };
}