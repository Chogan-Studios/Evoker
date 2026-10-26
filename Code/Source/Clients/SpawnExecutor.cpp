/*
 * Copyright (c) 2026 Chogan Studios. All rights reserved.
 * Licensed under the Creative Commons Attribution-ShareAlike 4.0 International (CC BY-SA 4.0).
 * See LICENSE file in the project root for full license information.
 */

#include "SpawnExecutor.h"
#include <AzCore/Console/ILogger.h>
#include <AzCore/std/time.h>
#include <AzCore/Asset/AssetManager.h>
#include <AzFramework/Spawnable/Spawnable.h>

namespace Evoker::Internal
{
    // Maximum time in microseconds we can spend spawning per tick
    static constexpr AZ::u64 MaxSpawnBudgetUs = 500;

    SpawnExecutor::SpawnExecutor(SlotTable& slotTable)
        : m_slotTable(slotTable)
    {
    }

    void SpawnExecutor::QueueSpawn(AZ::u32 slotIndex)
    {
        m_spawnQueue.push(slotIndex);
    }

    void SpawnExecutor::ProcessQueue()
    {
        if (m_spawnQueue.empty()) return;

        const AZ::u64 startTimeUs = AZStd::GetTimeNowMicroSecond();
        AZ::u64 elapsedUs = 0;

        auto spawnInterface = AzFramework::SpawnableEntitiesInterface::Get();

        while (!m_spawnQueue.empty() && elapsedUs < MaxSpawnBudgetUs)
        {
            AZ::u32 slotIndex = m_spawnQueue.front();
            m_spawnQueue.pop();

            AZ::u32 generation = m_slotTable.m_generations[slotIndex];
            AZ::Data::AssetId assetId = m_slotTable.m_presetAssetIds[slotIndex];

            if (!assetId.IsValid())
            {
                m_slotTable.m_states[slotIndex] |= SlotState::AssetError;
                continue;
            }

            auto spawnableAsset = AZ::Data::AssetManager::Instance().GetAsset<AzFramework::Spawnable>(
                assetId, AZ::Data::AssetLoadBehavior::QueueLoad);
                
            if (!spawnableAsset)
            {
                m_slotTable.m_states[slotIndex] |= SlotState::AssetError;
                continue;
            }

            // Create the ticket
            AzFramework::EntitySpawnTicket ticket(spawnableAsset);
            m_activeTickets.push_back(ticket);

            AzFramework::SpawnAllEntitiesOptionalArgs optionalArgs;
            optionalArgs.m_priority = AzFramework::SpawnablePriority_Default;
            
            // Fixed: Callback requires both the TicketId and the ContainerView
            optionalArgs.m_completionCallback = 
                [this, slotIndex, generation, ticket]([[maybe_unused]] AzFramework::EntitySpawnTicket::Id ticketId, AzFramework::SpawnableConstEntityContainerView result)
                {
                    OnSpawnComplete(slotIndex, generation, result, ticket);
                };

            spawnInterface->SpawnAllEntities(ticket, optionalArgs);

            elapsedUs = AZStd::GetTimeNowMicroSecond() - startTimeUs;
        }
    }

    void SpawnExecutor::OnSpawnComplete(
        AZ::u32 slotIndex, 
        AZ::u32 generation, 
        AzFramework::SpawnableConstEntityContainerView result,
        AzFramework::EntitySpawnTicket ticket)
    {
        // 1. ABA Check: Was the slot recycled while we were waiting for the async spawn?
        if (m_slotTable.m_generations[slotIndex] != generation)
        {
            // Slot was recycled. We must immediately destroy the entities we just spawned.
            if (!result.empty())
            {
                AzFramework::DespawnAllEntitiesOptionalArgs despawnArgs;
                AzFramework::SpawnableEntitiesInterface::Get()->DespawnAllEntities(ticket, despawnArgs);
            }
            return;
        }

        // 2. Error Check: Did the spawn fail (e.g., missing asset)?
        if (result.empty())
        {
            m_slotTable.m_states[slotIndex] |= SlotState::AssetError;
            return;
        }

        // 3. Success: Bind the primary entity to the slot
        AZ::EntityId rootEntityId = result[0]->GetId();
        m_slotTable.m_boundEntities[slotIndex] = rootEntityId;
        m_slotTable.m_states[slotIndex] |= SlotState::Active;
    }

    void SpawnExecutor::Clear()
    {
        // Empty the pending queue
        AZStd::queue<AZ::u32> empty;
        AZStd::swap(m_spawnQueue, empty);

        // Clear tickets (cancels pending async tasks)
        m_activeTickets.clear();
    }
}