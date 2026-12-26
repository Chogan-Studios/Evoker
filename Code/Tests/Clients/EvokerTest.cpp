/*
 * Copyright (c) 2026 Chogan Studios
 * See the LICENSE file in the project root for full license terms.
 *
 * SPDX-License-Identifier: Apache-2.0
 */

#include <AzTest/AzTest.h>
#include <AzCore/UnitTest/TestTypes.h>

// Include internal headers for testing
#include <Clients/SlotTable.h>
#include <Clients/ExpiryHeap.h>
#include <Clients/SeededRng.h>
#include <Clients/Providers/ScatterProvider.h>

namespace Evoker::Tests
{
    class EvokerTest : public ::testing::Test
    {
    protected:
        void SetUp() override {}
        void TearDown() override {}
    };

    // Test 1: Verify O(1) swap-remove logic in the SoA table
    TEST_F(EvokerTest, SlotTable_AllocationAndDeallocation)
    {
        Internal::SlotTable table;

        // Allocate 100 slots
        for (AZ::u32 i = 0; i < 100; ++i)
        {
            table.AllocateSlot(1);
        }
        EXPECT_EQ(table.m_activeSlots.size(), 100);

        // Release the first 50 slots
        for (AZ::u32 i = 0; i < 50; ++i)
        {
            table.ReleaseSlot(i);
        }
        EXPECT_EQ(table.m_activeSlots.size(), 50);
        EXPECT_EQ(table.m_freeSlots.size(), 50);

        // Reallocate 50 slots and ensure no index collisions
        for (AZ::u32 i = 0; i < 50; ++i)
        {
            table.AllocateSlot(2);
        }
        EXPECT_EQ(table.m_activeSlots.size(), 100);
        EXPECT_EQ(table.m_freeSlots.size(), 0);
    }

    // Test 2: Verify the ABA guard in the ExpiryHeap
    TEST_F(EvokerTest, ExpiryHeap_ABAGuard)
    {
        Internal::SlotTable table;
        Internal::ExpiryHeap heap;
        AZStd::vector<SlotIndex> despawnQueue;

        // Allocate a slot
        SlotIndex slot = table.AllocateSlot(1);
        AZ::u32 originalGen = table.m_generations[slot];

        // Push a timer
        table.m_states[slot] |= Internal::SlotState::Timed;
        table.m_expiryTimes[slot] = 1000;
        heap.Push(1000, slot, originalGen);

        // Release the slot (increments generation) and reuse it
        table.ReleaseSlot(slot);
        SlotIndex newSlot = table.AllocateSlot(1);
        EXPECT_EQ(slot, newSlot); // Should reuse the same index

        // Pop expired at 1000. The timer should be discarded because the generation changed.
        heap.PopExpired(1000, table, despawnQueue);
        EXPECT_TRUE(despawnQueue.empty());
    }

    // Test 3: Verify Deterministic Generation
    TEST_F(EvokerTest, ScatterProvider_Determinism)
    {
        ScatterProvider provider1;
        ScatterProvider provider2;

        AZ::Aabb bounds = AZ::Aabb::CreateFromMinMax(AZ::Vector3(0, 0, 0), AZ::Vector3(100, 100, 100));
        provider1.m_bounds = bounds;
        provider2.m_bounds = bounds;

        provider1.m_density = 0.01f;
        provider2.m_density = 0.01f;

        provider1.SetSeed(12345);
        provider2.SetSeed(12345); // Same seed

        ProviderContext ctx;
        AZStd::vector<AZ::Transform> out1;
        AZStd::vector<AZ::Transform> out2;

        provider1.Generate(ctx, out1);
        provider2.Generate(ctx, out2);

        // Assert both generated the same number of points
        EXPECT_EQ(out1.size(), out2.size());
        ASSERT_GT(out1.size(), 0);

        // Assert the actual transforms are bit-identical
        for (size_t i = 0; i < out1.size(); ++i)
        {
            EXPECT_EQ(out1[i].GetTranslation().GetX(), out2[i].GetTranslation().GetX());
            EXPECT_EQ(out1[i].GetTranslation().GetY(), out2[i].GetTranslation().GetY());
            EXPECT_EQ(out1[i].GetTranslation().GetZ(), out2[i].GetTranslation().GetZ());
        }
    }

    // A second release must not corrupt the active list or hand one slot to two owners
    TEST_F(EvokerTest, SlotTable_DoubleReleaseIsRejected)
    {
        Internal::SlotTable table;
        const SlotIndex a = table.AllocateSlot(1);
        const SlotIndex b = table.AllocateSlot(1);

        EXPECT_TRUE(table.ReleaseSlot(a));
        EXPECT_FALSE(table.ReleaseSlot(a));
        EXPECT_FALSE(table.ReleaseSlot(12345)); // Never allocated

        EXPECT_FALSE(table.IsAllocated(a));
        EXPECT_TRUE(table.IsAllocated(b));
        EXPECT_EQ(table.m_activeSlots.size(), 1);
        EXPECT_EQ(table.m_generations[a], 1); // Bumped by one release only
        EXPECT_NE(table.AllocateSlot(1), table.AllocateSlot(1));
    }

