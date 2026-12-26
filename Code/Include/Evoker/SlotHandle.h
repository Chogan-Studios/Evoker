/*
 * Copyright (c) 2026 Chogan Studios
 * See the LICENSE file in the project root for full license terms.
 *
 * SPDX-License-Identifier: Apache-2.0
 */

#pragma once

#include <AzCore/base.h>

// Set by the EVOKER_SLOT_HANDLE_BITS CMake option and passed on by Gem::Evoker.API.
// There is no fallback here because modules that disagree on the size would corrupt each other.
#if !defined(EVOKER_SLOT_HANDLE_BITS)
#error "EVOKER_SLOT_HANDLE_BITS is not defined. Add Gem::Evoker.API to this target's BUILD_DEPENDENCIES."
#elif EVOKER_SLOT_HANDLE_BITS != 32 && EVOKER_SLOT_HANDLE_BITS != 64
#error "EVOKER_SLOT_HANDLE_BITS must be 32 or 64."
#endif

namespace Evoker
{
    /**
     * A reference to one occupant of a slot. The top bits hold a generation, incremented
     * each time the slot is released. All the remaining bits hold the slot index.
     *
     * The highest generation means invalid: a slot that reaches it is dead and never
     * reused, so an old handle can never match a later occupant.
     *
     * Runtime only. Slots differ between sessions, so save a pointId instead.
     */
    template<typename RawT, AZ::u32 GenerationBitCount>
    class BasicSlotHandle
    {
    public:
        using RawType = RawT;
        using IndexType = RawT;
        using GenerationType = AZ::u16;

        static constexpr AZ::u32 GenerationBits = GenerationBitCount;
        static constexpr AZ::u32 IndexBits = sizeof(RawT) * 8 - GenerationBits;
        static_assert(GenerationBits > 0 && GenerationBits <= 16, "The generation must fit in GenerationType");

        static constexpr IndexType MaxIndex = (RawT{ 1 } << IndexBits) - 1;
        static constexpr GenerationType DeadGeneration = static_cast<GenerationType>((1u << GenerationBits) - 1);

        constexpr BasicSlotHandle() = default;
        constexpr BasicSlotHandle(IndexType index, GenerationType generation)
            : m_raw((static_cast<RawT>(generation) << IndexBits) | (index & MaxIndex))
        {
        }

        static constexpr BasicSlotHandle FromRaw(RawT raw)
        {
            BasicSlotHandle handle;
            handle.m_raw = raw;
            return handle;
        }

        [[nodiscard]] constexpr IndexType GetIndex() const { return m_raw & MaxIndex; }
        [[nodiscard]] constexpr GenerationType GetGeneration() const { return static_cast<GenerationType>(m_raw >> IndexBits); }
        [[nodiscard]] constexpr RawT GetRaw() const { return m_raw; }

        // Only says the handle was set. Ask the slot table whether it is still alive.
        [[nodiscard]] constexpr bool IsValid() const { return GetGeneration() != DeadGeneration; }

        constexpr bool operator==(const BasicSlotHandle& other) const { return m_raw == other.m_raw; }
        constexpr bool operator!=(const BasicSlotHandle& other) const { return m_raw != other.m_raw; }

    private:
        RawT m_raw = static_cast<RawT>(~RawT{ 0 }); // DeadGeneration, so invalid by default
    };

    using SlotHandle32 = BasicSlotHandle<AZ::u32, 9>;  // 23-bit index, 9-bit generation
    using SlotHandle64 = BasicSlotHandle<AZ::u64, 10>; // 54-bit index, 10-bit generation

#if EVOKER_SLOT_HANDLE_BITS == 64
    using SlotHandle = SlotHandle64;
#else
    using SlotHandle = SlotHandle32;
#endif

    // Use this for every slot index, so it always matches the handle size
    using SlotIndex = SlotHandle::IndexType;
}
