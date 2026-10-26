/*
 * Copyright (c) 2026 Chogan Studios. All rights reserved.
 * Licensed under the Creative Commons Attribution-ShareAlike 4.0 International (CC BY-SA 4.0).
 * See LICENSE file in the project root for full license information.
 */

#include <AzTest/AzTest.h>
#include <AzCore/UnitTest/TestTypes.h>

// Include internal headers for testing
#include <Source/Clients/SlotTable.h>
#include <Source/Clients/ExpiryHeap.h>
#include <Source/Clients/Providers/ScatterProvider.h>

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

        // Release 50 random slots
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
        AZStd::vector<AZ::u32> despawnQueue;

        // Allocate a slot
        AZ::u32 slot = table.AllocateSlot(1);
        AZ::u32 originalGen = table.m_generations[slot];

        // Push a timer
        table.m_states[slot] |= Internal::SlotState::Timed;
        table.m_expiryTimes[slot] = 1000;
        heap.Push(1000, slot, originalGen);

        // Release the slot (increments generation) and reuse it
        table.ReleaseSlot(slot);
        AZ::u32 newSlot = table.AllocateSlot(1);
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

        provider1.m_seed = 12345;
        provider2.m_seed = 12345; // Same seed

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
}

AZ_UNIT_TEST_HOOK(DEFAULT_UNIT_TEST_ENV);