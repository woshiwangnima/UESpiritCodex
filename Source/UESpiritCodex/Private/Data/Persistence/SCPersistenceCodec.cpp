#include "SCPersistenceCodec.h"

#include "Hash/Blake3.h"
#include "HAL/UnrealMemory.h"
#include "Math/UnrealMathUtility.h"
#include "Misc/Guid.h"

#include <type_traits>

namespace
{
	constexpr uint32 BlockMagic = 0x31424353; // "SCB1" in the native little-endian envelope.
	constexpr uint32 WorldKind = 1;
	constexpr uint32 ResourcesKind = 2;
	constexpr uint32 ManifestKind = 3;
	constexpr int32 MaxStringBytes = 16 * 1024;
	constexpr int32 MaxCollectionCount = 100000;
	constexpr int32 MaxChangesPerReceipt = 64;

	class FSCBinaryWriter
	{
	  public:
		template <typename T> bool WritePod(const T& Value)
		{
			static_assert(std::is_trivially_copyable<T>::value, "Persistence scalars must be trivially copyable");
			const int64 Offset = Bytes.Num();
			Bytes.SetNumUninitialized(Offset + sizeof(T));
			FMemory::Memcpy(Bytes.GetData() + Offset, &Value, sizeof(T));
			return true;
		}

		bool WriteString(const FString& Value)
		{
			const FTCHARToUTF8 Converted(*Value);
			if (Converted.Length() < 0 || Converted.Length() > MaxStringBytes)
			{
				return false;
			}
			WritePod(static_cast<int32>(Converted.Length()));
			if (Converted.Length() > 0)
			{
				const int64 Offset = Bytes.Num();
				Bytes.SetNumUninitialized(Offset + Converted.Length());
				FMemory::Memcpy(Bytes.GetData() + Offset, Converted.Get(), Converted.Length());
			}
			return true;
		}

		bool WriteGuid(const FGuid& Value)
		{
			WritePod(Value.A);
			WritePod(Value.B);
			WritePod(Value.C);
			return WritePod(Value.D);
		}

		TArray64<uint8> Bytes;
	};

	class FSCBinaryReader
	{
	  public:
		explicit FSCBinaryReader(const TArray64<uint8>& InBytes) : Bytes(InBytes)
		{
		}

		template <typename T> bool ReadPod(T& OutValue)
		{
			static_assert(std::is_trivially_copyable<T>::value, "Persistence scalars must be trivially copyable");
			if (!CanRead(sizeof(T)))
			{
				return false;
			}
			FMemory::Memcpy(&OutValue, Bytes.GetData() + Position, sizeof(T));
			Position += sizeof(T);
			return true;
		}

		bool ReadString(FString& OutValue)
		{
			int32 Length = 0;
			if (!ReadPod(Length) || Length < 0 || Length > MaxStringBytes || !CanRead(Length))
			{
				return false;
			}
			if (Length == 0)
			{
				OutValue.Reset();
				return true;
			}
			const FUTF8ToTCHAR Converted(reinterpret_cast<const ANSICHAR*>(Bytes.GetData() + Position), Length);
			OutValue = FString(Converted.Length(), Converted.Get());
			Position += Length;
			return true;
		}

		bool ReadGuid(FGuid& OutValue)
		{
			return ReadPod(OutValue.A) && ReadPod(OutValue.B) && ReadPod(OutValue.C) && ReadPod(OutValue.D);
		}

		bool ReadCount(int32& OutCount, const int32 Maximum = MaxCollectionCount)
		{
			return ReadPod(OutCount) && OutCount >= 0 && OutCount <= Maximum;
		}

		bool IsAtEnd() const
		{
			return Position == Bytes.Num();
		}

	  private:
		bool CanRead(const int64 Count) const
		{
			return Count >= 0 && Position >= 0 && Position <= Bytes.Num() && Count <= Bytes.Num() - Position;
		}

		const TArray64<uint8>& Bytes;
		int64 Position = 0;
	};

