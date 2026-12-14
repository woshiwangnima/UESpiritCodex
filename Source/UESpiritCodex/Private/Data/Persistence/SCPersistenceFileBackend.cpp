#include "SCPersistenceFileBackend.h"

#include "GenericPlatform/GenericPlatformFile.h"
#include "HAL/FileManager.h"
#include "HAL/PlatformFileManager.h"
#include "Misc/Paths.h"

bool FSCNativeFileBackend::ReadFile(const FString& Path, const int64 MaxBytes, TArray64<uint8>& OutBytes, FString& OutError)
{
	OutBytes.Reset();
	IPlatformFile& PlatformFile = FPlatformFileManager::Get().GetPlatformFile();
	TUniquePtr<IFileHandle> Handle(PlatformFile.OpenRead(*Path));
	if (!Handle)
	{
		OutError = FString::Printf(TEXT("Cannot open %s for reading"), *Path);
		return false;
	}

	const int64 Size = Handle->Size();
	if (Size < 0 || Size > MaxBytes || Size > TNumericLimits<int32>::Max())
	{
		OutError = FString::Printf(TEXT("File size %lld is outside the %lld byte limit: %s"), Size, MaxBytes, *Path);
		return false;
	}

	OutBytes.SetNumUninitialized(Size);
	if (Size > 0 && !Handle->Read(OutBytes.GetData(), Size))
	{
		OutBytes.Reset();
		OutError = FString::Printf(TEXT("Cannot read %lld bytes from %s"), Size, *Path);
		return false;
	}
	return true;
}

bool FSCNativeFileBackend::WriteFileAtomically(const FString& Path, const TArray64<uint8>& Bytes, FString& OutError)
{
	const FString TemporaryPath = Path + TEXT(".tmp");
	IPlatformFile& PlatformFile = FPlatformFileManager::Get().GetPlatformFile();
	{
		TUniquePtr<IFileHandle> Handle(PlatformFile.OpenWrite(*TemporaryPath));
		if (!Handle)
		{
			OutError = FString::Printf(TEXT("Cannot open temporary file %s"), *TemporaryPath);
			return false;
		}
		const bool bWroteAll = Bytes.Num() == 0 || Handle->Write(Bytes.GetData(), Bytes.Num());
		const bool bFlushed = bWroteAll && Handle->Flush(true);
		Handle.Reset();
		if (!bFlushed)
		{
			OutError = FString::Printf(TEXT("Cannot write and flush temporary file %s"), *TemporaryPath);
			return false;
		}
	}

	// The destination is either unreferenced commit data or the inactive manifest bank.
	if (!IFileManager::Get().Move(*Path, *TemporaryPath, true, false, false, true))
	{
		OutError = FString::Printf(TEXT("Cannot rename %s to %s"), *TemporaryPath, *Path);
		return false;
	}
	return true;
}

bool FSCNativeFileBackend::MakeDirectory(const FString& Path, FString& OutError)
{
	if (IFileManager::Get().MakeDirectory(*Path, true))
	{
		return true;
	}
	OutError = FString::Printf(TEXT("Cannot create directory %s"), *Path);
	return false;
}

bool FSCNativeFileBackend::DeleteDirectory(const FString& Path, FString& OutError)
{
	if (!IFileManager::Get().DirectoryExists(*Path)
		|| IFileManager::Get().DeleteDirectory(*Path, false, true))
	{
		return true;
	}
	OutError = FString::Printf(TEXT("Cannot delete directory %s"), *Path);
	return false;
}

bool FSCNativeFileBackend::ListDirectories(const FString& Path, TArray<FString>& OutNames, FString& OutError)
{
	OutNames.Reset();
	if (!IFileManager::Get().DirectoryExists(*Path))
	{
		return true;
	}

	IFileManager::Get().FindFiles(OutNames, *(Path / TEXT("*")), false, true);
	OutNames.Sort();
	return true;
}

bool FSCNativeFileBackend::FileExists(const FString& Path) const
{
	return IFileManager::Get().FileExists(*Path);
}

FSCFaultInjectingFileBackend::FSCFaultInjectingFileBackend(TSharedRef<ISCPersistenceFileBackend> InInner)
	: Inner(MoveTemp(InInner))
{
}

void FSCFaultInjectingFileBackend::FailNext(
	const ESCPersistenceIoOperation Operation,
	const FString& PathFragment,
	const bool bCorruptRead,
	const int32 Count)
{
	if (Count <= 0)
	{
		return;
	}
	Rules.Add({Operation, PathFragment, bCorruptRead, Count});
}

bool FSCFaultInjectingFileBackend::ConsumeFault(
	const ESCPersistenceIoOperation Operation,
	const FString& Path,
	bool& bCorruptRead)
{
	for (int32 Index = 0; Index < Rules.Num(); ++Index)
	{
		FFaultRule& Rule = Rules[Index];
		if (Rule.Operation != Operation || Rule.Remaining <= 0 || !Path.Contains(Rule.PathFragment))
		{
			continue;
		}

		--Rule.Remaining;
		bCorruptRead = Rule.bCorruptRead;
		if (Rule.Remaining == 0)
		{
			Rules.RemoveAt(Index);
		}
		return true;
	}
	return false;
}

bool FSCFaultInjectingFileBackend::ReadFile(const FString& Path, const int64 MaxBytes, TArray64<uint8>& OutBytes, FString& OutError)
{
	bool bCorrupt = false;
	if (ConsumeFault(ESCPersistenceIoOperation::Read, Path, bCorrupt))
	{
		if (!bCorrupt)
		{
			OutError = TEXT("Injected read failure");
			return false;
		}
		if (!Inner->ReadFile(Path, MaxBytes, OutBytes, OutError))
		{
			return false;
		}
		if (OutBytes.Num() == 0)
		{
			OutBytes.Add(0xFF);
		}
		else
		{
			OutBytes[OutBytes.Num() / 2] ^= 0xFF;
		}
		return true;
	}
	return Inner->ReadFile(Path, MaxBytes, OutBytes, OutError);
}

bool FSCFaultInjectingFileBackend::WriteFileAtomically(const FString& Path, const TArray64<uint8>& Bytes, FString& OutError)
{
	bool bUnused = false;
	if (ConsumeFault(ESCPersistenceIoOperation::Write, Path, bUnused))
	{
		OutError = TEXT("Injected write failure");
		return false;
	}
	return Inner->WriteFileAtomically(Path, Bytes, OutError);
}

bool FSCFaultInjectingFileBackend::MakeDirectory(const FString& Path, FString& OutError)
{
	bool bUnused = false;
	if (ConsumeFault(ESCPersistenceIoOperation::MakeDirectory, Path, bUnused))
	{
		OutError = TEXT("Injected directory creation failure");
		return false;
	}
	return Inner->MakeDirectory(Path, OutError);
}

bool FSCFaultInjectingFileBackend::DeleteDirectory(const FString& Path, FString& OutError)
{
	bool bUnused = false;
	if (ConsumeFault(ESCPersistenceIoOperation::Delete, Path, bUnused))
	{
		OutError = TEXT("Injected delete failure");
		return false;
	}
	return Inner->DeleteDirectory(Path, OutError);
}

bool FSCFaultInjectingFileBackend::ListDirectories(const FString& Path, TArray<FString>& OutNames, FString& OutError)
{
	return Inner->ListDirectories(Path, OutNames, OutError);
}

bool FSCFaultInjectingFileBackend::FileExists(const FString& Path) const
{
	return Inner->FileExists(Path);
}
