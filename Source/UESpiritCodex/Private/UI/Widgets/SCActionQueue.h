#pragma once
#include "Blueprint/UserWidget.h"
#include "SCActionQueue.generated.h"

class UBorder;
class UTextBlock;
class UVerticalBox;

USTRUCT(BlueprintType)
struct FSCActionCardData
{
	GENERATED_BODY()
	UPROPERTY(EditAnywhere, BlueprintReadWrite) FString UnitId;
	UPROPERTY(EditAnywhere, BlueprintReadWrite) FText Name;
	UPROPERTY(EditAnywhere, BlueprintReadWrite) int32 AV = 0;
	UPROPERTY(EditAnywhere, BlueprintReadWrite) bool bEnemy = false;
};

UCLASS()
class USCActionCard : public UUserWidget
{
	GENERATED_BODY()
public:
	void Present(const FSCActionCardData& Next, int32 Index, int32 Shift, bool bEnter, bool bFlash, bool bReduced);
	void Depart(float Fraction);
protected:
	virtual TSharedRef<SWidget> RebuildWidget() override;
	virtual void NativeTick(const FGeometry& Geometry, float Delta) override;
private:
	void PaintState(float Delta);
	UPROPERTY(Transient) TObjectPtr<UBorder> Face;
	UPROPERTY(Transient) TObjectPtr<UBorder> Stripe;
	UPROPERTY(Transient) TObjectPtr<UTextBlock> Label;
	UPROPERTY(Transient) TObjectPtr<UTextBlock> Badge;
	UPROPERTY(Transient) TObjectPtr<UTextBlock> Value;
	FSCActionCardData Data;
	int32 Position = 0;
	float ShiftStart = 0, Age = 1, Pulse = 0, Flash = 0;
	bool bEntering = false, bDeparting = false, bQuiet = false;
};

UCLASS()
class USCActionQueue : public UUserWidget
{
	GENERATED_BODY()
public:
	UFUNCTION(BlueprintCallable, Category="Battle") void SetOrder(const TArray<FSCActionCardData>& Entries, int32 TurnSequence, bool bReducedMotion = false);
protected:
	virtual TSharedRef<SWidget> RebuildWidget() override;
	virtual void NativeTick(const FGeometry& Geometry, float Delta) override;
private:
	void Commit(bool bAdvance);
	UPROPERTY(Transient) TObjectPtr<UVerticalBox> Rows;
	UPROPERTY(Transient) TArray<TObjectPtr<USCActionCard>> Cards;
	TArray<FSCActionCardData> Shown, Pending;
	int32 ShownSequence = INDEX_NONE, PendingSequence = INDEX_NONE;
	float DepartAge = -1;
	bool bQuiet = false;
};