	ESCPersistenceError ReadEnvelope(
		FSCBinaryReader& Reader, const uint32 ExpectedKind, const int32 ExpectedVersion, FString& OutError)
	{
		uint32 Magic = 0;
		uint32 Kind = 0;
		int32 Version = 0;
		if (!Reader.ReadPod(Magic) || !Reader.ReadPod(Kind) || !Reader.ReadPod(Version) || Magic != BlockMagic ||
			Kind != ExpectedKind)
		{
			OutError = TEXT("Invalid or truncated native persistence envelope");
			return ESCPersistenceError::CorruptData;
		}
		if (Version != ExpectedVersion)
		{
			OutError = FString::Printf(TEXT("Unsupported block version %d (expected %d)"), Version, ExpectedVersion);
			return ESCPersistenceError::UnsupportedVersion;
		}
		return ESCPersistenceError::None;
	}

	ESCPersistenceError FinishRead(const FSCBinaryReader& Reader, FString& OutError)
	{
		if (!Reader.IsAtEnd())
		{
			OutError = TEXT("Truncated fields or trailing bytes in persistence block");
			return ESCPersistenceError::CorruptData;
		}
		return ESCPersistenceError::None;
	}

	ESCPersistenceError Invalid(FString& OutError, const FString& Message)
	{
		OutError = Message;
		return ESCPersistenceError::InvalidArgument;
	}

	FString CompositeMonsterKey(const FSCMonsterCooldown& Cooldown)
	{
		return FString::Printf(TEXT("%d:%s%s"), Cooldown.RoomId.Len(), *Cooldown.RoomId, *Cooldown.InstanceId);
	}

	ESCPersistenceError ValidateWorld(const FSCPersistentWorldState& World, FString& OutError)
	{
		if (!SCPersistence::IsValidStableId(World.WorldId))
		{
			return Invalid(OutError, TEXT("WorldId is empty, too long, or contains unsupported characters"));
		}
		if (World.TotalMinutes < 0 || !FMath::IsFinite(World.PartialMinutes) || World.PartialMinutes < 0.0 ||
			World.PartialMinutes >= 1.0)
		{
			return Invalid(OutError, TEXT("World minutes must be non-negative and PartialMinutes must be in [0, 1)"));
		}
		if (World.ActivatedAnchorIds.Num() > MaxCollectionCount || World.MonsterCooldowns.Num() > MaxCollectionCount)
		{
			return Invalid(OutError, TEXT("World collection exceeds its persistence limit"));
		}
		for (const FString& AnchorId : World.ActivatedAnchorIds)
		{
			if (!SCPersistence::IsValidStableId(AnchorId))
			{
				return Invalid(OutError, TEXT("Invalid stable anchor ID"));
			}
		}

		TSet<FString> UniqueMonsters;
		for (const FSCMonsterCooldown& Cooldown : World.MonsterCooldowns)
		{
			if (!SCPersistence::IsValidStableId(Cooldown.RoomId) ||
				!SCPersistence::IsValidStableId(Cooldown.InstanceId) || !FMath::IsFinite(Cooldown.RemainingSeconds) ||
				Cooldown.RemainingSeconds <= 0.0)
			{
				return Invalid(OutError, TEXT("Monster cooldown has an invalid stable ID or remaining seconds"));
			}
			if (UniqueMonsters.Contains(CompositeMonsterKey(Cooldown)))
			{
				return Invalid(OutError, TEXT("Duplicate room/instance monster cooldown"));
			}
			UniqueMonsters.Add(CompositeMonsterKey(Cooldown));
		}
		return ESCPersistenceError::None;
	}

