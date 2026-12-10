#if WITH_DEV_AUTOMATION_TESTS
#include "MatchFrame.h"
#include "HAL/FileManager.h"
#include "HAL/PlatformTime.h"
#include "Misc/AutomationTest.h"
#include "Misc/CommandLine.h"
#include "Serialization/BitReader.h"
#include "Serialization/BitWriter.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSkirmballSnapshotReferenceTest, "Skirmball.Network.SnapshotReferenceFrames",
    EAutomationTestFlags::ClientContext | EAutomationTestFlags::ServerContext | EAutomationTestFlags::ProductFilter)

bool FSkirmballSnapshotReferenceTest::RunTest(const FString&)
{
    FString Filename;
    if (!FParse::Value(FCommandLine::Get(), TEXT("SkirmballReferenceFrames="), Filename))
    {
        AddError(TEXT("Supply the raw layout-21 corpus from an eight-connection referee"));
        return false;
    }
    TUniquePtr<FArchive> File(IFileManager::Get().CreateFileReader(*Filename));
    if (!TestTrue(TEXT("Bounded real-match corpus opens"), File && File->TotalSize() >= 16 && File->TotalSize() <= 2 * 1024 * 1024)) { return false; }
    uint32 Magic = 0, Version = 0, PreviousTick = 0;
    *File << Magic << Version;
    if (!TestTrue(TEXT("Independent baseline layout"), Magic == 0x52464b53u && Version == 21)) { return false; }

    FMatchFrame Source, Restored;
    TArray<uint8> Bytes;
    FBitWriter Packed(8192, true), Echo(8192, true);
    TArray<int32> OldSizes, NewSizes;
    TArray<double> EncodeUs, DecodeUs;
    int32 LargeBefore = 0, LargeAfter = 0;
    while (File->Tell() < File->TotalSize())
    {
        uint32 Tick = 0, Bits = 0;
        *File << Tick << Bits;
        if (!TestTrue(TEXT("Reference record bounds"), !File->IsError() && Tick > PreviousTick && Bits > 0 && Bits <= 65536 * 8 &&
            File->TotalSize() - File->Tell() >= (Bits + 7) / 8 && OldSizes.Num() < 320)) { return false; }
        PreviousTick = Tick;
        Bytes.SetNumUninitialized((Bits + 7) / 8, EAllowShrinking::No);
        File->Serialize(Bytes.GetData(), Bytes.Num());
        FBitReader Original(Bytes.GetData(), Bits);
        if (!TestTrue(TEXT("Reference tick and full bit boundary"), Source.SerializeReferenceState(Original) && Source.Tick == Tick &&
            !File->IsError() && Original.GetBitsLeft() == 0)) { return false; }

        Packed.Reset();
        const double Start = FPlatformTime::Seconds();
        if (!Source.SerializeState(Packed)) { AddError(FString::Printf(TEXT("Encode tick %u"), Tick)); return false; }
        const double Encoded = FPlatformTime::Seconds();
        FBitReader Compact(Packed.GetData(), Packed.GetNumBits());
        if (!Restored.SerializeState(Compact) || Compact.GetBitsLeft() != 0) { AddError(FString::Printf(TEXT("Decode tick %u"), Tick)); return false; }
        DecodeUs.Add((FPlatformTime::Seconds() - Encoded) * 1.e6);
        EncodeUs.Add((Encoded - Start) * 1.e6);
        Echo.Reset();
        if (!Restored.SerializeReferenceState(Echo) || Echo.GetNumBits() != Bits || FMemory::Memcmp(Bytes.GetData(), Echo.GetData(), Bytes.Num()) != 0)
        {
            AddError(FString::Printf(TEXT("Changed reference state at tick %u"), Tick));
            return false;
        }
        // Both layouts use the same packed bit-count envelope on the raw route.
        const auto WireBytes = [](uint32 BodyBits) {
            uint32 Tag = BodyBits << 1;
            int32 Size = (BodyBits + 7) / 8 + 1;
            while (Tag >= 128) { Tag >>= 7; ++Size; }
            return Size;
        };
        OldSizes.Add(WireBytes(Bits));
        NewSizes.Add(WireBytes(uint32(Packed.GetNumBits())));
        LargeBefore += OldSizes.Last() > 950;
        LargeAfter += NewSizes.Last() > 950;
    }
    if (!TestTrue(TEXT("At least one complete reference record"), !OldSizes.IsEmpty() && !File->IsError())) { return false; }
    OldSizes.Sort(); NewSizes.Sort(); EncodeUs.Sort(); DecodeUs.Sort();
    const int32 Count = OldSizes.Num(), Median = (Count - 1) / 2, Tail = (Count * 95 + 99) / 100 - 1;
    AddInfo(FString::Printf(TEXT("Matched %d layout-21 records bit for bit; wire bytes old/new median %d/%d p95 %d/%d max %d/%d above950 %d/%d; compact body encode/decode median %.2f/%.2f us"),
        Count, OldSizes[Median], NewSizes[Median], OldSizes[Tail], NewSizes[Tail], OldSizes.Last(), NewSizes.Last(), LargeBefore, LargeAfter, EncodeUs[Median], DecodeUs[Median]));
    return true;
}
#endif
