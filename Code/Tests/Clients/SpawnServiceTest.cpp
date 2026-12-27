/*
 * Copyright (c) 2026 Chogan Studios
 * See the LICENSE file in the project root for full license terms.
 *
 * SPDX-License-Identifier: Apache-2.0
 */

#include <AzTest/AzTest.h>
#include <AzCore/UnitTest/TestTypes.h>

#include <Clients/SpawnService.h>

namespace Evoker::Tests
{
    using namespace Evoker::Internal;

    // Stands in for the engine. Spawns finish only when the test says so.
    class FakeBackend : public ISpawnBackend
    {
    public:
        struct Request
        {
            SlotHandle m_handle;
            AZ::Data::AssetId m_assetId;
            AZ::Transform m_transform;
            SpawnCallback m_callback;
        };

        void SetEntityLostCallback(EntityLostCallback callback) override { m_onEntityLost = AZStd::move(callback); }
        SpawnAssetState RequestAsset(const AZ::Data::AssetId&) override { return m_assetState; }

        void Spawn(
            SlotHandle handle, const AZ::Data::AssetId& assetId, const AZ::Transform& transform, SpawnCallback callback) override
        {
            m_requests.push_back({ handle, assetId, transform, AZStd::move(callback) });
        }

        void Despawn(SlotHandle handle) override { m_despawned.push_back(handle); }
        void DespawnAll() override { ++m_despawnAllCount; }

        void CompleteAll()
        {
            for (size_t i = m_completed; i < m_requests.size(); ++i)
            {
                m_requests[i].m_callback(AZ::EntityId(1000 + i));
            }
            m_completed = m_requests.size();
        }

        SpawnAssetState m_assetState = SpawnAssetState::Ready;
        AZStd::vector<Request> m_requests;
        AZStd::vector<SlotHandle> m_despawned;
        EntityLostCallback m_onEntityLost;
        size_t m_completed = 0;
        int m_despawnAllCount = 0;
    };

    class SpawnServiceTest : public ::testing::Test
    {
    protected:
        static constexpr AZ::u64 Second = 1000000;

        SpawnServiceTest()
        {
            auto backend = AZStd::make_unique<FakeBackend>();
            m_backend = backend.get();
            m_service = AZStd::make_unique<SpawnService>(AZStd::move(backend));
        }

        SlotHandle Spawn(float lifetime = 0.0f)
        {
            SpawnRequest request;
            request.m_spawnable = m_assetId;
            request.m_lifetime = lifetime;
            return m_service->Spawn(request);
        }

        AZ::Data::AssetId m_assetId{ AZ::Uuid::CreateRandom(), 1 };
        FakeBackend* m_backend = nullptr; // Owned by m_service
        AZStd::unique_ptr<SpawnService> m_service;
    };

    TEST_F(SpawnServiceTest, SpawnsAtTheRequestedTransform)
    {
        SpawnRequest request;
        request.m_spawnable = m_assetId;
        request.m_transform = AZ::Transform::CreateTranslation(AZ::Vector3(1.0f, 2.0f, 3.0f));
        const SlotHandle handle = m_service->Spawn(request);
        EXPECT_EQ(m_service->GetStatus(handle), SpawnStatus::Pending);
        EXPECT_FALSE(m_service->GetEntity(handle).IsValid());

        m_service->Tick(0);
        ASSERT_EQ(m_backend->m_requests.size(), 1);
        EXPECT_TRUE(m_backend->m_requests[0].m_assetId == m_assetId);
        EXPECT_TRUE(m_backend->m_requests[0].m_transform.IsClose(request.m_transform));

        m_backend->CompleteAll();
        EXPECT_EQ(m_service->GetStatus(handle), SpawnStatus::Spawned);
        EXPECT_TRUE(m_service->GetEntity(handle).IsValid());
    }

    TEST_F(SpawnServiceTest, RejectsInvalidAssetId)
    {
        EXPECT_FALSE(m_service->Spawn({}).IsValid());
    }

    TEST_F(SpawnServiceTest, LimitsSpawnsPerTick)
    {
        const size_t limit = SpawnExecutor::MaxSpawnsPerTick;
        for (size_t i = 0; i < limit * 2 + 5; ++i)
        {
            Spawn();
        }
        m_service->Tick(0);
        EXPECT_EQ(m_backend->m_requests.size(), limit);
        m_service->Tick(0);
        EXPECT_EQ(m_backend->m_requests.size(), limit * 2);
        m_service->Tick(0);
        EXPECT_EQ(m_backend->m_requests.size(), limit * 2 + 5);
    }