	ESCPersistenceError ValidateReceipt(const FSCResourceReceipt& Receipt, FString& OutError)
	{
		if (!Receipt.TransactionId.IsValid() || !Receipt.CommitId.IsValid() || Receipt.BaseCommitSequence < 0 ||
			Receipt.CommitSequence <= Receipt.BaseCommitSequence ||
			!SCPersistence::IsValidCommandId(Receipt.CommandId) ||
			!SCPersistence::IsValidStableId(Receipt.OperatorId) || Receipt.Reason.Len() > 1024 ||
			Receipt.Changes.IsEmpty() || Receipt.Changes.Num() > MaxChangesPerReceipt)
		{
			return Invalid(OutError, TEXT("Resource receipt has invalid identity, sequence, command, or changes"));
		}

		TSet<FString> ResourceIds;
		for (const FSCResourceChange& Change : Receipt.Changes)
		{
			int64 ExpectedAfter = 0;
			if (!SCPersistence::IsValidStableId(Change.ResourceId) || ResourceIds.Contains(Change.ResourceId) ||
				Change.Delta == 0 || Change.Before < 0 || Change.After < 0 ||
				!SCPersistence::TryAddInt64(Change.Before, Change.Delta, ExpectedAfter) ||
				ExpectedAfter != Change.After)
			{
				return Invalid(
					OutError, TEXT("Resource receipt change is duplicated, overflowing, negative, or inconsistent"));
			}
			ResourceIds.Add(Change.ResourceId);
		}
		return ESCPersistenceError::None;
	}

	ESCPersistenceError ValidateResources(const FSCResourceLedger& Resources, FString& OutError)
	{
		if (Resources.Balances.Num() > MaxCollectionCount || Resources.Receipts.Num() > MaxCollectionCount)
		{
			return Invalid(OutError, TEXT("Resource collection exceeds its persistence limit"));
		}
		for (const TPair<FString, int64>& Balance : Resources.Balances)
		{
			if (!SCPersistence::IsValidStableId(Balance.Key) || Balance.Value < 0)
			{
				return Invalid(OutError, TEXT("Resource balance has an invalid ID or negative value"));
			}
		}

		TSet<FGuid> TransactionIds;
		for (const FSCResourceReceipt& Receipt : Resources.Receipts)
		{
			const ESCPersistenceError Error = ValidateReceipt(Receipt, OutError);
			if (Error != ESCPersistenceError::None)
			{
				return Error;
			}
			if (TransactionIds.Contains(Receipt.TransactionId))
			{
				return Invalid(OutError, TEXT("Duplicate resource transaction ID in ledger"));
			}
			TransactionIds.Add(Receipt.TransactionId);
		}
		return ESCPersistenceError::None;
	}

	ESCPersistenceError EncodeHeader(FSCBinaryWriter& Writer, const uint32 Kind, const int32 Version)
	{
		Writer.WritePod(BlockMagic);
		Writer.WritePod(Kind);
		Writer.WritePod(Version);
		return ESCPersistenceError::None;
	}

	ESCPersistenceError EncodeWorldBody(
		const FSCPersistentWorldState& World, TArray64<uint8>& OutBytes, FString& OutError)
	{
		const ESCPersistenceError Validation = ValidateWorld(World, OutError);
		if (Validation != ESCPersistenceError::None)
		{
			return Validation;
		}

		FSCBinaryWriter Writer;
		EncodeHeader(Writer, WorldKind, SCPersistence::WorldBlockVersion);
		Writer.WriteString(World.WorldId);
		Writer.WritePod(World.TotalMinutes);
		Writer.WritePod(World.PartialMinutes);

		TArray<FString> Anchors = World.ActivatedAnchorIds.Array();
		Anchors.Sort();
		Writer.WritePod(static_cast<int32>(Anchors.Num()));
		for (const FString& Anchor : Anchors)
		{
			Writer.WriteString(Anchor);
		}

		TArray<FSCMonsterCooldown> Cooldowns = World.MonsterCooldowns;
		Cooldowns.Sort([](const FSCMonsterCooldown& Left, const FSCMonsterCooldown& Right) {
			return Left.RoomId == Right.RoomId ? Left.InstanceId < Right.InstanceId : Left.RoomId < Right.RoomId;
		});
		Writer.WritePod(static_cast<int32>(Cooldowns.Num()));
		for (const FSCMonsterCooldown& Cooldown : Cooldowns)
		{
			Writer.WriteString(Cooldown.RoomId);
			Writer.WriteString(Cooldown.InstanceId);
			Writer.WritePod(Cooldown.RemainingSeconds);
		}
		OutBytes = MoveTemp(Writer.Bytes);
		return ESCPersistenceError::None;
	}

