/*
 * Copyright (c) 2026 Chogan Studios
 * See the LICENSE file in the project root for full license terms.
 *
 * SPDX-License-Identifier: Apache-2.0
 */

#include "SpawnService.h"

#include <AzCore/Debug/Trace.h>
#include <AzCore/std/algorithm.h>

namespace Evoker
{
    using Internal::SlotState;

    namespace
    {
        // 0 means no timer, so any positive lifetime lasts at least 1 microsecond.
        // The upper limit, about 31,000 years, keeps the conversion and later additions in range.
        AZ::u64 LifetimeToUs(float seconds)
        {
            return seconds > 0.0f
                ? static_cast<AZ::u64>(AZStd::clamp(static_cast<double>(seconds) * 1000000.0, 1.0, 1.0e18))
                : 0;
        }
    }

    SpawnService::SpawnService(AZStd::unique_ptr<Internal::ISpawnBackend> backend)
        : m_spawnExecutor(
              m_slotTable,
              AZStd::move(backend),
              [this](SlotHandle handle) { StartTimer(handle); },
              [this](SlotHandle handle) { m_slotTable.ReleaseSlot(handle); })
    {
    }

    SpawnService::~SpawnService()
    {
        Clear();
    }

    SlotHandle SpawnService::Spawn(const SpawnRequest& request)
    {
        if (!request.m_spawnable.IsValid())
        {
            AZ_Warning("Evoker", false, "Spawn was called without a valid spawnable asset ID.");
            return {};
        }

        const SlotIndex index = m_slotTable.AllocateSlot(request.m_providerId);
        if (index == Internal::SlotTable::InvalidIndex)
        {
            AZ_Warning("Evoker", false, "Cannot spawn: the slot table is full.");
            return {};
        }

        m_slotTable.m_presetAssetIds[index] = request.m_spawnable;
        m_slotTable.m_transforms[index] = request.m_transform;
        m_slotTable.m_presetTypes[index] = request.m_presetType;
        // Holds the duration until StartTimer turns it into an absolute time
        m_slotTable.m_expiryTimes[index] = LifetimeToUs(request.m_lifetime);

        const SlotHandle handle = m_slotTable.GetHandle(index);
        m_spawnExecutor.QueueSpawn(handle);
        return handle;
    }

    bool SpawnService::Despawn(SlotHandle handle)
    {
        if (!m_slotTable.IsAlive(handle))
        {
            return false;
        }

        m_spawnExecutor.Despawn(handle);
        return m_slotTable.ReleaseSlot(handle);
    }

    SpawnStatus SpawnService::GetStatus(SlotHandle handle) const
    {
        if (!m_slotTable.IsAlive(handle))
        {
            return SpawnStatus::Dead;
        }

        const AZ::u32 state = m_slotTable.m_states[handle.GetIndex()];
        if (state & SlotState::AssetError)
        {
            return SpawnStatus::Failed;
        }
        return (state & SlotState::Active) ? SpawnStatus::Spawned : SpawnStatus::Pending;
    }

    AZ::EntityId SpawnService::GetEntity(SlotHandle handle) const
    {
        return m_slotTable.IsAlive(handle) ? m_slotTable.m_boundEntities[handle.GetIndex()] : AZ::EntityId();
    }

    void SpawnService::Tick(AZ::u64 deltaTimeUs)
    {
        m_nowUs += deltaTimeUs;

        m_spawnExecutor.ProcessQueue();

        m_expired.clear();
        m_expiryHeap.PopExpired(m_nowUs, m_slotTable, m_expired, MaxExpiriesPerTick);
        for (SlotIndex index : m_expired)
        {
            Despawn(m_slotTable.GetHandle(index));
        }
    }

    void SpawnService::StartTimer(SlotHandle handle)
    {
        // Runs when the object appears, so time spent queued or loading does not shorten its life.
        // Failed objects get a timer too, otherwise they would hold their slot forever.
        const SlotIndex index = handle.GetIndex();
        const AZ::u64 lifetimeUs = m_slotTable.m_expiryTimes[index];
        if (lifetimeUs > 0)
        {
            m_slotTable.m_expiryTimes[index] = m_nowUs + lifetimeUs;
            m_slotTable.m_states[index] |= SlotState::Timed;
            m_expiryHeap.Push(m_slotTable.m_expiryTimes[index], index, handle.GetGeneration());
        }
    }

    void SpawnService::Clear()
    {
        m_spawnExecutor.Clear();
        m_expiryHeap.Clear();
        m_slotTable.Clear();
    }
}