    TEST_F(EvokerTest, SlotTable_RecycledSlotHasNoStaleData)
    {
        Internal::SlotTable table;
        const SlotIndex slot = table.AllocateSlot(1);
        table.m_states[slot] = Internal::SlotState::Timed;
        table.m_expiryTimes[slot] = 1000;
        table.m_transforms[slot] = AZ::Transform::CreateTranslation(AZ::Vector3(1.0f, 2.0f, 3.0f));
        table.m_presetAssetIds[slot] = AZ::Data::AssetId(AZ::Uuid::CreateRandom(), 7);
        table.m_boundEntities[slot] = AZ::EntityId(42);
        table.m_pointIds[slot] = 99;
        table.m_presetTypes[slot] = 3;
        table.ReleaseSlot(slot);

        ASSERT_EQ(table.AllocateSlot(2), slot);
        EXPECT_EQ(table.m_states[slot], 0);
        EXPECT_EQ(table.m_expiryTimes[slot], 0);
        EXPECT_TRUE(table.m_transforms[slot].GetTranslation().IsZero());
        EXPECT_FALSE(table.m_presetAssetIds[slot].IsValid());
        EXPECT_FALSE(table.m_boundEntities[slot].IsValid());
        EXPECT_EQ(table.m_pointIds[slot], 0);
        EXPECT_EQ(table.m_presetTypes[slot], 0);
        EXPECT_EQ(table.m_providerIds[slot], 2);
    }

    TEST_F(EvokerTest, SlotTable_ClearKeepsGenerations)
    {
        Internal::SlotTable table;
        const SlotIndex slot = table.AllocateSlot(1);
        const AZ::u32 oldGeneration = table.m_generations[slot];

        table.Clear();
        EXPECT_TRUE(table.m_activeSlots.empty());
        ASSERT_EQ(table.AllocateSlot(1), slot);
        EXPECT_NE(table.m_generations[slot], oldGeneration);
    }

    // Both sizes are always tested, whichever one the build selects
    template<typename Handle>
    void CheckHandleLimits()
    {
        using Generation = typename Handle::GenerationType;
        const Generation lastLive = Handle::DeadGeneration - 1;

        const Handle handle(Handle::MaxIndex, lastLive);
        EXPECT_EQ(handle.GetIndex(), Handle::MaxIndex);
        EXPECT_EQ(handle.GetGeneration(), lastLive);
        EXPECT_EQ(Handle::FromRaw(handle.GetRaw()), handle);
        EXPECT_TRUE(handle.IsValid());
        EXPECT_TRUE(Handle(0, 0).IsValid());
        EXPECT_FALSE(Handle(5, Handle::DeadGeneration).IsValid());
        EXPECT_FALSE(Handle().IsValid());
    }

    TEST_F(EvokerTest, SlotHandle32_Layout)
    {
        static_assert(sizeof(SlotHandle32) == 4);
        EXPECT_EQ(SlotHandle32(0x123456u, 0x19A).GetRaw(), 0xCD123456u);
        EXPECT_EQ(SlotHandle32::DeadGeneration, 511);
        CheckHandleLimits<SlotHandle32>();
    }

    TEST_F(EvokerTest, SlotHandle64_Layout)
    {
        static_assert(sizeof(SlotHandle64) == 8);
        EXPECT_EQ(SlotHandle64(0x12345678ABCDEull, 0x2BC).GetRaw(), 0xAF012345678ABCDEull);
        EXPECT_EQ(SlotHandle64::DeadGeneration, 1023);
        EXPECT_EQ(SlotHandle64::MaxIndex, 0x3FFFFFFFFFFFFFull); // 54 bits
        CheckHandleLimits<SlotHandle64>();
    }

    TEST_F(EvokerTest, SlotHandle_MatchesBuildOption)
    {
        static_assert(sizeof(SlotHandle) * 8 == EVOKER_SLOT_HANDLE_BITS);
    }

    TEST_F(EvokerTest, SlotHandle_StaleHandleIsRejected)
    {
        Internal::SlotTable table;
        const SlotHandle first = table.GetHandle(table.AllocateSlot(1));
        EXPECT_TRUE(table.IsAlive(first));
        EXPECT_TRUE(table.ReleaseSlot(first));
        EXPECT_FALSE(table.IsAlive(first));
        EXPECT_FALSE(table.GetHandle(first.GetIndex()).IsValid());

        const SlotHandle second = table.GetHandle(table.AllocateSlot(1));
        ASSERT_EQ(second.GetIndex(), first.GetIndex());
        EXPECT_NE(second, first);
        EXPECT_FALSE(table.ReleaseSlot(first)); // Must not release the new occupant
        EXPECT_TRUE(table.IsAlive(second));
        EXPECT_FALSE(table.IsAlive(SlotHandle()));
    }

