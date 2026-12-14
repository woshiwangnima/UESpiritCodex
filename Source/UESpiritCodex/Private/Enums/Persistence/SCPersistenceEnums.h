#pragma once

#include "CoreMinimal.h"

enum class ESCPersistenceError : uint8
{
	None,
	InvalidArgument,
	InvalidSlot,
	NotFound,
	PermissionDenied,
	InvalidTransaction,
	ConcurrentCommit,
	CorruptData,
	UnsupportedVersion,
	IntegrityMismatch,
	BlockTooLarge,
	IoRead,
	IoWrite,
	IoPublish
};
