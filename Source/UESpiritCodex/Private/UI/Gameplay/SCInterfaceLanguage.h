#pragma once
#include "Internationalization/Internationalization.h"
#include "Internationalization/Culture.h"
#include "Internationalization/PolyglotTextData.h"
#include "Internationalization/TextLocalizationManager.h"
#include "Misc/ConfigCacheIni.h"

namespace SCInterfaceLanguage
{
	inline void Initialize()
	{
		struct FEntry
		{
			const TCHAR* Key;
			const TCHAR* Source;
			const TCHAR* Chinese;
		};
		const FEntry Entries[] = {{TEXT("Title"),
			TEXT("Spirit Codex"), TEXT("灵典")},
			{TEXT("New"),
				TEXT("New game"), TEXT("新的旅程")},
				{TEXT("Continue"),
					TEXT("Continue"), TEXT("继续旅程")},
					{TEXT("Party"),
						TEXT("Party"), TEXT("队伍")},
						{TEXT("Inventory"),
							TEXT("Inventory"), TEXT("背包")},
							{TEXT("Back"),
								TEXT("Back"), TEXT("返回")},
								{TEXT("Cancel"),
									TEXT("Cancel"), TEXT("取消")},
									{TEXT("Target"),
										TEXT("Target: {0}"), TEXT("目标：{0}")},
										{TEXT("Recruit"),
											TEXT("Recruit"), TEXT("招募")},
											{TEXT("Guard"),
												TEXT("Guard"), TEXT("防御")},
												{TEXT("Attack"),
													TEXT("Attack"), TEXT("攻击")},
													{TEXT("Stand"),
														TEXT("Stand up ({0}/9)"), TEXT("起身（{0}/9）")},
														{TEXT("Victory"),
															TEXT("Lookout defeated"), TEXT("已击败哨兵")},
															{TEXT("Balance"),
																TEXT("Credits: {0}"), TEXT("信用点：{0}")},
																{TEXT("Credits"),
																	TEXT("Credits"), TEXT("信用点")},
																	{TEXT("Battle"),
																		TEXT("Battle"), TEXT("战斗")},
																		{TEXT("Warp"),
																			TEXT("Standard warp (1 ticket)"),
																				TEXT("常规跃迁（消耗一张票）")},
																			{TEXT("PickLead"),
																				TEXT("Select party lead"),
																					TEXT("选择领队")},
																				{TEXT("Lead"),
																					TEXT("Lead"), TEXT("领队")},
																					{TEXT("Select"),
																						TEXT("Select"), TEXT("选择")},
																						{TEXT("Vitals"),
																							TEXT("HP {0}   Slime {1}   Earth {2}"),
																								TEXT("生命 {0}   史莱姆 {1}   地能 {2}")}};
		for (const FEntry& Entry : Entries)
		{
			FPolyglotTextData Data(
				ELocalizedTextSourceCategory::Game, TEXT("SCGameplay"), Entry.Key, Entry.Source, TEXT("en"));
			Data.AddLocalizedString(TEXT("zh-Hans"), Entry.Chinese);
			FTextLocalizationManager::Get().RegisterPolyglotTextData(Data);
		}
		FString Language;
		GConfig->GetString(TEXT("SpiritCodex.Interface"), TEXT("Language"), Language, GGameUserSettingsIni);
		FInternationalization::Get().SetCurrentLanguage(Language == TEXT("en") ? TEXT("en") : TEXT("zh-Hans"));
	}
	inline void Toggle()
	{
		auto& Intl = FInternationalization::Get();
		const FString Language = Intl.GetCurrentLanguage()->GetName() == TEXT("en") ? TEXT("zh-Hans") : TEXT("en");
		if (Intl.SetCurrentLanguage(Language))
		{
			GConfig->SetString(TEXT("SpiritCodex.Interface"), TEXT("Language"), *Language, GGameUserSettingsIni);
			GConfig->Flush(false, GGameUserSettingsIni);
		}
	}
} // namespace SCInterfaceLanguage
