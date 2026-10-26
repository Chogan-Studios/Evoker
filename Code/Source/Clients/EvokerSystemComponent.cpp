/*
 * Copyright (c) 2026 Chogan Studios. All rights reserved.
 * Licensed under the Creative Commons Attribution-ShareAlike 4.0 International (CC BY-SA 4.0).
 * See LICENSE file in the project root for full license information.
 */

#include "EvokerSystemComponent.h"

#include <Evoker/EvokerTypeIds.h>
#include <Evoker/IProceduralService.h>
#include "ProceduralService.h"
#include "SlotTable.h"
#include "SpawnExecutor.h"
#include "ExpiryHeap.h"
#include "Providers/ScatterProvider.h"

#include <AzCore/Serialization/SerializeContext.h>
#include <AzCore/Interface/Interface.h>
#include <AzCore/std/time.h>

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

    void EvokerSystemComponent::GetDependentServices([[maybe_unused]] AZ::ComponentDescriptor::DependencyArrayType& dependent)
    {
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
        EvokerRequestBus::Handler::BusConnect();
        AZ::TickBus::Handler::BusConnect();

        // --- Initialize Core Systems ---
        m_slotTable = AZStd::make_unique<Internal::SlotTable>();
        m_spawnExecutor = AZStd::make_unique<Internal::SpawnExecutor>(*m_slotTable);
        m_expiryHeap = AZStd::make_unique<Internal::ExpiryHeap>();

        // --- Initialize and Register Procedural Service ---
        m_proceduralService = AZStd::make_unique<ProceduralService>();
        AZ::Interface<IProceduralService>::Register(m_proceduralService.get());

        // Register Built-in Providers
        m_proceduralService->RegisterProviderFactory(
            AZ_CRC_CE("Evoker::Scatter"),
            []() { return AZStd::make_unique<ScatterProvider>(); });
    }

    void EvokerSystemComponent::Deactivate()
    {
        // --- Unregister and Destroy Procedural Service ---
        AZ::Interface<IProceduralService>::Unregister(m_proceduralService.get());
        
        if (m_proceduralService)
        {
            m_proceduralService->Shutdown();
            m_proceduralService.reset();
        }

        // --- Destroy Core Systems ---
        if (m_spawnExecutor)
        {
            m_spawnExecutor->Clear();
            m_spawnExecutor.reset();
        }

        if (m_expiryHeap)
        {
            m_expiryHeap->Clear();
            m_expiryHeap.reset();
        }

        if (m_slotTable)
        {
            m_slotTable->Clear();
            m_slotTable.reset();
        }

        AZ::TickBus::Handler::BusDisconnect();
        EvokerRequestBus::Handler::BusDisconnect();
    }

    void EvokerSystemComponent::OnTick([[maybe_unused]] float deltaTime, [[maybe_unused]] AZ::ScriptTimePoint time)
    {
        // --- Process Spawn Queue ---
        if (m_spawnExecutor)
        {
            m_spawnExecutor->ProcessQueue();
        }

        // --- Process Expiry Heap ---
        if (m_expiryHeap && m_slotTable)
        {
            AZStd::vector<AZ::u32> despawnQueue;
            
            AZ::u64 nowUs = AZStd::GetTimeNowMicroSecond();
            
            m_expiryHeap->PopExpired(nowUs, *m_slotTable, despawnQueue);

            for (AZ::u32 slotIndex : despawnQueue)
            {
                // TODO: Destroy the actual O3DE entity via SpawnableEntitiesInterface here
                
                // Release the slot back to the pool
                m_slotTable->ReleaseSlot(slotIndex);
            }
        }
    }

} // namespace Evoker