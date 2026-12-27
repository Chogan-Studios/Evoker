/*
 * Copyright (c) 2026 Chogan Studios
 * See the LICENSE file in the project root for full license terms.
 *
 * SPDX-License-Identifier: Apache-2.0
 */

#pragma once

#include <AzCore/Math/Transform.h>
#include <AzCore/std/containers/vector.h>
#include <AzCore/Asset/AssetCommon.h>
#include <AzCore/Component/EntityId.h>
#include <Evoker/SlotHandle.h>

namespace Evoker::Internal
{
    enum SlotState : AZ::u32
    {
        None      = 0,
        Active    = 1 << 0,
        Timed     = 1 << 1,
        PickedUp  = 1 << 2,
        AssetError = 1 << 3,
        SpawnQueued = 1 << 4
    };

    class SlotTable
    {
    public:
        // Hot Data
        AZStd::vector<AZ::u32>    m_states;
        AZStd::vector<AZ::u64>    m_expiryTimes; // Microseconds: absolute once Timed is set, the lifetime before that
        AZStd::vector<SlotIndex>  m_activeSlots;
        AZStd::vector<SlotIndex>  m_activeListIndices;

        // Warm Data
        AZStd::vector<AZ::Transform>     m_transforms;
        AZStd::vector<AZ::Data::AssetId> m_presetAssetIds;
        AZStd::vector<AZ::EntityId>      m_boundEntities;
        AZStd::vector<AZ::u64>           m_pointIds;
        AZStd::vector<AZ::u16>           m_presetTypes;
        AZStd::vector<AZ::u32>           m_providerIds;

        // Cold Data
        AZStd::vector<SlotHandle::GenerationType> m_generations; // DeadGeneration = never reused
        AZStd::vector<SlotIndex> m_freeSlots;
        SlotIndex m_deadSlotCount = 0;

        // Marks a slot that is not in m_activeSlots
        static constexpr SlotIndex InvalidIndex = static_cast<SlotIndex>(~SlotIndex{ 0 });

        // Returns a slot with every field except its generation reset to defaults,
        // or InvalidIndex if the table already holds the most slots a handle can address
        SlotIndex AllocateSlot(AZ::u32 providerId);

        // Returns false, changing nothing, if the slot is out of range or not allocated.
        // A slot that reaches SlotHandle::DeadGeneration is dead and does not return to the free list.
        bool ReleaseSlot(SlotIndex slotIndex);

        [[nodiscard]] bool IsAllocated(SlotIndex slotIndex) const;

        // Handle for the slot's current occupant, or an invalid handle if the slot is not allocated
        [[nodiscard]] SlotHandle GetHandle(SlotIndex slotIndex) const;

        // True only while the occupant the handle was made for still owns the slot
        [[nodiscard]] bool IsAlive(SlotHandle handle) const;

        // Releases the slot only if the handle is still alive
        bool ReleaseSlot(SlotHandle handle);

        // Releases every slot. Generations are kept so that references taken
        // before the clear stay stale instead of matching a new occupant.
        void Clear();
    };
}