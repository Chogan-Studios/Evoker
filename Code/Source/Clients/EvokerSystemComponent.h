/*
 * Copyright (c) 2026 Chogan Studios. All rights reserved.
 * Licensed under the Creative Commons Attribution-ShareAlike 4.0 International (CC BY-SA 4.0).
 * See LICENSE file in the project root for full license information.
 */

#pragma once

#include <AzCore/Component/Component.h>
#include <AzCore/Component/TickBus.h>
#include <AzCore/std/smart_ptr/unique_ptr.h>
#include <Evoker/EvokerBus.h>

// Forward declare our services and systems
namespace Evoker { class ProceduralService; }
namespace Evoker::Internal { class SlotTable; class SpawnExecutor; class ExpiryHeap; }

namespace Evoker
{
    class EvokerSystemComponent
        : public AZ::Component
        , protected EvokerRequestBus::Handler
        , public AZ::TickBus::Handler
    {
    public:
        AZ_COMPONENT_DECL(EvokerSystemComponent);

        static void Reflect(AZ::ReflectContext* context);

        static void GetProvidedServices(AZ::ComponentDescriptor::DependencyArrayType& provided);
        static void GetIncompatibleServices(AZ::ComponentDescriptor::DependencyArrayType& incompatible);
        static void GetRequiredServices(AZ::ComponentDescriptor::DependencyArrayType& required);
        static void GetDependentServices(AZ::ComponentDescriptor::DependencyArrayType& dependent);

        EvokerSystemComponent();
        ~EvokerSystemComponent();

    protected:
        ////////////////////////////////////////////////////////////////////////
        // EvokerRequestBus interface implementation

        ////////////////////////////////////////////////////////////////////////

        ////////////////////////////////////////////////////////////////////////
        // AZ::Component interface implementation
        void Init() override;
        void Activate() override;
        void Deactivate() override;
        ////////////////////////////////////////////////////////////////////////

        ////////////////////////////////////////////////////////////////////////
        // AZTickBus interface implementation
        void OnTick(float deltaTime, AZ::ScriptTimePoint time) override;
        ////////////////////////////////////////////////////////////////////////

    private:
        // The core procedural generation registry and instance manager
        AZStd::unique_ptr<ProceduralService> m_proceduralService;
        
        // The core data structures
        AZStd::unique_ptr<Internal::SlotTable> m_slotTable;
        AZStd::unique_ptr<Internal::SpawnExecutor> m_spawnExecutor;
        AZStd::unique_ptr<Internal::ExpiryHeap> m_expiryHeap;
    };

} // namespace Evoker