    TEST_F(EvokerTest, SlotTable_SlotDiesAtLastGeneration)
    {
        Internal::SlotTable table;
        const SlotIndex slot = table.AllocateSlot(1);

        // Skip ahead to the last two uses
        table.m_generations[slot] = SlotHandle::DeadGeneration - 2;
        ASSERT_TRUE(table.ReleaseSlot(slot));
        ASSERT_EQ(table.AllocateSlot(1), slot); // One use left

        const SlotHandle last = table.GetHandle(slot);
        EXPECT_EQ(last.GetGeneration(), SlotHandle::DeadGeneration - 1);
        EXPECT_TRUE(table.ReleaseSlot(last));

        EXPECT_EQ(table.m_generations[slot], SlotHandle::DeadGeneration);
        EXPECT_EQ(table.m_deadSlotCount, 1);
        EXPECT_TRUE(table.m_freeSlots.empty());
        EXPECT_FALSE(table.IsAlive(last));
        EXPECT_FALSE(table.ReleaseSlot(slot));
        EXPECT_FALSE(table.GetHandle(slot).IsValid());
        EXPECT_NE(table.AllocateSlot(1), slot);
    }

    // Random churn, checking the table's invariants as it goes
    TEST_F(EvokerTest, SlotTable_Fuzz)
    {
        Internal::SlotTable table;
        SeededRng rng(1);
        for (AZ::u32 step = 0; step < 20000; ++step)
        {
            if (table.m_activeSlots.empty() || rng.NextU32(0, 99) < 55)
            {
                table.AllocateSlot(1);
            }
            else
            {
                // May pick a slot that is already free, which must be harmless
                const AZ::u32 last = static_cast<AZ::u32>(table.m_states.size()) - 1;
                const AZ::u32 slot = rng.NextU32(0, last);
                const bool wasAllocated = table.IsAllocated(slot);
                ASSERT_EQ(table.ReleaseSlot(slot), wasAllocated);
            }

            ASSERT_EQ(table.m_activeSlots.size() + table.m_freeSlots.size() + table.m_deadSlotCount, table.m_states.size());
            if (step % 500 == 0)
            {
                for (AZ::u32 i = 0; i < table.m_activeSlots.size(); ++i)
                {
                    ASSERT_EQ(table.m_activeListIndices[table.m_activeSlots[i]], i);
                }
                for (SlotIndex slot : table.m_freeSlots)
                {
                    ASSERT_FALSE(table.IsAllocated(slot));
                }
            }
        }
    }

    // Fixed values catch a changed sequence, which comparing two runs cannot.
    // Changing these breaks every saved seed.
    TEST_F(EvokerTest, SeededRng_MatchesKnownSequence)
    {
        SeededRng rng(12345);
        EXPECT_EQ(rng.NextU32(), 0x9A220BEDu);
        EXPECT_EQ(rng.NextU32(), 0x902AC587u);
        EXPECT_EQ(rng.NextU32(), 0x355C12FCu);
        EXPECT_EQ(rng.NextU32(), 0x3A1D5439u);
    }

    TEST_F(EvokerTest, SeededRng_PointUsesXYZOrder)
    {
        const AZ::Aabb bounds = AZ::Aabb::CreateFromMinMax(AZ::Vector3(0.0f), AZ::Vector3(1.0f));
        SeededRng pointRng(12345);
        SeededRng floatRng(12345);
        const AZ::Vector3 point = pointRng.NextPointIn(bounds);
        EXPECT_EQ(point.GetX(), floatRng.NextFloat(0.0f, 1.0f));
        EXPECT_EQ(point.GetY(), floatRng.NextFloat(0.0f, 1.0f));
        EXPECT_EQ(point.GetZ(), floatRng.NextFloat(0.0f, 1.0f));
    }

    TEST_F(EvokerTest, SeededRng_Ranges)
    {
        SeededRng full(7);
        SeededRng raw(7);
        EXPECT_EQ(full.NextU32(0, 0xFFFFFFFFu), raw.NextU32()); // Used to divide by zero

        // The old conversion rounded to exactly 1.0 about once in 33 million draws,
        // so this checks the general range rather than reproducing that case
        SeededRng rng(99);
        for (int i = 0; i < 100000; ++i)
        {
            const float value = rng.NextFloat();
            ASSERT_GE(value, 0.0f);
            ASSERT_LT(value, 1.0f);
        }
    }
}

AZ_UNIT_TEST_HOOK(DEFAULT_UNIT_TEST_ENV);