/*
 * Copyright (c) 2026 Chogan Studios
 * See the LICENSE file in the project root for full license terms.
 *
 * SPDX-License-Identifier: Apache-2.0
 */

#include "SpawnExecutor.h"

#include <AzCore/Debug/Trace.h>

namespace Evoker::Internal
{
    SpawnExecutor::SpawnExecutor(
        SlotTable& slotTable,
        AZStd::unique_ptr<ISpawnBackend> backend,
        FinishedCallback onFinished,
        EntityLostCallback onEntityLost)
        : m_slotTable(slotTable)
        , m_backend(AZStd::move(backend))
        , m_onFinished(AZStd::move(onFinished))
    {
        m_backend->SetEntityLostCallback(AZStd::move(onEntityLost));
    }

    bool SpawnExecutor::QueueSpawn(SlotHandle handle)
    {
        if (!m_slotTable.IsAlive(handle))
        {
            return false;
        }

        AZ::u32& state = m_slotTable.m_states[handle.GetIndex()];
        if (state & (SlotState::SpawnQueued | SlotState::Active | SlotState::AssetError))
        {
            return false;
        }

        state |= SlotState::SpawnQueued;
        m_waitingForAsset[m_slotTable.m_presetAssetIds[handle.GetIndex()]].push_back(handle);
        return true;
    }

    void SpawnExecutor::Despawn(SlotHandle handle)
    {
        // Queued entries are skipped later, because their handle will no longer be alive
        m_backend->Despawn(handle);
    }

    void SpawnExecutor::ProcessQueue()
    {
        for (auto it = m_waitingForAsset.begin(); it != m_waitingForAsset.end();)
        {
            const SpawnAssetState assetState = m_backend->RequestAsset(it->first);
            if (assetState == SpawnAssetState::Loading)
            {
                ++it;
                continue;
            }

            AZ_Warning(
                "Evoker", assetState != SpawnAssetState::Failed, "Could not load spawnable %s for %zu object(s).",
                it->first.ToString<AZStd::string>().c_str(), it->second.size());

            for (SlotHandle handle : it->second)
            {
                if (assetState == SpawnAssetState::Ready)
                {
                    m_ready.push(handle);
                }
                else
                {
                    Fail(handle);
                }
            }
            it = m_waitingForAsset.erase(it);
        }

        for (size_t spawned = 0; spawned < MaxSpawnsPerTick && !m_ready.empty();)
        {
            const SlotHandle handle = m_ready.front();
            m_ready.pop();

            // Released while waiting. Its slot may already belong to another object.
            if (!m_slotTable.IsAlive(handle))
            {
                continue;
            }

            const SlotIndex index = handle.GetIndex();
            m_backend->Spawn(
                handle, m_slotTable.m_presetAssetIds[index], m_slotTable.m_transforms[index],
                [this, handle](AZ::EntityId entityId)
                {
                    OnSpawnComplete(handle, entityId);
                });
            ++spawned;
        }
    }

    void SpawnExecutor::OnSpawnComplete(SlotHandle handle, AZ::EntityId entityId)
    {
        // Released while the spawn was in flight. Despawn has already dropped the entities.
        if (!m_slotTable.IsAlive(handle))
        {
            return;
        }

        if (!entityId.IsValid())
        {
            Fail(handle);
            return;
        }

        AZ::u32& state = m_slotTable.m_states[handle.GetIndex()];
        state &= ~SlotState::SpawnQueued;
        state |= SlotState::Active;
        m_slotTable.m_boundEntities[handle.GetIndex()] = entityId;
        m_onFinished(handle);
    }

    void SpawnExecutor::Fail(SlotHandle handle)
    {
        if (m_slotTable.IsAlive(handle))
        {
            AZ::u32& state = m_slotTable.m_states[handle.GetIndex()];
            state &= ~SlotState::SpawnQueued;
            state |= SlotState::AssetError;
            m_onFinished(handle);
        }
    }

    void SpawnExecutor::Clear()
    {
        m_waitingForAsset.clear();
        m_ready = AZStd::queue<SlotHandle>();
        m_backend->DespawnAll();
    }
}
