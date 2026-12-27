/*
 * Copyright (c) 2026 Chogan Studios
 * See the LICENSE file in the project root for full license terms.
 *
 * SPDX-License-Identifier: Apache-2.0
 */

#pragma once

#include <AzCore/Component/Component.h>
#include <AzCore/Component/TickBus.h>
#include <AzCore/std/smart_ptr/unique_ptr.h>
#include <AzFramework/Spawnable/RootSpawnableInterface.h>
#include <Evoker/EvokerBus.h>

// Forward declare our services and systems
namespace Evoker { class ProceduralService; class SpawnService; }

namespace Evoker
{
    class EvokerSystemComponent
        : public AZ::Component
        , protected EvokerRequestBus::Handler
        , public AZ::TickBus::Handler
        , protected AzFramework::RootSpawnableNotificationBus::Handler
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

        ////////////////////////////////////////////////////////////////////////
        // RootSpawnableNotificationBus interface implementation (level changes)
        void OnRootSpawnableAssigned(AZ::Data::Asset<AzFramework::Spawnable> rootSpawnable, uint32_t generation) override;
        void OnRootSpawnableReleased(uint32_t generation) override;
        ////////////////////////////////////////////////////////////////////////

        // Despawns everything and unloads its assets
        void ClearSpawnedObjects();

    private:
        uint32_t m_levelGeneration = 0;

        // The core procedural generation registry and instance manager
        AZStd::unique_ptr<ProceduralService> m_proceduralService;

        // Owns every spawned object
        AZStd::unique_ptr<SpawnService> m_spawnService;
    };

} // namespace Evoker