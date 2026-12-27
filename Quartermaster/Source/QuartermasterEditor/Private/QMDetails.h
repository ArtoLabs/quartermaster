// Copyright 2026 ArtoLabs. All Rights Reserved.

#pragma once

#include "IDetailCustomization.h"
#include "IPropertyTypeCustomization.h"

/** Buttons for icons and estimates at the top of item definitions. */
class FQMItemDetails : public IDetailCustomization
{
public:
	static TSharedRef<IDetailCustomization> MakeInstance() { return MakeShared<FQMItemDetails>(); }
	virtual void CustomizeDetails(IDetailLayoutBuilder& Layout) override;
};

/** Shows what is in an inventory while the game is running. */
class FQMInventoryDetails : public IDetailCustomization
{
public:
	static TSharedRef<IDetailCustomization> MakeInstance() { return MakeShared<FQMInventoryDetails>(); }
	virtual void CustomizeDetails(IDetailLayoutBuilder& Layout) override;
};

/** Lists of items say "3 x Health Potion" for each entry, so that they can be read without opening it. */
class FQMItemEntryDetails : public IPropertyTypeCustomization
{
public:
	static TSharedRef<IPropertyTypeCustomization> MakeInstance() { return MakeShared<FQMItemEntryDetails>(); }
	static TArray<FName> GetStructNames();
	virtual void CustomizeHeader(TSharedRef<IPropertyHandle> Handle, FDetailWidgetRow& Row, IPropertyTypeCustomizationUtils& Utils) override;
	virtual void CustomizeChildren(TSharedRef<IPropertyHandle> Handle, IDetailChildrenBuilder& Children, IPropertyTypeCustomizationUtils& Utils) override;
};
