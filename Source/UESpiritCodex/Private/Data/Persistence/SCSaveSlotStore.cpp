#include "SCSaveSlotStore.h"

#include "Misc/Paths.h"
#include "Misc/ScopeLock.h"

namespace
{
	const TCHAR* WorldBlockId = TEXT("world");
	const TCHAR* ResourcesBlockId = TEXT("resources");
	constexpr int32 MaxLabelLength = 1024;

	bool IsHexDigest(const FString& Digest)
	{
		if (Digest.Len() != 64)
		{
			return false;
		}
		for (const TCHAR Character : Digest)
		{
			const bool bIsHex =
				(Character >= TEXT('0') && Character <= TEXT('9')) ||
				 (Character >= TEXT('a') && Character <= TEXT('f')) ||
				  (Character >= TEXT('A') && Character <= TEXT('F'));
			if (!bIsHex)
			{
				return false;
			}
		}
		return true;
	}
} // namespace

FSCSaveSlotStore::FSCSaveSlotStore(FString InRootDirectory, TSharedRef<ISCPersistenceFileBackend> InBackend)
	: Backend(MoveTemp(InBackend))
{
	const bool bUncPath = InRootDirectory.StartsWith(TEXT("//")) || InRootDirectory.StartsWith(TEXT("\\\\"));
	FString FullPath = FPaths::ConvertRelativePathToFull(InRootDirectory);
	FPaths::NormalizeDirectoryName(FullPath);
	FPaths::RemoveDuplicateSlashes(FullPath);
	while (FullPath.Len() > 1 && FullPath.EndsWith(TEXT("/")))
	{
		FullPath.LeftChopInline(1);
	}
	RootDirectory = MoveTemp(FullPath);

	const bool bFilesystemRoot =
		RootDirectory ==
		TEXT("/") || (RootDirectory.Len() == 2 && RootDirectory.EndsWith(TEXT(":"))) ||
					 (RootDirectory.Len() == 3 && RootDirectory[1] == TEXT(':') && RootDirectory.EndsWith(TEXT("/")));
	if (RootDirectory.IsEmpty() || bUncPath || bFilesystemRoot || RootDirectory.Contains(TEXT("..")))
	{
		RootError = TEXT("Persistence root must be a non-root local directory; UNC and traversal paths are rejected");
	}
}

FString FSCSaveSlotStore::GetDefaultRootDirectory()
{
	return FPaths::ProjectSavedDir() / TEXT("Persistence") / TEXT("V1");
}

bool FSCSaveSlotStore::IsValid(FString& OutError) const
{
	OutError = RootError;
	return RootError.IsEmpty() && !RootDirectory.IsEmpty();
}

FString FSCSaveSlotStore::SlotDirectory(const FString& SlotId) const
{
	return RootDirectory / TEXT("Slots") / SlotId;
}

FString FSCSaveSlotStore::ManifestPath(const FString& SlotId, const int32 Bank) const
{
	return SlotDirectory(SlotId) / FString::Printf(TEXT("manifest.%d.scm"), Bank);
}

FString FSCSaveSlotStore::CommitDirectory(const FString& SlotId, const FGuid& CommitId) const
{
	return SlotDirectory(SlotId) / TEXT("Commits") / CommitId.ToString(EGuidFormats::Digits);
}

FString FSCSaveSlotStore::BlockPath(const FString& SlotId, const FGuid& CommitId, const FString& BlockId) const
{
	return CommitDirectory(SlotId, CommitId) / (BlockId + TEXT(".scb"));
}

FSCPersistenceResult FSCSaveSlotStore::MakeCommitFailure(
	const FString& SlotId, const ESCPersistenceError Error, const FString& Message) const
{
	FSCPersistenceResult Result = FSCPersistenceResult::Failure(Error, Message);
	Result.SlotId = SlotId;
	return Result;
}

