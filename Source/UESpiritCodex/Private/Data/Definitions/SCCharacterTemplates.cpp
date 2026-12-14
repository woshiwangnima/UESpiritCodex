#include "Data/Definitions/SCProgressionDefinitions.h"
#include "Dom/JsonObject.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "Serialization/JsonSerializer.h"

const TMap<FString, FSCCharacterDefinition>& GetImportedCharacterTemplates()
{
	static const TMap<FString, FSCCharacterDefinition> Templates = []
	{
		const FString Path = FPaths::ProjectContentDir() / TEXT("SpiritCodex/Data/Definitions/Characters/Templates.json");
		FString Data;
		TSharedPtr<FJsonObject> Document;
		if (!FFileHelper::LoadFileToString(Data, *Path) || !FJsonSerializer::Deserialize(TJsonReaderFactory<>::Create(Data), Document) || !Document.IsValid())
		{
			UE_LOG(LogTemp, Fatal, TEXT("Missing or invalid imported character catalog: %s"), *Path);
		}
		TMap<FString, FSCCharacterDefinition> Result;
		for (const auto& Value : Document->GetArrayField(TEXT("characters")))
		{
			const auto& Object = Value->AsObject();
			FSCCharacterDefinition Row;
			Row.CharacterId = Object->GetStringField(TEXT("character_id"));
			Row.ExperienceCurveKey = Object->GetStringField(TEXT("exp_curve_key"));
			Row.MaxLevel = Object->GetIntegerField(TEXT("max_level"));
			auto ReadStats = [&](const TCHAR* Field, TMap<FString, double>& Stats)
			{
				for (const auto& Pair : Object->GetObjectField(Field)->Values)
				{
					Stats.Add(FString(*Pair.Key), Pair.Value->AsNumber());
				}
			};
			ReadStats(TEXT("base_stats"), Row.BaseStats);
			ReadStats(TEXT("stat_growth_per_level"), Row.GrowthPerLevel);
			ReadStats(TEXT("advanced_stats"), Row.AdvancedStats);
			Result.Add(Row.CharacterId, MoveTemp(Row));
		}
		return Result;
	}();
	return Templates;
}
