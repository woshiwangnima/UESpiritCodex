#if WITH_DEV_AUTOMATION_TESTS
#include "Domain/ExplorationPlayer/SCExplorationReserve.h"
#include "Misc/AutomationTest.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FSCReserveActivationTest,
	"SpiritCodex.Exploration.Reserve.Activation",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FSCReserveActivationTest::RunTest(const FString& Parameters)
{
	using namespace SCExplorationReserve;
	FSession S;
	FContext C{TEXT("active"), TEXT("CH_0003"), TEXT("SK_YL_RES"), 2, false, false};
	int32 Points = 3;
	TestTrue(TEXT("Focus required"), S.TryActivate(C, Points) == EActivation::Blocked);
	C.bGameplayWorld = true;
	TestTrue(TEXT("Missing avatar cannot start"), S.TryActivate(C, Points) == EActivation::CannotStart);
	TestEqual(TEXT("Failed start free"), Points, 3);
	C.bHasPlayer = true;
	TestTrue(TEXT("Charge starts"), S.TryActivate(C, Points) == EActivation::Charging);
	TestEqual(TEXT("Level two radius"), S.Radius, 165.0);
	TestTrue(TEXT("Repeat blocked"), S.TryActivate(C, Points) == EActivation::CoolingDown);
	FHitSet Hits;
	const TOptional<FVector2D> Origin(FVector2D::ZeroVector);
	const TArray<FTarget> Targets{
		{TEXT("edge"), {165, 0}, true}, {TEXT("near"), {1, 0}, true}, {TEXT("friendly"), {0, 0}, false}};
	TestTrue(TEXT("Delayed hit"), S.AdvanceRadial(0.2, Origin, Targets, Hits) == ERadial::Charging);
	TestTrue(TEXT("Resolve at full radius"), S.AdvanceRadial(0.25, Origin, Targets, Hits) == ERadial::Encounter);
	TestEqual(TEXT("Includes boundary, excludes friendly"), Hits.Instances.Num(), 2);
	TestEqual(TEXT("Nearest primary"), Hits.Primary, FName(TEXT("near")));
	S.AdvanceCooldown(0.6);
	S.TryActivate(C, Points);
	TestTrue(TEXT("Missing target is a miss"), S.AdvanceRadial(1, Origin, {}, Hits) == ERadial::Miss);
	TestEqual(TEXT("No stale hits"), Hits.Instances.Num(), 0);
	S.AdvanceCooldown(1);
	S.TryActivate(C, Points);
	S.CancelRadial();
	TestTrue(TEXT("Cancelled charge never resolves"), S.AdvanceRadial(1, Origin, Targets, Hits) == ERadial::Idle);
	TestEqual(TEXT("Miss and cancellation remain paid"), Points, 0);
	S.AdvanceCooldown(1);
	TestTrue(TEXT("Insufficient points"), S.TryActivate(C, Points) == EActivation::InsufficientPoints);
	C.TemplateId = TEXT("CH_0004");
	TestTrue(TEXT("Mismatch unsupported"), S.TryActivate(C, Points) == EActivation::Unsupported);
	C.SkillId = TEXT("SK_LCQ_RES");
	Points = 1;
	TestTrue(TEXT("Sand applied"), S.TryActivate(C, Points) == EActivation::Prepared);
	TestEqual(TEXT("Active holds sand"), S.SandHolder, C.ActiveId);
	S.OnActiveChanged(NAME_None);
	S.OnActiveChanged(TEXT("next"));
	S.OnActiveChanged(TEXT("later"));
	TestEqual(TEXT("First valid switch only"), S.GravelHolder, FName(TEXT("next")));
	S.ConsumePreparation();
	TestTrue(TEXT("Next battle consumes both"), S.SandHolder.IsNone() && S.GravelHolder.IsNone());
	return true;
}
#endif
