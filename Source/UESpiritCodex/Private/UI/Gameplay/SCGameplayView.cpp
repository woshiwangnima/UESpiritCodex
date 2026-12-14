#include "SCGameplayView.h"
#include "UI/Widgets/SCDisplayTween.h"

#include "Blueprint/WidgetTree.h"
#include "Components/NativeWidgetHost.h"
#include "Components/Border.h"
#include "Components/OverlaySlot.h"
#include "Components/ScrollBox.h"
#include "Components/SizeBox.h"
#include "Components/TextBlock.h"
#include "Components/VerticalBox.h"
#include "UI/ViewModels/SCWorldClockViewModel.h"
#include "UI/Widgets/SCWorldClockView.h"

void USCGameplayButton::Configure(USCGameplayViewModel* VM, const FSCGameplayControl& Control)
{
	Source = VM;
	Revision = VM->GetRevision();
	Command = Control.Command;
	SetIsEnabled(Control.bEnabled);
	SetTouchMethod(EButtonTouchMethod::PreciseTap);
	if (Command.Intent == ESCGameplayIntent::CastReserve)
	{
		OnPressed.AddUniqueDynamic(this, &USCGameplayButton::Dispatch);
	}
	else
	{
		OnClicked.AddUniqueDynamic(this, &USCGameplayButton::Dispatch);
	}
}

void USCGameplayButton::Dispatch()
{
	if (Source.IsValid())
	{
		Source->Activate(Revision, Command);
	}
}

void USCGameplayView::SetPresentation(USCGameplayViewModel* VM, USCWorldClockViewModel* ClockVM)
{
	if (Model)
	{
		Model->OnChanged.RemoveAll(this);
	}
	Model = VM;
	ClockModel = ClockVM;
	if (bActive)
	{
		Subscribe();
	}
}

void USCGameplayView::NativeConstruct()
{
	Super::NativeConstruct();
	bActive = true;
	Subscribe();
}

void USCGameplayView::Subscribe()
{
	if (Model)
	{
		Model->OnChanged.RemoveAll(this);
		Model->OnChanged.AddUObject(this, &USCGameplayView::Refresh);
	}
	if (Clock)
	{
		Clock->SetWorldClockViewModel(ClockModel);
	}
	Refresh();
}

void USCGameplayView::NativeDestruct()
{
	BattleQueue = nullptr;
	HealthMotion.Reset();
	bActive = false;
	if (Model)
	{
		Model->OnChanged.RemoveAll(this);
	}
	Super::NativeDestruct();
}