ESCPersistenceError FSCSaveSlotStore::ValidateManifest(
	const FSCSaveManifest& Manifest, const FString& SlotId, const int32 Bank, FString& OutError) const
{
	if (Manifest.SlotId != SlotId || !SCPersistence::IsValidStableId(Manifest.WorldId) ||
		!Manifest.CommitId.IsValid() || Manifest.CommitSequence <= 0 || Manifest.CommitSequence % 2 != Bank ||
		Manifest.PreviousCommitId == Manifest.CommitId || Manifest.Label.Len() > MaxLabelLength ||
		(Manifest.Blocks.Num() != 2 && Manifest.Blocks.Num() != 3))
	{
		OutError = TEXT("Manifest identity, sequence, label, or block count is invalid");
		return ESCPersistenceError::CorruptData;
	}

	TSet<FString> SeenBlocks;
	for (const FSCBlockDescriptor& Block : Manifest.Blocks)
	{
		const int32 ExpectedVersion =
			Block.BlockId == WorldBlockId ? SCPersistence::WorldBlockVersion : SCPersistence::ResourceBlockVersion;
		if ((Block.BlockId != WorldBlockId && Block.BlockId != ResourcesBlockId &&
				 Block.BlockId != TEXT("adventure")) ||
			 SeenBlocks.Contains(Block.BlockId) || Block.Version != ExpectedVersion || Block.ByteCount <= 0 ||
			 Block.ByteCount > SCPersistence::MaxBlockBytes || !IsHexDigest(Block.Blake3))
		{
			OutError = TEXT("Manifest contains an unknown, duplicated, oversized, or badly versioned block");
			return Block.Version != ExpectedVersion ? ESCPersistenceError::UnsupportedVersion
													: ESCPersistenceError::CorruptData;
		}
		SeenBlocks.Add(Block.BlockId);
	}
	if (!SeenBlocks.Contains(WorldBlockId) || !SeenBlocks.Contains(ResourcesBlockId))
	{
		return ESCPersistenceError::CorruptData;
	}
	return ESCPersistenceError::None;
}

ESCPersistenceError FSCSaveSlotStore::FindManifests(
	const FString& SlotId, TArray<FManifestEntry>& OutEntries, FString& OutError) const
{
	OutEntries.Reset();
	bool bFoundFile = false;
	ESCPersistenceError FirstError = ESCPersistenceError::None;
	for (int32 Bank = 0; Bank < 2; ++Bank)
	{
		const FString Path = ManifestPath(SlotId, Bank);
		if (!Backend->FileExists(Path))
		{
			continue;
		}
		bFoundFile = true;

		TArray64<uint8> Bytes;
		FString Error;
		if (!Backend->ReadFile(Path, SCPersistence::MaxManifestBytes, Bytes, Error))
		{
			if (FirstError == ESCPersistenceError::None)
			{
				FirstError = ESCPersistenceError::IoRead;
				OutError = Error;
			}
			continue;
		}

		FManifestEntry Entry;
		Entry.Bank = Bank;
		const ESCPersistenceError DecodeError = SCPersistenceCodec::DecodeManifest(Bytes, Entry.Manifest, Error);
		const ESCPersistenceError ValidationError = DecodeError == ESCPersistenceError::None
														? ValidateManifest(Entry.Manifest, SlotId, Bank, Error)
														: DecodeError;
		if (ValidationError == ESCPersistenceError::UnsupportedVersion)
		{
			// Ignoring this bank could let the next publish replace an archive we cannot interpret.
			OutError = Error;
			return ValidationError;
		}
		if (ValidationError != ESCPersistenceError::None)
		{
			if (FirstError == ESCPersistenceError::None)
			{
				FirstError = ESCPersistenceError::CorruptData;
				OutError = Error;
			}
			continue;
		}
		OutEntries.Add(MoveTemp(Entry));
	}

	OutEntries.Sort([](const FManifestEntry& Left, const FManifestEntry& Right) {
		return Left.Manifest.CommitSequence > Right.Manifest.CommitSequence;
	});
	return OutEntries.IsEmpty() && bFoundFile
			   ? (FirstError == ESCPersistenceError::None ? ESCPersistenceError::CorruptData : FirstError)
			   : ESCPersistenceError::None;
}