	ESCPersistenceError EncodeResourcesBody(
		const FSCResourceLedger& Resources, TArray64<uint8>& OutBytes, FString& OutError)
	{
		const ESCPersistenceError Validation = ValidateResources(Resources, OutError);
		if (Validation != ESCPersistenceError::None)
		{
			return Validation;
		}

		FSCBinaryWriter Writer;
		EncodeHeader(Writer, ResourcesKind, SCPersistence::ResourceBlockVersion);
		TArray<FString> ResourceIds;
		Resources.Balances.GetKeys(ResourceIds);
		ResourceIds.Sort();
		Writer.WritePod(static_cast<int32>(ResourceIds.Num()));
		for (const FString& ResourceId : ResourceIds)
		{
			Writer.WriteString(ResourceId);
			Writer.WritePod(Resources.Balances[ResourceId]);
		}

		Writer.WritePod(static_cast<int32>(Resources.Receipts.Num()));
		for (const FSCResourceReceipt& Receipt : Resources.Receipts)
		{
			Writer.WriteGuid(Receipt.TransactionId);
			Writer.WriteGuid(Receipt.CommitId);
			Writer.WriteGuid(Receipt.BaseCommitId);
			Writer.WritePod(Receipt.BaseCommitSequence);
			Writer.WritePod(Receipt.CommitSequence);
			Writer.WriteString(Receipt.CommandId);
			Writer.WriteString(Receipt.OperatorId);
			Writer.WriteString(Receipt.Reason);
			Writer.WritePod(static_cast<int32>(Receipt.Changes.Num()));
			for (const FSCResourceChange& Change : Receipt.Changes)
			{
				Writer.WriteString(Change.ResourceId);
				Writer.WritePod(Change.Before);
				Writer.WritePod(Change.Delta);
				Writer.WritePod(Change.After);
			}
		}
		OutBytes = MoveTemp(Writer.Bytes);
		return ESCPersistenceError::None;
	}
} // namespace

ESCPersistenceError SCPersistenceCodec::ValidateSnapshot(const FSCPersistentSnapshot& Snapshot, FString& OutError)
{
	const ESCPersistenceError WorldError = ValidateWorld(Snapshot.World, OutError);
	return WorldError != ESCPersistenceError::None ? WorldError : ValidateResources(Snapshot.Resources, OutError);
}

ESCPersistenceError SCPersistenceCodec::EncodeWorld(
	const FSCPersistentWorldState& World, TArray64<uint8>& OutBytes, FString& OutError)
{
	return EncodeWorldBody(World, OutBytes, OutError);
}

