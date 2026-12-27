/*
 * Copyright (c) 2026 Chogan Studios
 * See the LICENSE file in the project root for full license terms.
 *
 * SPDX-License-Identifier: Apache-2.0
 */

#pragma once

#include <AzCore/Asset/AssetCommon.h>
#include <AzCore/Component/EntityId.h>
#include <AzCore/Math/Transform.h>
#include <AzCore/RTTI/RTTI.h>

#include "SlotHandle.h"

namespace Evoker
{
    struct SpawnRequest
    {
        AZ::Data::AssetId m_spawnable;                            // The .spawnable product of a prefab
        AZ::Transform m_transform = AZ::Transform::CreateIdentity(); // World transform of the prefab's root entity
        float m_lifetime = 0.0f;                                  // Seconds after appearing; 0 or less means forever
        AZ::u32 m_providerId = 0;
        AZ::u16 m_presetType = 0;
    };

    enum class SpawnStatus : AZ::u8
    {
        Dead,    // Despawned, expired, destroyed by other code, cleared with its level, or never existed
        Pending, // Waiting for its asset or its turn
        Spawned, // Has a live entity
        Failed   // Its asset could not be loaded or spawned. Still occupies a slot until despawned.
    };

    /**
     * Spawns and despawns objects. Get it with AZ::Interface<ISpawnService>::Get().
     * Main thread only.
     *
     * Every object is removed when a new level starts loading, when the level is released,
     * and when game mode starts or stops in the Editor.
     */
    class ISpawnService
    {
    public:
        AZ_RTTI(ISpawnService, "{E767C507-5CB7-4B01-9140-65F2F4C46F8B}");
        virtual ~ISpawnService() = default;

        // Queues an object and returns at once. The entity appears in a later frame.
        // Returns an invalid handle if the asset ID is invalid or the slot table is full.
        virtual SlotHandle Spawn(const SpawnRequest& request) = 0;

        // Removes the object and its entities, even if it is still pending.
        // Returns false if it is already gone. Takes effect at once, so spread very large batches over several frames.
        virtual bool Despawn(SlotHandle handle) = 0;

        [[nodiscard]] virtual SpawnStatus GetStatus(SlotHandle handle) const = 0;

        // The prefab's root entity, or an invalid ID unless the status is Spawned
        [[nodiscard]] virtual AZ::EntityId GetEntity(SlotHandle handle) const = 0;
    };
}