FSCSaveSlotMetadata FSCSaveSlotStore::ToMetadata(const FSCSaveManifest& Manifest) const
{
	FSCSaveSlotMetadata Metadata;
	Metadata.SlotId = Manifest.SlotId;
	Metadata.WorldId = Manifest.WorldId;
	Metadata.CommitId = Manifest.CommitId;
	Metadata.PreviousCommitId = Manifest.PreviousCommitId;
	Metadata.CommitSequence = Manifest.CommitSequence;
	Metadata.SchemaVersion = SCPersistence::SaveSchemaVersion;
	Metadata.Label = Manifest.Label;
	Metadata.UtcTimestamp = Manifest.UtcTimestamp;
	for (const FSCBlockDescriptor& Block : Manifest.Blocks)
	{
		Metadata.BlockVersions.Add(Block.BlockId, Block.Version);
	}
	return Metadata;
}

FSCPersistenceResult FSCSaveSlotStore::ReadMetadataUnlocked(const FString& SlotId)
{
	if (!RootError.IsEmpty())
	{
		return MakeCommitFailure(SlotId, ESCPersistenceError::InvalidArgument, RootError);
	}
	if (!SCPersistence::IsValidSlotId(SlotId))
	{
		return MakeCommitFailure(SlotId, ESCPersistenceError::InvalidSlot, TEXT("Invalid slot ID"));
	}

	TArray<FManifestEntry> Entries;
	FString Error;
	const ESCPersistenceError FindError = FindManifests(SlotId, Entries, Error);
	if (FindError != ESCPersistenceError::None)
	{
		return MakeCommitFailure(SlotId, FindError, Error);
	}
	if (Entries.IsEmpty())
	{
		return MakeCommitFailure(SlotId, ESCPersistenceError::NotFound, TEXT("Slot has no published manifest"));
	}

	FSCPersistenceResult Result = FSCPersistenceResult::Success();
	Result.SlotId = SlotId;
	Result.CommitId = Entries[0].Manifest.CommitId;
	Result.CommitSequence = Entries[0].Manifest.CommitSequence;
	Result.Metadata = ToMetadata(Entries[0].Manifest);
	return Result;
}

FSCPersistenceResult FSCSaveSlotStore::ReadMetadata(const FString& SlotId)
{
	FScopeLock Lock(&Mutex);
	return ReadMetadataUnlocked(SlotId);
}