ESCPersistenceError SCPersistenceCodec::DecodeWorld(
	const TArray64<uint8>& Bytes, FSCPersistentWorldState& OutWorld, FString& OutError)
{
	FSCBinaryReader Reader(Bytes);
	const ESCPersistenceError EnvelopeError =
		ReadEnvelope(Reader, WorldKind, SCPersistence::WorldBlockVersion, OutError);
	if (EnvelopeError != ESCPersistenceError::None)
	{
		return EnvelopeError;
	}

	FSCPersistentWorldState Candidate;
	int32 AnchorCount = 0;
	int32 CooldownCount = 0;
	if (!Reader.ReadString(Candidate.WorldId) || !Reader.ReadPod(Candidate.TotalMinutes) ||
		!Reader.ReadPod(Candidate.PartialMinutes) || !Reader.ReadCount(AnchorCount))
	{
		return Invalid(OutError, TEXT("Truncated world header"));
	}
	for (int32 Index = 0; Index < AnchorCount; ++Index)
	{
		FString Anchor;
		if (!Reader.ReadString(Anchor))
		{
			return Invalid(OutError, TEXT("Truncated anchor ID"));
		}
		if (Candidate.ActivatedAnchorIds.Contains(Anchor))
		{
			return Invalid(OutError, TEXT("Duplicate anchor ID in world block"));
		}
		Candidate.ActivatedAnchorIds.Add(Anchor);
	}
	if (!Reader.ReadCount(CooldownCount))
	{
		return Invalid(OutError, TEXT("Invalid monster cooldown count"));
	}
	Candidate.MonsterCooldowns.Reserve(CooldownCount);
	for (int32 Index = 0; Index < CooldownCount; ++Index)
	{
		FSCMonsterCooldown& Cooldown = Candidate.MonsterCooldowns.AddDefaulted_GetRef();
		if (!Reader.ReadString(Cooldown.RoomId) || !Reader.ReadString(Cooldown.InstanceId) ||
			!Reader.ReadPod(Cooldown.RemainingSeconds))
		{
			return Invalid(OutError, TEXT("Truncated monster cooldown"));
		}
	}
	const ESCPersistenceError FinishError = FinishRead(Reader, OutError);
	if (FinishError != ESCPersistenceError::None)
	{
		return FinishError;
	}
	const ESCPersistenceError Validation = ValidateWorld(Candidate, OutError);
	if (Validation == ESCPersistenceError::None)
	{
		OutWorld = MoveTemp(Candidate);
	}
	return Validation;
}

ESCPersistenceError SCPersistenceCodec::EncodeResources(
	const FSCResourceLedger& Resources, TArray64<uint8>& OutBytes, FString& OutError)
{
	return EncodeResourcesBody(Resources, OutBytes, OutError);
}

ESCPersistenceError SCPersistenceCodec::DecodeResources(
	const TArray64<uint8>& Bytes, FSCResourceLedger& OutResources, FString& OutError)
{
	FSCBinaryReader Reader(Bytes);
	const ESCPersistenceError EnvelopeError =
		ReadEnvelope(Reader, ResourcesKind, SCPersistence::ResourceBlockVersion, OutError);
	if (EnvelopeError != ESCPersistenceError::None)
	{
		return EnvelopeError;
	}

	FSCResourceLedger Candidate;
	int32 BalanceCount = 0;
	int32 ReceiptCount = 0;
	if (!Reader.ReadCount(BalanceCount))
	{
		return Invalid(OutError, TEXT("Invalid resource balance count"));
	}
	for (int32 Index = 0; Index < BalanceCount; ++Index)
	{
		FString ResourceId;
		int64 Balance = 0;
		if (!Reader.ReadString(ResourceId) || !Reader.ReadPod(Balance))
		{
			return Invalid(OutError, TEXT("Truncated resource balance"));
		}
		if (Candidate.Balances.Contains(ResourceId))
		{
			return Invalid(OutError, TEXT("Duplicate resource balance in resource block"));
		}
		Candidate.Balances.Add(ResourceId, Balance);
	}
	if (!Reader.ReadCount(ReceiptCount))
	{
		return Invalid(OutError, TEXT("Invalid resource receipt count"));
	}
	Candidate.Receipts.Reserve(ReceiptCount);
	for (int32 Index = 0; Index < ReceiptCount; ++Index)
	{
		FSCResourceReceipt& Receipt = Candidate.Receipts.AddDefaulted_GetRef();
		int32 ChangeCount = 0;
		if (!Reader.ReadGuid(Receipt.TransactionId) || !Reader.ReadGuid(Receipt.CommitId) ||
			!Reader.ReadGuid(Receipt.BaseCommitId) || !Reader.ReadPod(Receipt.BaseCommitSequence) ||
			!Reader.ReadPod(Receipt.CommitSequence) || !Reader.ReadString(Receipt.CommandId) ||
			!Reader.ReadString(Receipt.OperatorId) || !Reader.ReadString(Receipt.Reason) ||
			!Reader.ReadCount(ChangeCount, MaxChangesPerReceipt))
		{
			return Invalid(OutError, TEXT("Truncated resource receipt"));
		}
		Receipt.Changes.Reserve(ChangeCount);
		for (int32 ChangeIndex = 0; ChangeIndex < ChangeCount; ++ChangeIndex)
		{
			FSCResourceChange& Change = Receipt.Changes.AddDefaulted_GetRef();
			if (!Reader.ReadString(Change.ResourceId) || !Reader.ReadPod(Change.Before) ||
				!Reader.ReadPod(Change.Delta) || !Reader.ReadPod(Change.After))
			{
				return Invalid(OutError, TEXT("Truncated resource receipt change"));
			}
		}
	}
	const ESCPersistenceError FinishError = FinishRead(Reader, OutError);
	if (FinishError != ESCPersistenceError::None)
	{
		return FinishError;
	}
	const ESCPersistenceError Validation = ValidateResources(Candidate, OutError);
	if (Validation == ESCPersistenceError::None)
	{
		OutResources = MoveTemp(Candidate);
	}
	return Validation;
}

