/*
 * Copyright (c) 2026 Chogan Studios. All rights reserved.
 * Licensed under the Creative Commons Attribution-ShareAlike 4.0 International (CC BY-SA 4.0).
 * See LICENSE file in the project root for full license information.
 */

#include <Evoker/EvokerTypeIds.h>
#include <EvokerModuleInterface.h>
#include "EvokerSystemComponent.h"
#include "Providers/ScatterProvider.h"

namespace Evoker
{
    class EvokerModule : public EvokerModuleInterface
    {
    public:
        AZ_RTTI(EvokerModule, "{15F87379-3A54-4413-89D8-7F4B9A65C8B1}", EvokerModuleInterface);
        AZ_CLASS_ALLOCATOR(EvokerModule, AZ::SystemAllocator, 0);

        // Removed override specifier
        void Reflect(AZ::ReflectContext* context);
    };

    AZ_DECLARE_MODULE_CLASS(Gem_Evoker, EvokerModule);

    void EvokerModule::Reflect(AZ::ReflectContext* context)
    {
        EvokerSystemComponent::Reflect(context);
        ScatterProvider::Reflect(context);
    }
}