FSCPersistenceResult FSCSaveSlotStore::ReadCommit(const FManifestEntry& Entry, const bool bUsedLastGood) const
{
	const FSCSaveManifest& Manifest = Entry.Manifest;
	FSCPersistentSnapshot Candidate;
	for (const FSCBlockDescriptor& Block : Manifest.Blocks)
	{
		TArray64<uint8> Bytes;
		FString Error;
		if (!Backend->ReadFile(
				BlockPath(Manifest.SlotId, Manifest.CommitId, Block.BlockId),
				SCPersistence::MaxBlockBytes,
				Bytes,
				Error))
		{
			return MakeCommitFailure(Manifest.SlotId, ESCPersistenceError::IoRead, Error);
		}
		if (Bytes.Num() != Block.ByteCount)
		{
			return MakeCommitFailure(
				Manifest.SlotId,
				ESCPersistenceError::IntegrityMismatch,
				FString::Printf(TEXT("Block %s size does not match its manifest"), *Block.BlockId));
		}
		const FString ActualHash = SCPersistenceCodec::HashBytes(Bytes);
		if (ActualHash.IsEmpty() || !ActualHash.Equals(Block.Blake3, ESearchCase::IgnoreCase))
		{
			return MakeCommitFailure(
				Manifest.SlotId,
				ESCPersistenceError::IntegrityMismatch,
				FString::Printf(TEXT("Block %s BLAKE3 does not match its manifest"), *Block.BlockId));
		}

		const ESCPersistenceError DecodeError =
			Block.BlockId == WorldBlockId
				? SCPersistenceCodec::DecodeWorld(Bytes, Candidate.World, Error)
									   : Block.BlockId == TEXT("adventure")
															  ? SCPersistenceCodec::DecodeAdventure(Bytes, Candidate.Adventure, Error)
									   : SCPersistenceCodec::DecodeResources(Bytes, Candidate.Resources, Error);
		if (DecodeError != ESCPersistenceError::None)
		{
			return MakeCommitFailure(
				Manifest.SlotId,
				DecodeError == ESCPersistenceError::UnsupportedVersion ? DecodeError : ESCPersistenceError::CorruptData,
				FString::Printf(TEXT("Cannot decode block %s: %s"), *Block.BlockId, *Error));
		}
	}
	if (Candidate.World.WorldId != Manifest.WorldId)
	{
		return MakeCommitFailure(
			Manifest.SlotId,
			ESCPersistenceError::IntegrityMismatch,
			TEXT("Manifest WorldId does not match the world block"));
	}

	FSCPersistenceResult Result = FSCPersistenceResult::Success();
	Result.SlotId = Manifest.SlotId;
	Result.CommitId = Manifest.CommitId;
	Result.CommitSequence = Manifest.CommitSequence;
	Result.bUsedLastGood = bUsedLastGood;
	Result.Snapshot = MoveTemp(Candidate);
	Result.Metadata = ToMetadata(Manifest);
	return Result;
}

FSCPersistenceResult FSCSaveSlotStore::ReadCommitted(const FString& SlotId)
{
	FScopeLock Lock(&Mutex);
	if (!RootError.IsEmpty())
	{
		return MakeCommitFailure(SlotId, ESCPersistenceError::InvalidArgument, RootError);
	}
	if (!SCPersistence::IsValidSlotId(SlotId))
	{
		return MakeCommitFailure(SlotId, ESCPersistenceError::InvalidSlot, TEXT("Invalid slot ID"));
	}

	TArray<FManifestEntry> Entries;
	FString Error;
	const ESCPersistenceError FindError = FindManifests(SlotId, Entries, Error);
	if (FindError != ESCPersistenceError::None)
	{
		return MakeCommitFailure(SlotId, FindError, Error);
	}
	if (Entries.IsEmpty())
	{
		return MakeCommitFailure(SlotId, ESCPersistenceError::NotFound, TEXT("Slot has no published manifest"));
	}

	FSCPersistenceResult FirstFailure;
	for (int32 Index = 0; Index < Entries.Num(); ++Index)
	{
		FSCPersistenceResult Result = ReadCommit(Entries[Index], Index > 0);
		if (Result.bIsSuccess)
		{
			return Result;
		}
		if (Index == 0)
		{
			FirstFailure = MoveTemp(Result);
		}
	}
	return FirstFailure;
}

bool FSCSaveSlotStore::ListSlots(TArray<FSCSaveSlotMetadata>& OutMetadata, FString& OutError)
{
	FScopeLock Lock(&Mutex);
	OutMetadata.Reset();
	OutError.Reset();
	if (!RootError.IsEmpty())
	{
		OutError = RootError;
		return false;
	}

	TArray<FString> SlotIds;
	if (!Backend->ListDirectories(RootDirectory / TEXT("Slots"), SlotIds, OutError))
	{
		return false;
	}
	for (const FString& SlotId : SlotIds)
	{
		if (!SCPersistence::IsValidSlotId(SlotId))
		{
			continue;
		}
		FSCPersistenceResult Result = ReadMetadataUnlocked(SlotId);
		if (Result.bIsSuccess && Result.Metadata.IsSet())
		{
			OutMetadata.Add(Result.Metadata.GetValue());
		}
	}
	OutMetadata.Sort(
		[](const FSCSaveSlotMetadata& Left, const FSCSaveSlotMetadata& Right) { return Left.SlotId < Right.SlotId; });
	return true;
}

