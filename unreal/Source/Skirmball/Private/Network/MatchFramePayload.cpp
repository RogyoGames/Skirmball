#include "MatchFrame.h"

#include "Compression/OodleDataCompression.h"
#include "Misc/CommandLine.h"
#include "ProfilingDebugging/CpuProfilerTrace.h"
#include "Serialization/BitReader.h"
#include "Serialization/BitWriter.h"

namespace
{
// Fits the full eight-seat, reinforced-fleet, projectile and effect capacities in one referee snapshot.
constexpr uint32 MaximumStateBytes = 64 * 1024;
constexpr int MinimumCompressionBytes = 512;
constexpr int MinimumSavingBytes = 32;

struct FFrameEncoder
{
    FBitWriter Body{8192, true};
    TArray<uint8> Encoded;

    int32 Compact()
    {
#if UE_BUILD_SHIPPING
        return 0;
#else
        static const bool Enabled = FParse::Param(FCommandLine::Get(), TEXT("SkirmballCompactFrames")) &&
            !FParse::Param(FCommandLine::Get(), TEXT("SkirmballRawFrames"));
        const int64 Size = Body.GetNumBytes();
        if (!Enabled || Size < MinimumCompressionBytes) { return 0; }
        TRACE_CPUPROFILER_EVENT_SCOPE(Skirmball_CompactMatchFrame);
        Encoded.SetNumUninitialized(FOodleDataCompression::CompressedBufferSizeNeeded(Size), EAllowShrinking::No);
        const int64 Written = FOodleDataCompression::Compress(Encoded.GetData(), Encoded.Num(), Body.GetData(), Size,
            FOodleDataCompression::ECompressor::Selkie, FOodleDataCompression::ECompressionLevel::HyperFast4);
        return Written > 0 && Written + MinimumSavingBytes <= Size ? int32(Written) : 0;
#endif
    }
};
}

bool FMatchFrame::NetSerialize(FArchive& Ar, UPackageMap*, bool& Success)
{
    Success = false;
    if (Ar.IsSaving())
    {
        // Unreal shares this serialization across connections. Each frame decodes independently after packet loss.
        static thread_local FFrameEncoder Encoder;
        Encoder.Body.Reset();
        if (SerializeState(Encoder.Body) && Encoder.Body.GetNumBytes() <= MaximumStateBytes)
        {
            uint32 PackedBytes = Encoder.Compact();
            uint32 Tag = (uint32(Encoder.Body.GetNumBits()) << 1) | uint32(PackedBytes != 0);
            Ar.SerializeIntPacked(Tag);
            if (PackedBytes)
            {
                Ar.SerializeIntPacked(PackedBytes);
                Ar.Serialize(Encoder.Encoded.GetData(), PackedBytes);
            }
            else
            {
                Ar.SerializeBits(Encoder.Body.GetData(), Encoder.Body.GetNumBits());
            }
            Success = !Ar.IsError();
        }
    }
    else if (Ar.IsLoading())
    {
        uint32 Tag = 0;
        Ar.SerializeIntPacked(Tag);
        const uint32 StateBits = Tag >> 1;
        if (!Ar.IsError() && StateBits > 0 && StateBits <= MaximumStateBytes * 8)
        {
            FBitReader Body(nullptr, StateBits);
            bool Complete = true;
            if (Tag & 1)
            {
                uint32 PackedBytes = 0;
                Ar.SerializeIntPacked(PackedBytes);
                const uint32 StateBytes = (StateBits + 7) / 8;
                Complete = !Ar.IsError() && PackedBytes > 0 && PackedBytes < StateBytes;
                if (Complete)
                {
                    TRACE_CPUPROFILER_EVENT_SCOPE(Skirmball_ExpandMatchFrame);
                    static thread_local TArray<uint8> Input;
                    Input.SetNumUninitialized(PackedBytes, EAllowShrinking::No);
                    Ar.Serialize(Input.GetData(), PackedBytes);
                    Complete = !Ar.IsError() && FOodleDataCompression::Decompress(Body.GetData(), StateBytes,
                        Input.GetData(), PackedBytes);
                }
            }
            else
            {
                Ar.SerializeBits(Body.GetData(), StateBits);
                Complete = !Ar.IsError();
            }
            static thread_local FMatchFrame Staged;
            if (Complete && Staged.SerializeState(Body) && !Body.IsError() && Body.GetBitsLeft() == 0)
            {
                Swap(*this, Staged);
                Success = true;
            }
        }
    }
    if (!Success) { Ar.SetError(); }
    return true;
}
