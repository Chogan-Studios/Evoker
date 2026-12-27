/*
 * Copyright (c) 2026 Chogan Studios
 * See the LICENSE file in the project root for full license terms.
 *
 * SPDX-License-Identifier: Apache-2.0
 */

#include "EvokerSystemComponent.h"

#include <Evoker/EvokerTypeIds.h>
#include <Evoker/IProceduralService.h>
#include "ProceduralService.h"
#include "SpawnableBackend.h"
#include "SpawnService.h"
#include "Providers/ScatterProvider.h"

#include <AzCore/Serialization/SerializeContext.h>
#include <AzCore/Interface/Interface.h>
#include <AzCore/Math/MathUtils.h>

namespace Evoker
{
    AZ_COMPONENT_IMPL(EvokerSystemComponent, "EvokerSystemComponent",
        EvokerSystemComponentTypeId);

    void EvokerSystemComponent::Reflect(AZ::ReflectContext* context)
    {
        if (auto serializeContext = azrtti_cast<AZ::SerializeContext*>(context))
        {
            serializeContext->Class<EvokerSystemComponent, AZ::Component>()
                ->Version(0)
                ;
        }
        // Removed ScatterProvider::Reflect(context) from here. It belongs in EvokerModule.cpp
    }

    void EvokerSystemComponent::GetProvidedServices(AZ::ComponentDescriptor::DependencyArrayType& provided)
    {
        provided.push_back(AZ_CRC_CE("EvokerService"));
    }

    void EvokerSystemComponent::GetIncompatibleServices(AZ::ComponentDescriptor::DependencyArrayType& incompatible)
    {
        incompatible.push_back(AZ_CRC_CE("EvokerService"));
    }

    void EvokerSystemComponent::GetRequiredServices([[maybe_unused]] AZ::ComponentDescriptor::DependencyArrayType& required)
    {
    }

    void EvokerSystemComponent::GetDependentServices(AZ::ComponentDescriptor::DependencyArrayType& dependent)
    {
        // Deactivate before the engine's spawner, so despawning still works during shutdown
        dependent.push_back(AZ_CRC_CE("SpawnableSystemService"));
    }

    EvokerSystemComponent::EvokerSystemComponent()
    {
        if (EvokerInterface::Get() == nullptr)
        {
            EvokerInterface::Register(this);
        }
    }

    EvokerSystemComponent::~EvokerSystemComponent()
    {
        if (EvokerInterface::Get() == this)
        {
            EvokerInterface::Unregister(this);
        }
    }

    void EvokerSystemComponent::Init()
    {
    }

    void EvokerSystemComponent::Activate()
    {
        m_spawnService = AZStd::make_unique<SpawnService>(AZStd::make_unique<Internal::SpawnableBackend>());
        AZ::Interface<ISpawnService>::Register(m_spawnService.get());

        m_proceduralService = AZStd::make_unique<ProceduralService>();
        AZ::Interface<IProceduralService>::Register(m_proceduralService.get());

        // Register Built-in Providers
        m_proceduralService->RegisterProviderFactory(
            AZ_CRC_CE("Evoker::Scatter"),
            []() { return AZStd::make_unique<ScatterProvider>(); });

        EvokerRequestBus::Handler::BusConnect();
        AZ::TickBus::Handler::BusConnect();
        AzFramework::RootSpawnableNotificationBus::Handler::BusConnect();
    }

    void EvokerSystemComponent::Deactivate()
    {
        AzFramework::RootSpawnableNotificationBus::Handler::BusDisconnect();
        AZ::TickBus::Handler::BusDisconnect();
        EvokerRequestBus::Handler::BusDisconnect();

        if (m_proceduralService)
        {
            AZ::Interface<IProceduralService>::Unregister(m_proceduralService.get());
            m_proceduralService->Shutdown();
            m_proceduralService.reset();
        }

        if (m_spawnService)
        {
            AZ::Interface<ISpawnService>::Unregister(m_spawnService.get());
            m_spawnService.reset(); // Despawns everything
        }
    }

    void EvokerSystemComponent::OnRootSpawnableAssigned(
        [[maybe_unused]] AZ::Data::Asset<AzFramework::Spawnable> rootSpawnable, uint32_t generation)
    {
        // Sent before the new level's entities spawn, so nothing of theirs is lost
        m_levelGeneration = generation;
        ClearSpawnedObjects();
    }

    void EvokerSystemComponent::OnRootSpawnableReleased(uint32_t generation)
    {
        // Sent late: a new level may already be running, and its objects must survive
        if (generation >= m_levelGeneration)
        {
            ClearSpawnedObjects();
        }
    }

    void EvokerSystemComponent::ClearSpawnedObjects()
    {
        if (m_spawnService)
        {
            m_spawnService->Clear();
        }
    }

    void EvokerSystemComponent::OnTick(float deltaTime, [[maybe_unused]] AZ::ScriptTimePoint time)
    {
        m_spawnService->Tick(static_cast<AZ::u64>(AZ::GetMax(0.0, static_cast<double>(deltaTime) * 1000000.0)));
    }

} // namespace Evoker