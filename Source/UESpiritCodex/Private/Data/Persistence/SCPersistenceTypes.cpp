#include "SCPersistenceTypes.h"

FSCPersistenceResult FSCPersistenceResult::Success()
{
	FSCPersistenceResult Result;
	Result.bIsSuccess = true;
	return Result;
}

FSCPersistenceResult FSCPersistenceResult::Failure(ESCPersistenceError InError, const FString& InMessage)
{
	FSCPersistenceResult Result;
	Result.Error = InError;
	Result.Message = InMessage;
	return Result;
}

namespace
{
	bool IsAsciiAlphaNumeric(const TCHAR Character)
	{
		return (
			Character >= TEXT('a') && Character <= TEXT('z')) || (Character >= TEXT('A') && Character <= TEXT('Z')) ||
																  (Character >= TEXT('0') && Character <= TEXT('9'));
	}

	bool IsValidId(const FString& Id, const bool bAllowCommandSeparators)
	{
		const int32 MaximumLength = bAllowCommandSeparators ? 128 : 64;
		if (Id.IsEmpty() || Id.Len() > MaximumLength)
		{
			return false;
		}

		for (const TCHAR Character : Id)
		{
			if (IsAsciiAlphaNumeric(Character) || Character == TEXT('_') || Character == TEXT('-'))
			{
				continue;
			}
			if (bAllowCommandSeparators && (Character == TEXT('.') || Character == TEXT(':')))
			{
				continue;
			}
			return false;
		}
		return true;
	}
} // namespace

bool SCPersistence::IsValidSlotId(const FString& SlotId)
{
	return IsValidId(SlotId, false);
}

bool SCPersistence::IsValidStableId(const FString& Id)
{
	return IsValidId(Id, true) && Id != TEXT(".") && Id != TEXT("..");
}

bool SCPersistence::IsValidCommandId(const FString& CommandId)
{
	return IsValidStableId(CommandId) && CommandId.Contains(TEXT("."));
}

bool SCPersistence::TryAddInt64(const int64 Left, const int64 Right, int64& OutValue)
{
	if ((Right > 0 && Left > TNumericLimits<int64>::Max() - Right) ||
		(Right < 0 && Left < TNumericLimits<int64>::Lowest() - Right))
	{
		return false;
	}
	OutValue = Left + Right;
	return true;
}
