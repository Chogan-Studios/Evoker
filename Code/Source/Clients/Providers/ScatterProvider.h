/*
 * Copyright (c) 2026 Chogan Studios. All rights reserved.
 * Licensed under the Creative Commons Attribution-ShareAlike 4.0 International (CC BY-SA 4.0).
 * See LICENSE file in the project root for full license information.
 */

#pragma once

#include <Evoker/IEvokerProvider.h>
#include <AzCore/Math/Aabb.h>

namespace Evoker
{
    class ScatterProvider : public IEvokerProvider
    {
    public:
        AZ_RTTI(ScatterProvider, "{A1B2C3D4-E5F6-7890-ABCD-EF1234567890}", IEvokerProvider);
        ScatterProvider() = default;
        ~ScatterProvider() override = default;

        void Generate(const ProviderContext& ctx, AZStd::vector<AZ::Transform>& out) override;
        
        // Changed to static to conform to O3DE's SerializeContext pattern
        static void Reflect(AZ::ReflectContext* ctx);
        
        AZ::u64 GetSeed() const override { return m_seed; }
        void SetSeed(AZ::u64 seed) override { m_seed = seed; }

        // Config
        AZ::Aabb m_bounds = AZ::Aabb::CreateNull();
        float m_density = 0.5f;
        float m_minDistance = 1.0f;
        AZ::u32 m_poissonIterations = 30;

    private:
        AZ::u64 m_seed = 0;
    };
}