void USCGameplayView::Refresh()
{
	if (!Body)
	{
		return;
	}
	Body->ClearChildren();
	const bool bWorld = Model && Model->GetSnapshot().Page == ESCGameplayPage::World;
	if (Clock)
	{
		Clock->SetVisibility(bWorld && ClockModel ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Collapsed);
	}
	if (!Model)
	{
		return;
	}
	auto Text = [this](const FText& Value) {
		UTextBlock* Label = WidgetTree->ConstructWidget<UTextBlock>();
		Label->SetText(Value);
		Label->SetAutoWrapText(true);
		Label->SetVisibility(ESlateVisibility::HitTestInvisible);
		return Label;
	};
	const FSCGameplaySnapshot& Data = Model->GetSnapshot();
	if (Data.Page == ESCGameplayPage::Battle && !Data.ActionOrder.IsEmpty())
	{
		if (!BattleQueue) BattleQueue = CreateWidget<USCActionQueue>(this);
		BattleQueue->SetOrder(Data.ActionOrder, Data.ActionSequence);
		Body->AddChild(BattleQueue);
	}
	else BattleQueue = nullptr;
	if (Data.Page == ESCGameplayPage::Battle && Data.AllyVitals.IsSet())
	{
		auto* Host = WidgetTree->ConstructWidget<UNativeWidgetHost>();
		if (!HealthMotion) HealthMotion = MakeShared<FSCDisplayTween>();
		Host->SetContent(SCMakeBattleVitals(Data.AllyVitals.GetValue(), HealthMotion));
		Body->AddChild(Host);
	}
	else HealthMotion.Reset();
	Heading->SetText(Data.Heading);
	Status->SetText(Data.Status);
	Heading->SetVisibility(Data.Heading.IsEmpty() ? ESlateVisibility::Collapsed : ESlateVisibility::HitTestInvisible);
	Status->SetVisibility(Data.Status.IsEmpty() ? ESlateVisibility::Collapsed : ESlateVisibility::HitTestInvisible);
	if (bWorld)
	{
		if (auto* Panel = Cast<UBorder>(WidgetTree->FindWidget(TEXT("Panel"))))
		{
			const bool bHasContent = !Data.Heading.IsEmpty() || !Data.Status.IsEmpty() || !Data.Interaction.IsEmpty();
			Panel->SetVisibility(bHasContent ? ESlateVisibility::SelfHitTestInvisible : ESlateVisibility::Collapsed);
			if (auto* Layout = Cast<UOverlaySlot>(Panel->Slot))
			{
				Layout->SetHorizontalAlignment(Data.bWalkTutorial ? HAlign_Center : HAlign_Left);
				Layout->SetVerticalAlignment(Data.bWalkTutorial ? VAlign_Center : VAlign_Top);
				Layout->SetPadding(Data.bWalkTutorial ? FMargin(0, 0, 0, 190) : FMargin(20));
			}
		}
	}
	for (USCGameplayButton* Fixed : {Interact.Get(), Inventory.Get(), Party.Get(), Back.Get()})
	{
		if (Fixed)
		{
			Fixed->SetVisibility(ESlateVisibility::Collapsed);
		}
	}
	if (bWorld)
	{
		const auto& HUD = Data.Exploration;
		auto Show = [this](FName Name, bool Visible) {
			if (auto* W = WidgetTree->FindWidget(Name))
			{
				W->SetVisibility(Visible ? ESlateVisibility::SelfHitTestInvisible : ESlateVisibility::Collapsed);
			}
		};
		auto SetLabel = [this](FName Name, FText Value) {
			if (auto* W = Cast<UTextBlock>(WidgetTree->FindWidget(Name)))
			{
				W->SetText(Value);
			}
		};
		Show(TEXT("HudBottomBar"), !Data.bWalkTutorial);
		Show(TEXT("HudTeamPanel"), HUD.UnlockedFeatures.Contains(TEXT("team_panel")));
		Show(TEXT("Clock"), ClockModel && HUD.UnlockedFeatures.Contains(TEXT("world_clock")));
		const TCHAR* Tiles[] = {TEXT("Gacha"), TEXT("Inventory"), TEXT("Party"), TEXT("Character"), TEXT("Zodiac")};
		const TCHAR* Gates[] = {TEXT("function_gacha"),
			TEXT("function_inventory"), TEXT("function_team"), TEXT("function_character"), TEXT("function_zodiac")};
		for (int32 I = 0; I < 5; ++I)
		{
			Show(FName(FString(Tiles[I]) + TEXT("Tile")), HUD.UnlockedFeatures.Contains(Gates[I]));
			if (auto* W = WidgetTree->FindWidget(Tiles[I]))
			{
				W->SetIsEnabled(false);
			}
		}
		auto Resource = [&](const TCHAR* Prefix, float Current, int32 Max, bool Health) {
			const FString Key(Prefix);
			SetLabel(FName(Key + TEXT("Current")), FText::AsNumber(Current));
			SetLabel(
				FName(Key + TEXT("Max")), FText::Format(NSLOCTEXT("SCHud", "Maximum", "/ {0}"), FText::AsNumber(Max)));
			FString Pips;
			for (int32 I = 0; I < FMath::Min(Max, 32); ++I)
			{
				Pips += Current >= I + 1 ? (Health ? TEXT("●") : TEXT("◆"))
										 : Current > I
					? (Health ? TEXT("◐") : TEXT("◈"))
					: (Health ? TEXT("○") : TEXT("◇"));
			}
			SetLabel(FName(Key + TEXT("Pips")), FText::AsCultureInvariant(Pips));
		};
		Resource(TEXT("Health"), HUD.Health, HUD.MaxHealth, true);
		Resource(TEXT("Reserve"), HUD.ReservePoints, HUD.MaxReservePoints, false);
		SetLabel(TEXT("SelectedName"), FText::GetEmpty());
		for (int32 I = 0; I < 4; ++I)
		{
			const FName Key(FString::Printf(TEXT("PartyRow%d"), I));
			Show(FName(FString::Printf(TEXT("MemberCard%d"), I)), HUD.Members.IsValidIndex(I));
			if (!HUD.Members.IsValidIndex(I))
			{
				continue;
			}
			const auto& M = HUD.Members[I];
			FText Name = M.CharacterId == TEXT("CH_0003")
						 ? NSLOCTEXT("SCHud", "Yanlin", "岩鳞")
																   : M.CharacterId == TEXT("CH_0002")
																		 ? NSLOCTEXT("SCHud", "Panshou", "磐守")
																   : M.CharacterId == TEXT("CH_0001")
																		 ? NSLOCTEXT("SCHud", "Shanghen", "熵痕")
																   : M.CharacterId == TEXT("CH_0004")
																		 ? NSLOCTEXT("SCHud", "Lichequ", "砾砗磲")
																   : NSLOCTEXT("SCHud", "Member", "Party member");
			const FText Unknown = NSLOCTEXT("SCHud", "UnknownVital", "不可用");
			auto Ratio = [&Unknown](const TOptional<float>& Value, const TOptional<float>& Max) {
				if (!Value.IsSet() || !Max.IsSet() || !FMath::IsFinite(Value.GetValue()) ||
					!FMath::IsFinite(Max.GetValue()) || Max.GetValue() <= 0.f)
				{
					return Unknown;
				}
				return FText::AsPercent(FMath::Clamp(Value.GetValue() / Max.GetValue(), 0.f, 1.f));
			};
			SetLabel(
				Key,
				FText::Format(
					NSLOCTEXT("SCHud", "MemberVitals", "{0}  {1}  Lv.{2}   {3}\nHP {4}    {5} {6}"),
						FText::AsCultureInvariant(
							M.bActive ? TEXT("◆") : TEXT("◇")),
							Name,
							M.Level.IsSet() ? FText::AsNumber(M.Level.GetValue()) : Unknown,
							FText::AsNumber(I + 1),
							Ratio(M.HP, M.MaxHP),
							M.CharacterId == TEXT("CH_0004")
								? NSLOCTEXT("SCHud", "SpecialGauge", "特殊")
									  : NSLOCTEXT("SCHud", "UltimateGauge", "终结技"), Ratio(M.Gauge, M.MaxGauge)));
			if (auto* L = Cast<UTextBlock>(WidgetTree->FindWidget(Key)))
			{
				L->SetColorAndOpacity(M.bActive ? FLinearColor(.96f, .80f, .42f) : FLinearColor::White);
			}
			if (M.bActive)
			{
				SetLabel(TEXT("SelectedName"), Name);
				SetLabel(TEXT("SelectedInitial"), FText::FromString(Name.ToString().Left(1)));
			}
		}
		Show(TEXT("ReserveSkill"), !HUD.SelectedReserveSkill.IsNone());
	}
	for (const FSCGameplayControl& Control : Model->GetControls())
	{
		USCGameplayButton* Fixed = nullptr;
		switch (Control.Command.Intent)
		{
		case ESCGameplayIntent::CastReserve:
			Fixed = Cast<USCGameplayButton>(WidgetTree->FindWidget(TEXT("ReserveSkill")));
			if (!Fixed)
			{
				continue;
			}
			break;
		case ESCGameplayIntent::Interact:
			Fixed = Interact;
			break;
		case ESCGameplayIntent::OpenInventory:
			Fixed = Inventory;
			break;
		case ESCGameplayIntent::OpenParty:
			Fixed = Party;
			break;
		case ESCGameplayIntent::CancelAim:
		case ESCGameplayIntent::Back:
			Fixed = Back;
			break;
		default:
			break;
		}
		if (Fixed)
		{
			Fixed->Configure(Model, Control);
			Fixed->SetVisibility(ESlateVisibility::Visible);
			if (auto* Caption = Cast<UTextBlock>(Fixed->GetContent()))
			{
				Caption->SetText(Control.Label);
			}
			else if (bWorld)
			{
				if (auto* TileLabel =
						Cast<UTextBlock>(WidgetTree->FindWidget(FName(Fixed->GetName() + TEXT("Caption")))))
				{
					TileLabel->SetText(Control.Label);
				}
			}
			continue;
		}
		USCGameplayButton* Button = WidgetTree->ConstructWidget<USCGameplayButton>();
		Button->Configure(Model, Control);
		Button->AddChild(Text(Control.Label));
		USizeBox* HitArea = WidgetTree->ConstructWidget<USizeBox>();
		HitArea->SetMinDesiredHeight(48.f);
		HitArea->AddChild(Button);
		Body->AddChild(HitArea);
	}
}
