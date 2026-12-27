/*
 * Copyright (c) 2026 Chogan Studios
 * See the LICENSE file in the project root for full license terms.
 *
 * SPDX-License-Identifier: Apache-2.0
 */

#pragma once

#include <Evoker/ISpawnService.h>
#include "ExpiryHeap.h"
#include "SlotTable.h"
#include "SpawnExecutor.h"

namespace Evoker
{
    // Owns every live object: its slot, its spawn and its timer
    class SpawnService final : public ISpawnService
    {
    public:
        // Destroying entities costs frame time too, so a mass expiry is spread over several ticks.
        // Objects over the limit stay fully alive until their turn. Despawn() is not limited.
        static constexpr size_t MaxExpiriesPerTick = 64;

        explicit SpawnService(AZStd::unique_ptr<Internal::ISpawnBackend> backend);
        ~SpawnService() override;

        SpawnService(const SpawnService&) = delete;
        SpawnService& operator=(const SpawnService&) = delete;

        SlotHandle Spawn(const SpawnRequest& request) override;
        bool Despawn(SlotHandle handle) override;
        SpawnStatus GetStatus(SlotHandle handle) const override;
        AZ::EntityId GetEntity(SlotHandle handle) const override;

        // Advances timers by game time, so they follow pausing and slow motion
        void Tick(AZ::u64 deltaTimeUs);

        // Despawns everything
        void Clear();

    private:
        void StartTimer(SlotHandle handle);

        Internal::SlotTable m_slotTable;
        Internal::ExpiryHeap m_expiryHeap;
        Internal::SpawnExecutor m_spawnExecutor; // Refers to m_slotTable, so it must be declared after it
        AZStd::vector<SlotIndex> m_expired;      // Reused each tick to avoid allocating
        AZ::u64 m_nowUs = 0;
    };
}
