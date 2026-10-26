/*
 * Copyright (c) 2026 Chogan Studios. All rights reserved.
 * Licensed under the Creative Commons Attribution-ShareAlike 4.0 International (CC BY-SA 4.0).
 * See LICENSE file in the project root for full license information.
 */

#include "ScatterProvider.h"
#include "../SeededRng.h"

#include <AzCore/Serialization/SerializeContext.h>
#include <AzCore/Serialization/EditContext.h>

namespace Evoker
{
    void ScatterProvider::Generate(const ProviderContext& /*ctx*/, AZStd::vector<AZ::Transform>& out)
    {
        if (!m_bounds.IsValid() || m_density <= 0.0f) return;

        const AZ::Vector3 extents = m_bounds.GetExtents();
        const float volume = extents.GetX() * extents.GetY() * extents.GetZ();
        const AZ::u32 targetCount = static_cast<AZ::u32>(volume * m_density);

        if (targetCount == 0) return;

        if (m_minDistance <= 0.0f)
        {
            SeededRng rng(m_seed);
            for (AZ::u32 i = 0; i < targetCount; ++i)
            {
                out.push_back(AZ::Transform::CreateTranslation(rng.NextPointIn(m_bounds)));
            }
            return;
        }

        const float minDistSq = m_minDistance * m_minDistance;
        const AZ::u32 maxAttempts = targetCount * AZ::GetMax(1u, m_poissonIterations);

        SeededRng rng(m_seed);
        for (AZ::u32 attempt = 0; attempt < maxAttempts && out.size() < targetCount; ++attempt)
        {
            const AZ::Vector3 candidate = rng.NextPointIn(m_bounds);
            bool tooClose = false;
            
            for (const AZ::Transform& t : out)
            {
                if ((t.GetTranslation() - candidate).GetLengthSq() < minDistSq)
                {
                    tooClose = true;
                    break;
                }
            }
            if (!tooClose)
            {
                out.push_back(AZ::Transform::CreateTranslation(candidate));
            }
        }
    }

    void ScatterProvider::Reflect(AZ::ReflectContext* ctx)
    {
        if (auto sc = azrtti_cast<AZ::SerializeContext*>(ctx))
        {
            sc->Class<ScatterProvider, IEvokerProvider>()
                ->Version(1)
                ->Field("bounds", &ScatterProvider::m_bounds)
                ->Field("density", &ScatterProvider::m_density)
                ->Field("minDistance", &ScatterProvider::m_minDistance)
                ->Field("poissonIterations", &ScatterProvider::m_poissonIterations);
        }
    }
}