ESCPersistenceError SCPersistenceCodec::EncodeAdventure(
	const FSCAdventureSnapshot& S, TArray64<uint8>& Bytes, FString& Error)
{
	FSCBinaryWriter W;
	W.WritePod(BlockMagic);
	W.WritePod(uint32(4));
	W.WritePod(int32(1));
	W.WritePod(S.Taps);
	W.WritePod(S.Credits);
	W.WritePod(S.HealthCells);
	W.WritePod(S.SpareCells);
	W.WritePod(S.Location.X);
	W.WritePod(S.Location.Y);
	W.WritePod(S.Location.Z);
	W.WritePod(uint8(S.bLookoutCleared));
	if (!W.WriteString(S.Checkpoint))
	{
		return Invalid(Error, TEXT("Invalid checkpoint"));
	}
	for (const auto* List : {&S.Abilities, &S.Collected, &S.Roster, &S.RewardReceipts})
	{
		if (List->Num() > 256)
		{
			return Invalid(Error, TEXT("Too many Adventure IDs"));
		}
		W.WritePod(List->Num());
		for (const FString& Id : *List)
		{
			if (!SCPersistence::IsValidStableId(Id) || !W.WriteString(Id))
			{
				return Invalid(Error, TEXT("Invalid Adventure ID"));
			}
		}
	}
	Bytes = MoveTemp(W.Bytes);
	return ESCPersistenceError::None;
}

ESCPersistenceError SCPersistenceCodec::DecodeAdventure(
	const TArray64<uint8>& Bytes, TOptional<FSCAdventureSnapshot>& Out, FString& Error)
{
	FSCBinaryReader R(Bytes);
	FSCAdventureSnapshot S;
	uint8 Won;
	auto Result = ReadEnvelope(R, 4, 1, Error);
	if (Result != ESCPersistenceError::None)
	{
		return Result;
	}
	Error = TEXT("Invalid Adventure fields");
	if (!R.ReadPod(S.Taps) || !R.ReadPod(S.Credits) || !R.ReadPod(S.HealthCells) || !R.ReadPod(S.SpareCells) ||
		!R.ReadPod(S.Location.X) || !R.ReadPod(S.Location.Y) || !R.ReadPod(S.Location.Z) || !R.ReadPod(Won) ||
		Won > 1 || !R.ReadString(S.Checkpoint))
	{
		return ESCPersistenceError::CorruptData;
	}
	S.bLookoutCleared = Won != 0;
	for (auto* List : {&S.Abilities, &S.Collected, &S.Roster, &S.RewardReceipts})
	{
		int32 Count;
		if (!R.ReadCount(Count, 256))
		{
			return ESCPersistenceError::CorruptData;
		}
		for (int32 I = 0; I < Count; ++I)
		{
			FString Id;
			if (!R.ReadString(Id) || !SCPersistence::IsValidStableId(Id) || List->Contains(Id))
			{
				return ESCPersistenceError::CorruptData;
			}
			List->Add(MoveTemp(Id));
		}
	}
	if (S.Taps < 0 || S.Taps > 9 || S.Credits < 0 || S.HealthCells < 0 || S.SpareCells < 0 ||
		S.Location.ContainsNaN() || !R.IsAtEnd())
	{
		return ESCPersistenceError::CorruptData;
	}
	Out = MoveTemp(S);
	Error.Reset();
	return ESCPersistenceError::None;
}

