
#pragma once

#include <AzToolsFramework/API/ToolsApplicationAPI.h>
#include <AzToolsFramework/Entity/EditorEntityContextBus.h>

#include <Clients/EvokerSystemComponent.h>

namespace Evoker
{
    /// System component for Evoker editor
    class EvokerEditorSystemComponent
        : public EvokerSystemComponent
        , protected AzToolsFramework::EditorEvents::Bus::Handler
        , protected AzToolsFramework::EditorEntityContextNotificationBus::Handler
    {
        using BaseSystemComponent = EvokerSystemComponent;
    public:
        AZ_COMPONENT_DECL(EvokerEditorSystemComponent);

        static void Reflect(AZ::ReflectContext* context);

        EvokerEditorSystemComponent();
        ~EvokerEditorSystemComponent();

    private:
        static void GetProvidedServices(AZ::ComponentDescriptor::DependencyArrayType& provided);
        static void GetIncompatibleServices(AZ::ComponentDescriptor::DependencyArrayType& incompatible);
        static void GetRequiredServices(AZ::ComponentDescriptor::DependencyArrayType& required);
        static void GetDependentServices(AZ::ComponentDescriptor::DependencyArrayType& dependent);

        // AZ::Component
        void Activate() override;
        void Deactivate() override;

        // EditorEntityContextNotificationBus. Game mode must not leave objects behind or inherit any.
        void OnStartPlayInEditorBegin() override;
        void OnStopPlayInEditorBegin() override;
    };
} // namespace Evoker
