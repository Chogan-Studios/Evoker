/*
 * Copyright (c) 2026 Chogan Studios. All rights reserved.
 * Licensed under the Creative Commons Attribution-ShareAlike 4.0 International (CC BY-SA 4.0).
 * See LICENSE file in the project root for full license information.
 */

#pragma once

#include <AzCore/std/containers/queue.h>
#include <AzCore/std/containers/vector.h>
#include <AzFramework/Spawnable/SpawnableEntitiesInterface.h>
#include "SlotTable.h"

namespace Evoker::Internal
{
    class SpawnExecutor
    {
    public:
        SpawnExecutor(SlotTable& slotTable);
        ~SpawnExecutor() = default;

        // Add a slot to the queue to be spawned
        void QueueSpawn(AZ::u32 slotIndex);

        // Process the queue. Called from the SystemComponent's OnTick.
        void ProcessQueue();

        // Clear the queue and cancel pending tickets (used on level unload)
        void Clear();

    private:
        SlotTable& m_slotTable;
        
        // Queue of slot indices waiting to be spawned
        AZStd::queue<AZ::u32> m_spawnQueue;

        // Keep tickets alive until the spawn completes
        AZStd::vector<AzFramework::EntitySpawnTicket> m_activeTickets;

        // Internal handler for the async spawn callback
        void OnSpawnComplete(
            AZ::u32 slotIndex, 
            AZ::u32 generation, 
            AzFramework::SpawnableConstEntityContainerView result,
            AzFramework::EntitySpawnTicket ticket);
    };
}