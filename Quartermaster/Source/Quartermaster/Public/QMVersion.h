// Copyright 2026 ArtoLabs. All Rights Reserved.

#pragma once

#include "Misc/EngineVersionComparison.h"

/** True when compiling against UE Major.Minor or anything newer. Keeps version checks in one place for future engine upgrades. */
#define QM_UE_AT_LEAST(Major, Minor) (!UE_VERSION_OLDER_THAN(Major, Minor, 0))

/** Current version of the save data written by Quartermaster. Bump it when the layout of FQMInventorySaveData changes. */
#define QM_SAVE_VERSION 1
