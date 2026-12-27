// Copyright 2026 ArtoLabs. All Rights Reserved.

#include "Modules/ModuleManager.h"
#include "NativeGameplayTags.h"

IMPLEMENT_MODULE(FDefaultModuleImpl, QuartermasterGAS)

// Tags for the modifiers of gameplay effects. The editor of gameplay effects only offers tags below "SetByCaller".
#define QM_DEFINE_MAGNITUDE_TAGS(Name) \
	UE_DEFINE_GAMEPLAY_TAG_STATIC(TAG_QMMagnitude_##Name, "SetByCaller.Quartermaster.Stat." #Name); \
	UE_DEFINE_GAMEPLAY_TAG_STATIC(TAG_QMFactor_##Name, "SetByCaller.Quartermaster.Stat." #Name ".Factor");

QM_DEFINE_MAGNITUDE_TAGS(Attack)
QM_DEFINE_MAGNITUDE_TAGS(Armor)
QM_DEFINE_MAGNITUDE_TAGS(Health)
QM_DEFINE_MAGNITUDE_TAGS(Stamina)
QM_DEFINE_MAGNITUDE_TAGS(Mana)
QM_DEFINE_MAGNITUDE_TAGS(MoveSpeed)
QM_DEFINE_MAGNITUDE_TAGS(CritChance)
QM_DEFINE_MAGNITUDE_TAGS(Luck)

#undef QM_DEFINE_MAGNITUDE_TAGS
