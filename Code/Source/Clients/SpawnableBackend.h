/*
 * Copyright (c) 2026 Chogan Studios
 * See the LICENSE file in the project root for full license terms.
 *
 * SPDX-License-Identifier: Apache-2.0
 */

#pragma once

#include <AzCore/Component/EntityBus.h>
#include <AzCore/std/containers/unordered_map.h>
#include <AzCore/std/smart_ptr/shared_ptr.h>
#include <AzFramework/Spawnable/SpawnableEntitiesInterface.h>
#include "SpawnBackend.h"

namespace Evoker::Internal
{
    // Spawns prefabs through O3DE's SpawnableEntitiesInterface
    class SpawnableBackend final
        : public ISpawnBackend
        , private AZ::EntityBus::MultiHandler
    {
    public:
        SpawnableBackend();
        ~SpawnableBackend() override;

        void SetEntityLostCallback(EntityLostCallback callback) override;
        SpawnAssetState RequestAsset(const AZ::Data::AssetId& assetId) override;
        void Spawn(
            SlotHandle handle, const AZ::Data::AssetId& assetId, const AZ::Transform& transform, SpawnCallback callback) override;
        void Despawn(SlotHandle handle) override;
        void DespawnAll() override;

    private:
        struct Sentinel {};

        struct SpawnedObject
        {
            // The engine despawns a ticket's entities when its last copy is destroyed.
            // This must be the only copy, so never capture a ticket in a callback.
            AzFramework::EntitySpawnTicket m_ticket;
            AZ::EntityId m_rootEntity; // Invalid until the spawn completes
        };

        // AZ::EntityBus. Only connected to root entities of live objects.
        void OnEntityDestruction(const AZ::EntityId& entityId) override;

        // Keeps assets loaded so repeated spawns do not reload them. Emptied by DespawnAll.
        AZStd::unordered_map<AZ::Data::AssetId, AZ::Data::Asset<AzFramework::Spawnable>> m_assets;

        AZStd::unordered_map<SlotHandle::RawType, SpawnedObject> m_objects;
        AZStd::unordered_map<AZ::EntityId, SlotHandle> m_handlesByEntity;
        EntityLostCallback m_onEntityLost;

        // Engine callbacks hold a weak reference and do nothing once this is replaced or destroyed
        AZStd::shared_ptr<Sentinel> m_sentinel;
    };
}
