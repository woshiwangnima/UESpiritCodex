#if WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"
#include "Domain/PartyLoadout/SCPartyLoadout.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FSCPartyLoadoutTest,
	"SpiritCodex.PartyLoadout.ProfileAndBinding",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FSCPartyLoadoutTest::RunTest(const FString& Parameters)
{
	FSCPartyLoadout P;
	FString Error;
	auto Defs = CreateImportedProgressionDefinitions();
	FRandomStream Random(314);
	if (!TestTrue(TEXT("New profile"), P.NewProfile(Defs, Error)))
	{
		return false;
	}
	TestTrue(TEXT("No demo gear or roster"), P.ReadRoster().IsEmpty() && P.ReadInventory().Equipment.IsEmpty());
	TestFalse(TEXT("Cannot deploy empty"), P.Deploy(0));
	for (const FString Id : {FString(TEXT("a")), FString(TEXT("b"))})
	{
		if (!TestTrue(TEXT("Recruit distinct instance"), P.Recruit(TEXT("CH_0001"), Id, Random).IsSuccess()))
		{
			return false;
		}
	}
	for (int32 I = 0; I < 7; ++I)
	{
		P.Recruit(TEXT("CH_0001"), TEXT("a"), Random);
	}
	TestEqual(TEXT("Six specific rewards"), P.ReadRoster()[0].SpecificLifeblood, 6);
	TestEqual(TEXT("Overflow becomes resonance"), P.ReadInventory().ResonanceLifeblood, 1);
	TestTrue(TEXT("Assign owned"), P.Assign(0, 0, TEXT("a")));
	TestFalse(TEXT("Locked slot"), P.Assign(0, 1, TEXT("b")));
	TestTrue(TEXT("Raise cap"), P.RaiseSlotCap(2));
	TestFalse(TEXT("Duplicate slot"), P.Assign(0, 1, TEXT("a")));
	TestTrue(TEXT("Second member selected"), P.Assign(0, 1, TEXT("b")) && P.SelectActive(0, 1));
	TestTrue(TEXT("Create and deploy"), P.CreateTeam() && P.Deploy(1));
	TestEqual(TEXT("New team inherits active member"), P.ReadParty().Teams[1].Slots[0], FString(TEXT("b")));
	TestFalse(TEXT("Protect last member"), P.Clear(1, 0));
	TestTrue(TEXT("Material grant"), P.GrantMaterial(TEXT("test_material"), 3).IsSuccess());
	TestEqual(TEXT("Inventory reads account quantity"), P.ReadInventory().Materials.FindRef(TEXT("test_material")), 3);
	FSCProgressionAccount Fixture;
	if (!Fixture.Initialize(Defs, Error) || !Fixture.StoreEquipmentFixture(TEXT("EQ_CH1_MASS")).IsSuccess())
	{
		return false;
	}
	auto Item = *Fixture.FindEquipment(TEXT("EQ_CH1_MASS"));
	Item.UniqueId = TEXT("drop-1");
	Item.Quality = 1;
	while (Item.SubStats.Num() > 2)
	{
		Item.SubStats.Remove(Item.SubStats.CreateConstIterator().Key());
	}
	if (!TestTrue(TEXT("Store test drop"), P.Store(Item).IsSuccess()))
	{
		return false;
	}
	TestFalse(TEXT("Cannot store same instance twice"), P.Store(Item).IsSuccess());
	auto First = P.PreviewBinding(TEXT("a"), Item.Slot, Item.UniqueId);
	TestTrue(TEXT("Preview does not bind"), P.ReadInventory().Equipment[0].EquippedBy.IsEmpty());
	TestTrue(TEXT("Commit"), P.CommitBinding(First).IsSuccess());
	TestFalse(TEXT("Cannot replay"), P.CommitBinding(First).IsSuccess());
	auto Transfer = P.PreviewBinding(TEXT("b"), Item.Slot, Item.UniqueId);
	TestEqual(TEXT("Preview discloses loss of ownership"), Transfer.PreviousOwner, FString(TEXT("a")));
	TestTrue(TEXT("Transfer"), P.CommitBinding(Transfer).IsSuccess());
	TestTrue(TEXT("Old slot cleared"), P.ReadRoster()[0].Character.ActiveLoadout.FindRef(Item.Slot).IsEmpty());
	TestEqual(TEXT("New owner"), P.ReadInventory().Equipment[0].EquippedBy, FString(TEXT("b")));
	return true;
}
#endif
