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
#include <AzCore/std/functional.h>
#include <Evoker/SlotHandle.h>

namespace Evoker::Internal
{
    enum class SpawnAssetState : AZ::u8
    {
        Loading,
        Ready,
        Failed
    };

    // Receives the root entity, or an invalid ID if spawning failed
    using SpawnCallback = AZStd::function<void(AZ::EntityId)>;

    // Receives the object whose root entity was destroyed by something other than this gem
    using EntityLostCallback = AZStd::function<void(SlotHandle)>;

    // What the spawn executor needs from the engine. Tests replace it with a fake.
    class ISpawnBackend
    {
    public:
        virtual ~ISpawnBackend() = default;

        virtual void SetEntityLostCallback(EntityLostCallback callback) = 0;

        // Starts loading if needed and reports progress. After Failed, the next call tries again.
        virtual SpawnAssetState RequestAsset(const AZ::Data::AssetId& assetId) = 0;

        // Only call once RequestAsset has returned Ready.
        // The callback may run now or in a later frame, but never after DespawnAll or destruction.
        virtual void Spawn(
            SlotHandle handle, const AZ::Data::AssetId& assetId, const AZ::Transform& transform, SpawnCallback callback) = 0;

        // Also valid while the spawn is still in flight. Does nothing for unknown handles.
        virtual void Despawn(SlotHandle handle) = 0;

        // Also lets go of all loaded assets
        virtual void DespawnAll() = 0;
    };
}