ESCPersistenceError SCPersistenceCodec::EncodeManifest(
	const FSCSaveManifest& Manifest, TArray64<uint8>& OutBytes, FString& OutError)
{
	FSCBinaryWriter Writer;
	EncodeHeader(Writer, ManifestKind, SCPersistence::SaveSchemaVersion);
	Writer.WriteString(Manifest.SlotId);
	Writer.WriteString(Manifest.WorldId);
	Writer.WriteGuid(Manifest.CommitId);
	Writer.WriteGuid(Manifest.PreviousCommitId);
	Writer.WritePod(Manifest.CommitSequence);
	Writer.WriteString(Manifest.Label);
	Writer.WritePod(Manifest.UtcTimestamp.GetTicks());
	TArray<FSCBlockDescriptor> Blocks = Manifest.Blocks;
	Blocks.Sort(
		[](const FSCBlockDescriptor& Left, const FSCBlockDescriptor& Right) { return Left.BlockId < Right.BlockId; });
	Writer.WritePod(static_cast<int32>(Blocks.Num()));
	for (const FSCBlockDescriptor& Block : Blocks)
	{
		Writer.WriteString(Block.BlockId);
		Writer.WritePod(Block.Version);
		Writer.WritePod(Block.ByteCount);
		Writer.WriteString(Block.Blake3);
	}
	OutBytes = MoveTemp(Writer.Bytes);
	return ESCPersistenceError::None;
}

ESCPersistenceError SCPersistenceCodec::DecodeManifest(
	const TArray64<uint8>& Bytes, FSCSaveManifest& OutManifest, FString& OutError)
{
	FSCBinaryReader Reader(Bytes);
	const ESCPersistenceError EnvelopeError =
		ReadEnvelope(Reader, ManifestKind, SCPersistence::SaveSchemaVersion, OutError);
	if (EnvelopeError != ESCPersistenceError::None)
	{
		return EnvelopeError;
	}

	FSCSaveManifest Candidate;
	int64 TimestampTicks = 0;
	int32 BlockCount = 0;
	if (!Reader.ReadString(Candidate.SlotId) || !Reader.ReadString(Candidate.WorldId) ||
		!Reader.ReadGuid(Candidate.CommitId) || !Reader.ReadGuid(Candidate.PreviousCommitId) ||
		!Reader.ReadPod(Candidate.CommitSequence) || !Reader.ReadString(Candidate.Label) ||
		!Reader.ReadPod(TimestampTicks) || !Reader.ReadCount(BlockCount, 16))
	{
		return Invalid(OutError, TEXT("Truncated save manifest"));
	}
	Candidate.UtcTimestamp = FDateTime(TimestampTicks);
	Candidate.Blocks.Reserve(BlockCount);
	for (int32 Index = 0; Index < BlockCount; ++Index)
	{
		FSCBlockDescriptor& Block = Candidate.Blocks.AddDefaulted_GetRef();
		if (!Reader.ReadString(Block.BlockId) || !Reader.ReadPod(Block.Version) || !Reader.ReadPod(Block.ByteCount) ||
			!Reader.ReadString(Block.Blake3))
		{
			return Invalid(OutError, TEXT("Truncated manifest block descriptor"));
		}
	}
	const ESCPersistenceError FinishError = FinishRead(Reader, OutError);
	if (FinishError != ESCPersistenceError::None)
	{
		return FinishError;
	}
	OutManifest = MoveTemp(Candidate);
	return ESCPersistenceError::None;
}

FString SCPersistenceCodec::HashBytes(const TArray64<uint8>& Bytes)
{
	return LexToString(FBlake3::HashBuffer(Bytes.GetData(), Bytes.Num()));
}