    TEST_F(SpawnServiceTest, WaitsForTheAssetToLoad)
    {
        m_backend->m_assetState = SpawnAssetState::Loading;
        const SlotHandle handle = Spawn();
        m_service->Tick(0);
        m_service->Tick(0);
        EXPECT_TRUE(m_backend->m_requests.empty());
        EXPECT_EQ(m_service->GetStatus(handle), SpawnStatus::Pending);

        m_backend->m_assetState = SpawnAssetState::Ready;
        m_service->Tick(0);
        EXPECT_EQ(m_backend->m_requests.size(), 1);
    }

    TEST_F(SpawnServiceTest, FailedAssetIsReportedAndStillExpires)
    {
        m_backend->m_assetState = SpawnAssetState::Failed;
        const SlotHandle forever = Spawn();
        const SlotHandle timed = Spawn(1.0f);
        m_service->Tick(0);
        EXPECT_TRUE(m_backend->m_requests.empty());
        EXPECT_EQ(m_service->GetStatus(forever), SpawnStatus::Failed);
        EXPECT_EQ(m_service->GetStatus(timed), SpawnStatus::Failed);

        m_service->Tick(Second);
        EXPECT_EQ(m_service->GetStatus(forever), SpawnStatus::Failed);
        EXPECT_EQ(m_service->GetStatus(timed), SpawnStatus::Dead);
        EXPECT_TRUE(m_service->Despawn(forever));
    }

    TEST_F(SpawnServiceTest, FailedSpawnIsReported)
    {
        const SlotHandle handle = Spawn();
        m_service->Tick(0);
        m_backend->m_requests[0].m_callback(AZ::EntityId());
        EXPECT_EQ(m_service->GetStatus(handle), SpawnStatus::Failed);
    }

    TEST_F(SpawnServiceTest, DespawnRemovesTheEntityOnce)
    {
        const SlotHandle handle = Spawn();
        m_service->Tick(0);
        m_backend->CompleteAll();

        EXPECT_TRUE(m_service->Despawn(handle));
        EXPECT_FALSE(m_service->Despawn(handle));
        ASSERT_EQ(m_backend->m_despawned.size(), 1);
        EXPECT_EQ(m_backend->m_despawned[0], handle);
        EXPECT_EQ(m_service->GetStatus(handle), SpawnStatus::Dead);
        EXPECT_FALSE(m_service->GetEntity(handle).IsValid());
    }

    // The slot is reused while its first occupant is still queued. Only the new one may spawn.
    TEST_F(SpawnServiceTest, SlotRecycledWhileQueuedSpawnsOnce)
    {
        const SlotHandle first = Spawn();
        EXPECT_TRUE(m_service->Despawn(first));
        const SlotHandle second = Spawn();
        ASSERT_EQ(first.GetIndex(), second.GetIndex());

        m_service->Tick(0);
        ASSERT_EQ(m_backend->m_requests.size(), 1);
        EXPECT_EQ(m_backend->m_requests[0].m_handle, second);
    }

    // The engine finishes a spawn after its object is gone and its slot has been reused
    TEST_F(SpawnServiceTest, LateCompletionDoesNotTouchTheNewOccupant)
    {
        const SlotHandle first = Spawn();
        m_service->Tick(0);
        EXPECT_TRUE(m_service->Despawn(first));
        const SlotHandle second = Spawn();
        ASSERT_EQ(first.GetIndex(), second.GetIndex());

        m_backend->CompleteAll();
        ASSERT_EQ(m_backend->m_despawned.size(), 1);
        EXPECT_EQ(m_backend->m_despawned[0], first);
        EXPECT_EQ(m_service->GetStatus(first), SpawnStatus::Dead);
        EXPECT_EQ(m_service->GetStatus(second), SpawnStatus::Pending);
        EXPECT_FALSE(m_service->GetEntity(second).IsValid());
    }

