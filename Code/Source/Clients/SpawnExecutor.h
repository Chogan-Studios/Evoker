/*
 * Copyright (c) 2026 Chogan Studios
 * See the LICENSE file in the project root for full license terms.
 *
 * SPDX-License-Identifier: Apache-2.0
 */

#pragma once

#include <AzCore/std/containers/queue.h>
#include <AzCore/std/containers/unordered_map.h>
#include <AzCore/std/containers/vector.h>
#include <AzCore/std/smart_ptr/unique_ptr.h>
#include "SlotTable.h"
#include "SpawnBackend.h"

namespace Evoker::Internal
{
    // Turns queued slots into entities, a limited number per tick
    class SpawnExecutor
    {
    public:
        // Called once per queued slot that is still alive when its spawn succeeds or fails.
        // It must not release slots or queue spawns.
        using FinishedCallback = AZStd::function<void(SlotHandle)>;

        // A count, not a time budget: the engine creates the entities later, so time measured
        // here would not include them. A prefab with many entities still counts as one.
        static constexpr size_t MaxSpawnsPerTick = 32;

        SpawnExecutor(
            SlotTable& slotTable,
            AZStd::unique_ptr<ISpawnBackend> backend,
            FinishedCallback onFinished,
            EntityLostCallback onEntityLost);

        // Returns false if the slot is not alive or was already queued
        bool QueueSpawn(SlotHandle handle);

        // Removes the slot's entities or cancels its spawn. Call before releasing the slot.
        void Despawn(SlotHandle handle);

        void ProcessQueue();

        // Drops everything queued and despawns everything spawned
        void Clear();

    private:
        void OnSpawnComplete(SlotHandle handle, AZ::EntityId entityId);
        void Fail(SlotHandle handle);

        SlotTable& m_slotTable;
        AZStd::unique_ptr<ISpawnBackend> m_backend;
        FinishedCallback m_onFinished;

        AZStd::unordered_map<AZ::Data::AssetId, AZStd::vector<SlotHandle>> m_waitingForAsset;
        AZStd::queue<SlotHandle> m_ready;
    };
}
