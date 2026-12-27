// Copyright 2026 ArtoLabs. All Rights Reserved.

#pragma once

#include "Logging/LogMacros.h"
#include "Modules/ModuleInterface.h"

QUARTERMASTER_API DECLARE_LOG_CATEGORY_EXTERN(LogQuartermaster, Log, All);

class FQuartermasterModule : public IModuleInterface
{
public:
	virtual void StartupModule() override;
	virtual void ShutdownModule() override;
};
