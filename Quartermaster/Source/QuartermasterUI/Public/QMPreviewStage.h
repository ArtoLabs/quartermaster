// Copyright 2026 ArtoLabs. All Rights Reserved.

#pragma once

#include "GameFramework/Actor.h"
#include "QMPreviewStage.generated.h"

class UMeshComponent;
class UPointLightComponent;
class UQMItemDefinition;
class USceneCaptureComponent2D;
class USkinnedMeshComponent;
class UTextureRenderTarget2D;

/**
 * Films a character or an item for the UI. It stands far away from the level and has its own light, so what it shows looks
 * the same everywhere. It copies the meshes of the character and lets them follow the original pose.
 *
 * Derive a Blueprint from it to change the light, or to add parts of a character that are not meshes.
 */
UCLASS(NotPlaceable, Transient, Blueprintable)
class QUARTERMASTERUI_API AQMPreviewStage : public AActor
{
	GENERATED_BODY()

public:
	AQMPreviewStage();

	/** Shows an actor with everything it wears. */
	UFUNCTION(BlueprintCallable, Category = "Quartermaster|UI")
	void ShowActor(AActor* NewSubject);

	/** Shows the mesh of an item. Returns false if it has none. */
	UFUNCTION(BlueprintCallable, Category = "Quartermaster|UI")
	bool ShowItem(const UQMItemDefinition* Item);

	/** Renders a picture. The size is that of the widget in pixels. */
	void Capture(const FIntPoint& Size, float DeltaTime);

	/** Turns the subject. */
	void Rotate(const FVector2D& Degrees);

	/** Moves the camera. Positive amounts bring it closer. */
	void Zoom(float Amount);

	/** The picture of the camera. */
	UFUNCTION(BlueprintPure, Category = "Quartermaster|UI")
	UTextureRenderTarget2D* GetTexture() const { return RenderTarget; }

	/** Add your own components here if the character consists of more than meshes. Attach them to Turntable. */
	UFUNCTION(BlueprintImplementableEvent, Category = "Quartermaster|UI")
	void OnActorShown(AActor* ShownActor);

	/** Everything that is attached to it can be turned by the player. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Quartermaster")
	TObjectPtr<USceneComponent> Turntable;

	/** Films the turntable. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Quartermaster")
	TObjectPtr<USceneCaptureComponent2D> Camera;

	/** The main light. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Quartermaster")
	TObjectPtr<UPointLightComponent> KeyLight;

	/** Brightens the shadows. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Quartermaster")
	TObjectPtr<UPointLightComponent> FillLight;

	/** Separates the outline from the background. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Quartermaster")
	TObjectPtr<UPointLightComponent> RimLight;

	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

private:
	/** A mesh of the character and the copy of it that stands here. */
	struct FCopiedMesh
	{
		TWeakObjectPtr<UMeshComponent> Original;
		TWeakObjectPtr<UMeshComponent> Copy;
	};

	void Clear();
	TArray<UMeshComponent*> FindMeshes() const;
	void CopyMeshes(const TArray<UMeshComponent*>& Meshes);
	void PrepareMesh(UMeshComponent& Mesh);
	void UpdateCamera(float DeltaTime, float AspectRatio);
	FBox GetSubjectBounds() const;

	UPROPERTY(Transient)
	TObjectPtr<UTextureRenderTarget2D> RenderTarget;

	/** The size that was asked for last time. */
	FIntPoint LastPixels = FIntPoint::ZeroValue;

	TWeakObjectPtr<AActor> Subject;
	TArray<FCopiedMesh> CopiedMeshes;

	/** Animation settings that were changed so that the character keeps moving even if nobody sees it. */
	TArray<TPair<TWeakObjectPtr<USkinnedMeshComponent>, uint8>> PreviousTickOptions;

	FRotator SubjectRotation = FRotator::ZeroRotator;
	float ZoomLevel = 0.f;
	float ShownZoom = 0.f;
	FVector ShownCenter = FVector::ZeroVector;
	float ShownHeight = 0.f;
	bool bShowsItem = false;
};
