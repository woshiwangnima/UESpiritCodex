#pragma once

#include "CoreMinimal.h"
#include "Templates/SharedPointer.h"

class ISCPersistenceFileBackend
{
  public:
	virtual ~ISCPersistenceFileBackend() = default;

	virtual bool ReadFile(const FString& Path, int64 MaxBytes, TArray64<uint8>& OutBytes, FString& OutError) = 0;
	virtual bool WriteFileAtomically(const FString& Path, const TArray64<uint8>& Bytes, FString& OutError) = 0;
	virtual bool MakeDirectory(const FString& Path, FString& OutError) = 0;
	virtual bool DeleteDirectory(const FString& Path, FString& OutError) = 0;
	virtual bool ListDirectories(const FString& Path, TArray<FString>& OutNames, FString& OutError) = 0;
	virtual bool FileExists(const FString& Path) const = 0;
};

class FSCNativeFileBackend final : public ISCPersistenceFileBackend
{
  public:
	virtual bool ReadFile(const FString& Path, int64 MaxBytes, TArray64<uint8>& OutBytes, FString& OutError) override;
	virtual bool WriteFileAtomically(const FString& Path, const TArray64<uint8>& Bytes, FString& OutError) override;
	virtual bool MakeDirectory(const FString& Path, FString& OutError) override;
	virtual bool DeleteDirectory(const FString& Path, FString& OutError) override;
	virtual bool ListDirectories(const FString& Path, TArray<FString>& OutNames, FString& OutError) override;
	virtual bool FileExists(const FString& Path) const override;
};

enum class ESCPersistenceIoOperation : uint8
{
	Read,
	Write,
	MakeDirectory,
	Delete
};

// Instance-local fault rules. A rule is consumed only when both operation and path match.
class FSCFaultInjectingFileBackend final : public ISCPersistenceFileBackend
{
  public:
	explicit FSCFaultInjectingFileBackend(TSharedRef<ISCPersistenceFileBackend> InInner);

	void FailNext(
		ESCPersistenceIoOperation Operation, const FString& PathFragment, bool bCorruptRead = false, int32 Count = 1);

	virtual bool ReadFile(const FString& Path, int64 MaxBytes, TArray64<uint8>& OutBytes, FString& OutError) override;
	virtual bool WriteFileAtomically(const FString& Path, const TArray64<uint8>& Bytes, FString& OutError) override;
	virtual bool MakeDirectory(const FString& Path, FString& OutError) override;
	virtual bool DeleteDirectory(const FString& Path, FString& OutError) override;
	virtual bool ListDirectories(const FString& Path, TArray<FString>& OutNames, FString& OutError) override;
	virtual bool FileExists(const FString& Path) const override;

  private:
	struct FFaultRule
	{
		ESCPersistenceIoOperation Operation = ESCPersistenceIoOperation::Read;
		FString PathFragment;
		bool bCorruptRead = false;
		int32 Remaining = 0;
	};

	bool ConsumeFault(ESCPersistenceIoOperation Operation, const FString& Path, bool& bCorruptRead);

	TSharedRef<ISCPersistenceFileBackend> Inner;
	TArray<FFaultRule> Rules;
};
