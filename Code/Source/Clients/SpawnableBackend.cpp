/*
 * Copyright (c) 2026 Chogan Studios
 * See the LICENSE file in the project root for full license terms.
 *
 * SPDX-License-Identifier: Apache-2.0
 */

#include "SpawnableBackend.h"

#include <AzCore/Asset/AssetManager.h>
#include <AzCore/Component/Entity.h>
#include <AzCore/std/smart_ptr/make_shared.h>
#include <AzCore/std/smart_ptr/weak_ptr.h>
#include <AzFramework/Components/TransformComponent.h>
#include <AzFramework/Spawnable/Spawnable.h>

namespace Evoker::Internal
{
    SpawnableBackend::SpawnableBackend()
        : m_sentinel(AZStd::make_shared<Sentinel>())
    {
    }

    SpawnableBackend::~SpawnableBackend()
    {
        DespawnAll();
    }

    void SpawnableBackend::SetEntityLostCallback(EntityLostCallback callback)
    {
        m_onEntityLost = AZStd::move(callback);
    }

    SpawnAssetState SpawnableBackend::RequestAsset(const AZ::Data::AssetId& assetId)
    {
        auto it = m_assets.find(assetId);
        if (it == m_assets.end())
        {
            auto asset = AZ::Data::AssetManager::Instance().GetAsset<AzFramework::Spawnable>(
                assetId, AZ::Data::AssetLoadBehavior::QueueLoad);
            it = m_assets.emplace(assetId, AZStd::move(asset)).first;
        }

        const auto& asset = it->second;
        if (!asset || asset.IsError())
        {
            // Forget the failure so a later spawn retries, for example once the Asset Processor has built it
            m_assets.erase(it);
            return SpawnAssetState::Failed;
        }
        return asset.IsReady() ? SpawnAssetState::Ready : SpawnAssetState::Loading;
    }

    void SpawnableBackend::Spawn(
        SlotHandle handle, const AZ::Data::AssetId& assetId, const AZ::Transform& transform, SpawnCallback callback)
    {
        auto* spawner = AzFramework::SpawnableEntitiesInterface::Get();
        auto asset = m_assets.find(assetId);
        // The engine retries a spawn forever if its asset never loads, and the ticket can then never be destroyed
        if (!spawner || asset == m_assets.end() || !asset->second.IsReady())
        {
            callback(AZ::EntityId());
            return;
        }

        AzFramework::SpawnAllEntitiesOptionalArgs args;
        args.m_preInsertionCallback =
            [transform](AzFramework::EntitySpawnTicket::Id, AzFramework::SpawnableEntityContainerView entities)
        {
            // Set before activation so nothing ever sees the prefab at its authored position
            if (!entities.empty())
            {
                if (auto* component = (*entities.begin())->FindComponent<AzFramework::TransformComponent>())
                {
                    component->SetWorldTM(transform);
                }
            }
        };
        args.m_completionCallback =
            [this, weak = AZStd::weak_ptr<Sentinel>(m_sentinel), handle, callback = AZStd::move(callback)](
                AzFramework::EntitySpawnTicket::Id, AzFramework::SpawnableConstEntityContainerView entities)
        {
            if (weak.expired())
            {
                return;
            }

            const AZ::EntityId rootEntity = entities.empty() ? AZ::EntityId() : (*entities.begin())->GetId();
            // Not found if the object was despawned while the spawn was in flight
            if (auto object = m_objects.find(handle.GetRaw()); object != m_objects.end() && rootEntity.IsValid())
            {
                object->second.m_rootEntity = rootEntity;
                m_handlesByEntity[rootEntity] = handle;
                AZ::EntityBus::MultiHandler::BusConnect(rootEntity);
            }
            callback(rootEntity);
        };

        AzFramework::EntitySpawnTicket& ticket = m_objects[handle.GetRaw()].m_ticket;
        ticket = AzFramework::EntitySpawnTicket(asset->second);
        spawner->SpawnAllEntities(ticket, AZStd::move(args));
    }

    void SpawnableBackend::Despawn(SlotHandle handle)
    {
        auto object = m_objects.find(handle.GetRaw());
        if (object == m_objects.end())
        {
            return;
        }

        // Stop listening first, so our own despawn is not reported as a lost entity
        if (const AZ::EntityId rootEntity = object->second.m_rootEntity; rootEntity.IsValid())
        {
            AZ::EntityBus::MultiHandler::BusDisconnect(rootEntity);
            m_handlesByEntity.erase(rootEntity);
        }
        m_objects.erase(object);
    }

    void SpawnableBackend::OnEntityDestruction(const AZ::EntityId& entityId)
    {
        if (auto it = m_handlesByEntity.find(entityId); it != m_handlesByEntity.end())
        {
            const SlotHandle handle = it->second;
            Despawn(handle); // Also removes any other entities the prefab spawned
            if (m_onEntityLost)
            {
                m_onEntityLost(handle);
            }
        }
    }

    void SpawnableBackend::DespawnAll()
    {
        m_sentinel = AZStd::make_shared<Sentinel>();
        AZ::EntityBus::MultiHandler::BusDisconnect();
        m_handlesByEntity.clear();
        m_objects.clear();
        m_assets.clear();
    }
}
