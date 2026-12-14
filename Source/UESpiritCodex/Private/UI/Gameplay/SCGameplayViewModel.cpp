#include "SCGameplayViewModel.h"
#include "Domain/Progression/SCProgressionAccount.h"

void FSCExplorationMember::ProjectProgression(const FSCCharacterProgressionState& Character)
{
	Level.Reset();
	if (Character.Level > 0 && FName(*Character.TemplateId) == CharacterId)
	{
		Level = Character.Level;
	}
}

#define LOCTEXT_NAMESPACE "SCGameplay"
namespace
{
	FText RowCaption(const FSCGameplayRow& Row)
	{
		return Row.Detail.IsEmpty() ? Row.Label : FText::Format(LOCTEXT("Row", "{0}   {1}"), Row.Label, Row.Detail);
	}
} // namespace

void USCGameplayViewModel::Present(FSCGameplaySnapshot InSnapshot)
{
	Snapshot = MoveTemp(InSnapshot);
	AimedSkill = NAME_None;
	++Revision;
	OnChanged.Broadcast();
}

TArray<FSCGameplayControl> USCGameplayViewModel::GetControls() const
{
	using I = ESCGameplayIntent;
	TArray<FSCGameplayControl> Out;
	auto Add = [&](I Intent, FText Caption, bool bEnabled = true, FName Id = NAME_None, FName Target = NAME_None) {
		Out.Add(FSCGameplayControl{{Intent, Id, Target}, MoveTemp(Caption), bEnabled});
	};
	switch (Snapshot.Page)
	{
	case ESCGameplayPage::Title:
		Add(I::NewGame, LOCTEXT("New", "New game"));
		Add(I::Continue, LOCTEXT("Continue", "Continue"), Snapshot.bCanContinue);
		break;
	case ESCGameplayPage::World:
		if (!Snapshot.Exploration.SelectedReserveSkill.IsNone())
		{
			Add(I::CastReserve,
				LOCTEXT("Reserve", "Reserve skill"),
					Snapshot.Exploration.bReserveReady,
					Snapshot.Exploration.SelectedReserveSkill);
		}
		if (!Snapshot.Interaction.IsEmpty())
		{
			Add(I::Interact, Snapshot.Interaction);
		}
		if (Snapshot.bCanOpenParty)
		{
			Add(I::OpenParty, LOCTEXT("WorldTeamCaption", "队伍"));
		}
		if (Snapshot.bCanOpenInventory)
		{
			Add(I::OpenInventory, LOCTEXT("WorldInventoryCaption", "背包"));
		}
		break;
	case ESCGameplayPage::Battle:
		for (const FSCGameplaySkill& Skill : Snapshot.Skills)
		{
			if (AimedSkill.IsNone())
			{
				Add(Skill.bRequiresTarget ? I::ChooseSkill : I::SubmitSkill,
					RowCaption(Skill.Action),
					Skill.Action.bEnabled && !Skill.Action.Id.IsNone(),
					Skill.Action.Id);
			}
			else if (AimedSkill == Skill.Action.Id)
			{
				for (const FSCGameplayRow& Target : Skill.Targets)
				{
					Add(I::SubmitSkill,
						FText::Format(
							LOCTEXT("Target", "Target: {0}"), RowCaption(Target)),
							Target.bEnabled && !Target.Id.IsNone(),
							AimedSkill,
							Target.Id);
				}
			}
		}
		if (!AimedSkill.IsNone())
		{
			Add(I::CancelAim, LOCTEXT("Cancel", "Cancel"));
		}
		break;
	case ESCGameplayPage::Party:
	case ESCGameplayPage::Inventory: {
		const bool bParty = Snapshot.Page == ESCGameplayPage::Party;
		for (const FSCGameplayRow& Row : bParty ? Snapshot.Party : Snapshot.Inventory)
		{
			Add(bParty ? I::SelectMember : I::InspectItem, RowCaption(Row), Row.bEnabled && !Row.Id.IsNone(), Row.Id);
		}
		Add(I::Back, LOCTEXT("Back", "Back"));
		break;
	}
	}
	return Out;
}

bool USCGameplayViewModel::Activate(uint64 DisplayRevision, FSCGameplayCommand Command)
{
	if (DisplayRevision != Revision)
	{
		return false;
	}
	for (const FSCGameplayControl& Control : GetControls())
	{
		const FSCGameplayCommand& C = Control.Command;
		if (!Control.bEnabled || C.Intent != Command.Intent || C.Id != Command.Id || C.Target != Command.Target)
		{
			continue;
		}
		if (C.Intent == ESCGameplayIntent::ChooseSkill || C.Intent == ESCGameplayIntent::CancelAim)
		{
			AimedSkill = C.Id;
			++Revision;
			OnChanged.Broadcast();
			return true;
		}
		return OnRequested.ExecuteIfBound(Command);
	}
	return false;
}
#undef LOCTEXT_NAMESPACE
