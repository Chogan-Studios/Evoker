/*
 * Copyright (c) 2026 Chogan Studios
 * See the LICENSE file in the project root for full license terms.
 *
 * SPDX-License-Identifier: Apache-2.0
 */

#include "SlotTable.h"

namespace Evoker::Internal
{
    SlotIndex SlotTable::AllocateSlot(AZ::u32 providerId)
    {
        SlotIndex index;
        
        if (!m_freeSlots.empty())
        {
            index = m_freeSlots.back();
            m_freeSlots.pop_back();
        }
        else
        {
            index = static_cast<SlotIndex>(m_transforms.size());
            if (index > SlotHandle::MaxIndex)
            {
                return InvalidIndex;
            }
            
            m_states.push_back(0);
            m_expiryTimes.push_back(0);
            m_transforms.push_back(AZ::Transform::CreateIdentity());
            m_presetAssetIds.push_back(AZ::Data::AssetId());
            m_boundEntities.push_back(AZ::EntityId());
            m_pointIds.push_back(0);
            m_presetTypes.push_back(0);
            m_providerIds.push_back(providerId);
            m_generations.push_back(0);
            m_activeListIndices.push_back(InvalidIndex);
        }

        // Reset everything so a recycled slot cannot leak its previous occupant's data
        m_states[index] = 0;
        m_expiryTimes[index] = 0;
        m_transforms[index] = AZ::Transform::CreateIdentity();
        m_presetAssetIds[index] = AZ::Data::AssetId();
        m_boundEntities[index] = AZ::EntityId();
        m_pointIds[index] = 0;
        m_presetTypes[index] = 0;
        m_providerIds[index] = providerId;

        m_activeListIndices[index] = static_cast<SlotIndex>(m_activeSlots.size());
        m_activeSlots.push_back(index);

        return index;
    }

    bool SlotTable::IsAllocated(SlotIndex slotIndex) const
    {
        return slotIndex < m_activeListIndices.size() && m_activeListIndices[slotIndex] != InvalidIndex;
    }

    bool SlotTable::ReleaseSlot(SlotIndex slotIndex)
    {
        // A pickup and an expiry can both target the same slot; only the first may win
        if (!IsAllocated(slotIndex))
        {
            return false;
        }

        SlotIndex listIndex = m_activeListIndices[slotIndex];
        SlotIndex lastActiveSlot = m_activeSlots.back();

        m_activeSlots[listIndex] = lastActiveSlot;
        m_activeListIndices[lastActiveSlot] = listIndex;
        m_activeSlots.pop_back();
        m_activeListIndices[slotIndex] = InvalidIndex;

        m_states[slotIndex] = 0;
        m_boundEntities[slotIndex] = AZ::EntityId();

        if (++m_generations[slotIndex] == SlotHandle::DeadGeneration)
        {
            ++m_deadSlotCount; // Out of generations: never reuse this slot
        }
        else
        {
            m_freeSlots.push_back(slotIndex);
        }
        return true;
    }

    SlotHandle SlotTable::GetHandle(SlotIndex slotIndex) const
    {
        return IsAllocated(slotIndex) ? SlotHandle(slotIndex, m_generations[slotIndex]) : SlotHandle();
    }

    bool SlotTable::IsAlive(SlotHandle handle) const
    {
        return handle.IsValid()
            && IsAllocated(handle.GetIndex())
            && m_generations[handle.GetIndex()] == handle.GetGeneration();
    }

    bool SlotTable::ReleaseSlot(SlotHandle handle)
    {
        return IsAlive(handle) && ReleaseSlot(handle.GetIndex());
    }

    void SlotTable::Clear()
    {
        while (!m_activeSlots.empty())
        {
            ReleaseSlot(m_activeSlots.back());
        }
    }
}