    TEST_F(SpawnServiceTest, LifetimeStartsWhenTheObjectAppears)
    {
        const SlotHandle handle = Spawn(2.0f);
        m_service->Tick(10 * Second); // Still in flight, so this time must not count
        m_backend->CompleteAll();

        m_service->Tick(2 * Second - 1);
        EXPECT_EQ(m_service->GetStatus(handle), SpawnStatus::Spawned);
        m_service->Tick(1);
        EXPECT_EQ(m_service->GetStatus(handle), SpawnStatus::Dead);
        EXPECT_EQ(m_backend->m_despawned.size(), 1);
    }

    TEST_F(SpawnServiceTest, NoLifetimeMeansForever)
    {
        const SlotHandle handle = Spawn();
        m_service->Tick(0);
        m_backend->CompleteAll();
        m_service->Tick(1000000 * Second);
        EXPECT_EQ(m_service->GetStatus(handle), SpawnStatus::Spawned);
    }

    TEST_F(SpawnServiceTest, MassExpiryIsSpreadOverTicks)
    {
        const size_t limit = SpawnService::MaxExpiriesPerTick;
        AZStd::vector<SlotHandle> handles;
        for (size_t i = 0; i < limit * 2 + 5; ++i)
        {
            handles.push_back(Spawn(1.0f));
        }
        while (m_backend->m_requests.size() < handles.size())
        {
            m_service->Tick(0);
        }
        m_backend->CompleteAll();

        const auto countAlive = [&]
        {
            size_t alive = 0;
            for (SlotHandle handle : handles)
            {
                alive += m_service->GetStatus(handle) == SpawnStatus::Spawned ? 1 : 0;
            }
            return alive;
        };

        m_service->Tick(Second);
        EXPECT_EQ(countAlive(), limit + 5); // Those waiting their turn are still fully alive
        m_service->Tick(0);
        EXPECT_EQ(countAlive(), 5);
        m_service->Tick(0);
        EXPECT_EQ(countAlive(), 0);
        EXPECT_EQ(m_backend->m_despawned.size(), handles.size());
    }

    TEST_F(SpawnServiceTest, SpawnWorksAfterAnEarlierLoadFailure)
    {
        m_backend->m_assetState = SpawnAssetState::Failed;
        const SlotHandle failed = Spawn();
        m_service->Tick(0);
        EXPECT_EQ(m_service->GetStatus(failed), SpawnStatus::Failed);

        m_backend->m_assetState = SpawnAssetState::Ready;
        const SlotHandle retried = Spawn();
        m_service->Tick(0);
        m_backend->CompleteAll();
        EXPECT_EQ(m_service->GetStatus(retried), SpawnStatus::Spawned);
        EXPECT_EQ(m_service->GetStatus(failed), SpawnStatus::Failed);
    }

    TEST_F(SpawnServiceTest, EntityDestroyedByOtherCodeFreesTheObject)
    {
        const SlotHandle first = Spawn(1.0f);
        m_service->Tick(0);
        m_backend->CompleteAll();

        m_backend->m_onEntityLost(first);
        EXPECT_EQ(m_service->GetStatus(first), SpawnStatus::Dead);
        EXPECT_FALSE(m_service->GetEntity(first).IsValid());
        EXPECT_FALSE(m_service->Despawn(first));

        // Neither a repeated report nor the old timer may touch the slot's next object
        const SlotHandle second = Spawn();
        ASSERT_EQ(first.GetIndex(), second.GetIndex());
        m_backend->m_onEntityLost(first);
        m_service->Tick(10 * Second);
        EXPECT_EQ(m_service->GetStatus(second), SpawnStatus::Pending);
    }

    TEST_F(SpawnServiceTest, ClearRemovesEverything)
    {
        const SlotHandle spawned = Spawn(1.0f);
        m_service->Tick(0);
        m_backend->CompleteAll();
        const SlotHandle queued = Spawn();

        m_service->Clear();
        EXPECT_EQ(m_backend->m_despawnAllCount, 1);
        EXPECT_EQ(m_service->GetStatus(spawned), SpawnStatus::Dead);
        EXPECT_EQ(m_service->GetStatus(queued), SpawnStatus::Dead);

        m_service->Tick(10 * Second);
        EXPECT_EQ(m_backend->m_requests.size(), 1); // The queued one never spawned
        EXPECT_TRUE(m_backend->m_despawned.empty());
    }
}