FSCPersistenceResult FSCSaveSlotStore::PublishSnapshot(
	const FString& SlotId,
	const FSCPersistentSnapshot& Snapshot,
	const FString& Label,
	const FGuid& ExpectedBaseCommitId,
	const FGuid& NewCommitId)
{
	if (!RootError.IsEmpty())
	{
		return MakeCommitFailure(SlotId, ESCPersistenceError::InvalidArgument, RootError);
	}
	if (!SCPersistence::IsValidSlotId(SlotId))
	{
		return MakeCommitFailure(SlotId, ESCPersistenceError::InvalidSlot, TEXT("Invalid slot ID"));
	}
	if (!NewCommitId.IsValid() || Label.Len() > MaxLabelLength)
	{
		return MakeCommitFailure(
			SlotId,
			ESCPersistenceError::InvalidArgument,
			TEXT("A valid commit ID and a label of at most 1024 characters are required"));
	}

	FString Error;
	const ESCPersistenceError ValidationError = SCPersistenceCodec::ValidateSnapshot(Snapshot, Error);
	if (ValidationError != ESCPersistenceError::None)
	{
		return MakeCommitFailure(SlotId, ValidationError, Error);
	}

	TArray64<uint8> WorldBytes;
	TArray64<uint8> ResourceBytes;
	ESCPersistenceError EncodeError = SCPersistenceCodec::EncodeWorld(Snapshot.World, WorldBytes, Error);
	if (EncodeError == ESCPersistenceError::None)
	{
		EncodeError = SCPersistenceCodec::EncodeResources(Snapshot.Resources, ResourceBytes, Error);
	}
	if (EncodeError != ESCPersistenceError::None)
	{
		return MakeCommitFailure(SlotId, EncodeError, Error);
	}
	if (WorldBytes.Num() > SCPersistence::MaxBlockBytes || ResourceBytes.Num() > SCPersistence::MaxBlockBytes)
	{
		return MakeCommitFailure(
			SlotId, ESCPersistenceError::BlockTooLarge, TEXT("A persistence block exceeds the 16 MiB limit"));
	}

	FScopeLock Lock(&Mutex);
	TArray<FManifestEntry> Entries;
	const ESCPersistenceError FindError = FindManifests(SlotId, Entries, Error);
	if (FindError != ESCPersistenceError::None)
	{
		return MakeCommitFailure(SlotId, FindError, Error);
	}
	const FGuid CurrentCommitId = Entries.IsEmpty() ? FGuid() : Entries[0].Manifest.CommitId;
	if (CurrentCommitId != ExpectedBaseCommitId || NewCommitId == CurrentCommitId)
	{
		return MakeCommitFailure(
			SlotId,
			ESCPersistenceError::ConcurrentCommit,
			TEXT("The candidate base commit no longer matches the slot head"));
	}

	int64 NextSequence = 1;
	if (!Entries.IsEmpty() && !SCPersistence::TryAddInt64(Entries[0].Manifest.CommitSequence, 1, NextSequence))
	{
		return MakeCommitFailure(SlotId, ESCPersistenceError::InvalidArgument, TEXT("Commit sequence overflow"));
	}

	const FString CandidateDirectory = CommitDirectory(SlotId, NewCommitId);
	if (!Backend->MakeDirectory(CandidateDirectory, Error))
	{
		return MakeCommitFailure(SlotId, ESCPersistenceError::IoWrite, Error);
	}
	if (!Backend->WriteFileAtomically(BlockPath(SlotId, NewCommitId, WorldBlockId), WorldBytes, Error))
	{
		return MakeCommitFailure(SlotId, ESCPersistenceError::IoWrite, Error);
	}
	if (!Backend->WriteFileAtomically(BlockPath(SlotId, NewCommitId, ResourcesBlockId), ResourceBytes, Error))
	{
		return MakeCommitFailure(SlotId, ESCPersistenceError::IoWrite, Error);
	}

	FSCSaveManifest Manifest;
	Manifest.SlotId = SlotId;
	Manifest.WorldId = Snapshot.World.WorldId;
	Manifest.CommitId = NewCommitId;
	Manifest.PreviousCommitId = CurrentCommitId;
	Manifest.CommitSequence = NextSequence;
	Manifest.Label = Label;
	Manifest.UtcTimestamp = FDateTime::UtcNow();
	Manifest.Blocks = {
		{WorldBlockId, SCPersistence::WorldBlockVersion, WorldBytes.Num(), SCPersistenceCodec::HashBytes(WorldBytes)},
		{ResourcesBlockId,
		 SCPersistence::ResourceBlockVersion,
		 ResourceBytes.Num(),
		 SCPersistenceCodec::HashBytes(ResourceBytes)}};

	if (Snapshot.Adventure.IsSet())
	{
		TArray64<uint8> Bytes;
		EncodeError = SCPersistenceCodec::EncodeAdventure(Snapshot.Adventure.GetValue(), Bytes, Error);
		if (EncodeError != ESCPersistenceError::None)
		{
			return MakeCommitFailure(SlotId, EncodeError, Error);
		}
		if (!Backend->WriteFileAtomically(BlockPath(SlotId, NewCommitId, TEXT("adventure")), Bytes, Error))
		{
			return MakeCommitFailure(SlotId, ESCPersistenceError::IoWrite, Error);
		}
		Manifest.Blocks.Add({TEXT("adventure"), 1, Bytes.Num(), SCPersistenceCodec::HashBytes(Bytes)});
	}

	TArray64<uint8> ManifestBytes;
	EncodeError = SCPersistenceCodec::EncodeManifest(Manifest, ManifestBytes, Error);
	if (EncodeError != ESCPersistenceError::None || ManifestBytes.Num() > SCPersistence::MaxManifestBytes ||
		Manifest.Blocks[0].Blake3.IsEmpty() || Manifest.Blocks[1].Blake3.IsEmpty())
	{
		return MakeCommitFailure(SlotId, ESCPersistenceError::IoPublish, TEXT("Cannot encode a bounded save manifest"));
	}
	// Publication is deliberately the final write. All earlier files are unreferenced candidates.
	if (!Backend->WriteFileAtomically(ManifestPath(SlotId, static_cast<int32>(NextSequence % 2)), ManifestBytes, Error))
	{
		return MakeCommitFailure(SlotId, ESCPersistenceError::IoPublish, Error);
	}

	FSCPersistenceResult Result = FSCPersistenceResult::Success();
	Result.SlotId = SlotId;
	Result.CommitId = NewCommitId;
	Result.CommitSequence = NextSequence;
	Result.Metadata = ToMetadata(Manifest);
	CleanupUnreferencedCommits(SlotId, Manifest);
	return Result;
}

void FSCSaveSlotStore::CleanupUnreferencedCommits(const FString& SlotId, const FSCSaveManifest& PublishedManifest)
{
	TArray<FString> DirectoryNames;
	FString IgnoredError;
	const FString CommitsPath = SlotDirectory(SlotId) / TEXT("Commits");
	if (!Backend->ListDirectories(CommitsPath, DirectoryNames, IgnoredError))
	{
		return;
	}

	const FString CurrentName = PublishedManifest.CommitId.ToString(EGuidFormats::Digits);
	const FString PreviousName = PublishedManifest.PreviousCommitId.ToString(EGuidFormats::Digits);
	for (const FString& Name : DirectoryNames)
	{
		if (Name != CurrentName && (PublishedManifest.PreviousCommitId.IsValid() && Name != PreviousName ||
									!PublishedManifest.PreviousCommitId.IsValid()))
		{
			Backend->DeleteDirectory(CommitsPath / Name, IgnoredError);
		}
	}
}
