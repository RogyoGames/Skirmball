#if WITH_DEV_AUTOMATION_TESTS
#include "MatchFrame.h"
#include "../Match/SportMatch.h"
#include "HAL/PlatformTime.h"
#include "Misc/AutomationTest.h"
#include "Misc/CommandLine.h"
#include "Serialization/BitReader.h"
#include "Serialization/BitWriter.h"
#include "Serialization/MemoryReader.h"
#include "Serialization/MemoryWriter.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSkirmballSnapshotPayloadTest, "Skirmball.Network.SnapshotPayload",
    EAutomationTestFlags::ClientContext | EAutomationTestFlags::ServerContext | EAutomationTestFlags::ProductFilter)

bool FSkirmballSnapshotPayloadTest::RunTest(const FString&)
{
    FMatchFrame Source, Received;
    Source.Tick = 1404;
    Source.Ball = {-384, 617};
    Source.GateMask = 7;

    for (const int Count : {0, 160, 0})
    {
        Source.Cues.SetNum(Count);
        for (int I = 0; I < Count; ++I)
        {
            auto& Cue = Source.Cues[I];
            Cue.At = {600 + (I % 8) * 5, 200};
            Cue.Born = uint16(Source.Tick - I % 9);
            Cue.Radius = 40;
            Cue.Value = uint8(I % 3);
        }
        FBitWriter Wire(4096, true);
        bool Complete = false;
        Source.NetSerialize(Wire, nullptr, Complete);
        if (!TestTrue(TEXT("Authoritative state encodes"), Complete)) { return false; }
        FBitReader Header(Wire.GetData(), Wire.GetNumBits());
        uint32 Tag = 0;
        Header.SerializeIntPacked(Tag);
        const bool ExpectCompact = Count != 0 && FParse::Param(FCommandLine::Get(), TEXT("SkirmballCompactFrames")) &&
            !FParse::Param(FCommandLine::Get(), TEXT("SkirmballRawFrames"));
        TestEqual(TEXT("Small frames use the raw path and repetitive large frames compact"), (Tag & 1u) != 0, ExpectCompact);

        FBitReader Incoming(Wire.GetData(), Wire.GetNumBits());
        Received.NetSerialize(Incoming, nullptr, Complete);
        if (!TestTrue(TEXT("Independent snapshot decodes precisely to its boundary"), Complete && Incoming.GetBitsLeft() == 0)) { return false; }
        TestEqual(TEXT("Newest authoritative clock"), Received.Tick, Source.Tick);
        TestTrue(TEXT("Ball and gate state match"), Received.Ball == Source.Ball && Received.GateMask == Source.GateMask);
        TestEqual(TEXT("Cue removals replace the previous snapshot"), Received.Cues.Num(), Count);
        FBitWriter Echo(4096, true);
        Received.NetSerialize(Echo, nullptr, Complete);
        TestTrue(TEXT("Every transmitted bit survives a round trip"), Complete && Echo.GetNumBits() == Wire.GetNumBits() &&
            FMemory::Memcmp(Echo.GetData(), Wire.GetData(), Wire.GetNumBytes()) == 0);
        if (Count > 0)
        {
            TArray<double> EncodeUs, DecodeUs;
            for (int I = 0; I < 128; ++I)
            {
                Wire.Reset();
                const double Start = FPlatformTime::Seconds();
                Source.NetSerialize(Wire, nullptr, Complete);
                const double Encoded = FPlatformTime::Seconds();
                if (!Complete) { return false; }
                FBitReader Packet(Wire.GetData(), Wire.GetNumBits());
                Received.NetSerialize(Packet, nullptr, Complete);
                DecodeUs.Add((FPlatformTime::Seconds() - Encoded) * 1.e6);
                EncodeUs.Add((Encoded - Start) * 1.e6);
                if (!Complete) { return false; }
            }
            EncodeUs.Sort();
            DecodeUs.Sort();
            AddInfo(FString::Printf(TEXT("Snapshot sample compact=%d statebits=%u wirebits=%lld encodeMedianUs=%.2f decodeMedianUs=%.2f"),
                ExpectCompact, Tag >> 1, Wire.GetNumBits(), EncodeUs[64], DecodeUs[64]));
        }
        ++Source.Tick;
    }

    // Cross the 16-bit birth clock and both limits of the short position encoding within one packet.
    Source.Tick = 65539;
    Source.Ball = {1000, -1000};
    FBallViewSample Newer = Source.CurrentBall();
    for (const FIntPoint Offset : {FIntPoint(-128,127), FIntPoint(128,-129), FIntPoint(0,0), FIntPoint(127,-128)})
    {
        FBallViewSample Older = Newer;
        Older.At += Offset;
        Older.Carrier = Newer.Carrier == -1 ? 7 : -1;
        Older.Flight = uint8(Older.Flight + 1);
        Older.Charge = uint8(Older.Charge + 1);
        Older.bWaiting = !Newer.bWaiting;
        Older.Power = 255 - Newer.Power;
        Older.Bearing = int16(Older.Bearing - 150);
        Older.Rotation = int16(Older.Rotation + 90);
        Older.Height = uint16(Older.Height + 19);
        Source.BallHistory.Insert(Older, 0);
        Newer = Older;
    }
    Source.Cues.SetNum(4);
    const uint16 Births[] = {65535, uint16(Source.Tick - 127), uint16(Source.Tick - 128), uint16(Source.Tick + 1)};
    for (int I = 0; I < 4; ++I) { Source.Cues[I].Born = Births[I]; }
    // More distinct appearances than the packet palette, followed by earlier colours and unordered identities.
    Source.Shots.SetNum(19);
    Source.ShotViews.SetNum(19);
    for (int I = 0; I < Source.Shots.Num(); ++I)
    {
        Source.Shots[I] = FIntPoint(170 - I, I * 2);
        auto& Shot = Source.ShotViews[I];
        Shot.Id = I == 0 ? MAX_uint32 : I == 1 ? 0u : I < 12 ? uint32(I + 10) : uint32(250 - I);
        Shot.Born = I < 10 ? uint16(Source.Tick) : Births[I % 4];
        Shot.Style = uint8(I % 10);
        Shot.Team = int8((I % 10) % 3 - 1);
        Shot.Radius = uint8(12 + I % 10);
        Shot.Direction = uint8(4 * I);
        Shot.Fade = uint8(255 - I);
        if (Shot.Style == 1) { Shot.LifeMs = 391; Shot.Landing = {-1800,410}; }
    }
    FBitWriter EdgeWire(4096, true);
    bool Valid = false;
    Source.NetSerialize(EdgeWire, nullptr, Valid);
    if (!TestTrue(TEXT("Edge samples encode"), Valid)) { return false; }
    FBitReader EdgeReader(EdgeWire.GetData(), EdgeWire.GetNumBits());
    Received.NetSerialize(EdgeReader, nullptr, Valid);
    if (!TestTrue(TEXT("Edge samples decode"), Valid && Received.BallHistory.Num() == 4 && Received.Cues.Num() == 4)) { return false; }
    if (!TestEqual(TEXT("All projectile positions have corresponding appearances"), Received.ShotViews.Num(), Source.ShotViews.Num())) { return false; }
    for (int I = 0; I < Source.ShotViews.Num(); ++I)
    {
        const auto& A = Source.ShotViews[I];
        const auto& B = Received.ShotViews[I];
        TestTrue(TEXT("Volley palette, full colours, sparse IDs and legacy birth stamps are lossless"),
            B.Id == A.Id && B.Born == A.Born && B.Team == A.Team && B.Style == A.Style && B.Radius == A.Radius
            && B.Direction == A.Direction && B.Fade == A.Fade && Received.Shots[I] == Source.Shots[I]
            && (A.Style != 1 || (A.LifeMs == B.LifeMs && A.Landing == B.Landing)));
    }
    for (int I = 0; I < 4; ++I)
    {
        const auto& A = Source.BallHistory[I];
        const auto& B = Received.BallHistory[I];
        TestTrue(TEXT("All dense ball history fields are bit-exact across both position widths"),
            A.At == B.At && A.SamePhase(B) && A.Power == B.Power && A.Bearing == B.Bearing && A.Rotation == B.Rotation && A.Height == B.Height);
        TestEqual(TEXT("Recent, old and future stamps survive the clock wrap"), Received.Cues[I].Born, Births[I]);
    }

    FMatchFrame CatchFrame;
    CatchFrame.Tick = 1440;
    CatchFrame.Players.Add(FIntPoint(436, 50));
    CatchFrame.Status.Add(150);
    CatchFrame.Pose.Add(0);
    CatchFrame.Heading.Add(0);
    CatchFrame.Equipment.Add(0);
    CatchFrame.Velocities.Add(FIntPoint::ZeroValue);
    auto& Caught = CatchFrame.Gestures.AddDefaulted_GetRef();
    Caught.LastThrow = 1438;
    Caught.Contact = FIntPoint(391, 94);
    Caught.ContactYaw = -13014;
    for (const uint8 Flag : {uint8(FChallengerGesture::BallContact | FChallengerGesture::HandReception), uint8(FChallengerGesture::BallContact), uint8(0)})
    {
        Caught.Effects = Flag;
        Caught.CentreJumpSteps = Flag == FChallengerGesture::BallContact ? 29 : 0;
        CatchFrame.bReturnPropulsorsOpen = Flag == FChallengerGesture::BallContact;
        FBitWriter Wire(0, true);
        bool Complete = false;
        CatchFrame.NetSerialize(Wire, nullptr, Complete);
        if (!TestTrue(TEXT("Writes contact snapshot"), Complete)) { return false; }
        FBitReader Packet(Wire.GetData(), Wire.GetNumBits());
        Received.NetSerialize(Packet, nullptr, Complete);
        if (!TestTrue(TEXT("Reads contact snapshot"), Complete && Received.Gestures.Num() == 1)) { return false; }
        const auto& Decoded = Received.Gestures[0];
        TestEqual(TEXT("Keeps the contact type"), Decoded.Effects, Flag);
        TestEqual(TEXT("Jump presence replaces the previous frame"), Decoded.CentreJumpSteps, Caught.CentreJumpSteps);
        TestEqual(TEXT("Propulsor state replaces the previous frame"), Received.bReturnPropulsorsOpen,
                  CatchFrame.bReturnPropulsorsOpen);
        TestTrue(TEXT("Contact location and yaw survive only while active"),
            Decoded.Contact == (Flag ? Caught.Contact : FIntPoint::ZeroValue) && Decoded.ContactYaw == (Flag ? Caught.ContactYaw : 0));
    }

    Caught.CentreJumpSteps = Skirmball::FCentreJump::Duration + 1;
    FBitWriter InvalidJump(0, true);
    bool EncodedJump = true;
    CatchFrame.NetSerialize(InvalidJump, nullptr, EncodedJump);
    TestTrue(TEXT("World frame rejects an out-of-range jump duration"), !EncodedJump && InvalidJump.IsError());

    // Exercise deliberate short reads through a bounded memory archive without invoking a bit-reader overflow ensure.
    for (int Case = 0; Case < 4; ++Case)
    {
        TArray<uint8> Bytes;
        FMemoryWriter Write(Bytes);
        uint32 Tag = Case == 0 ? 0u : Case == 1 ? ((64u * 1024 * 8 + 1) << 1) : 2049u;
        Write.SerializeIntPacked(Tag);
        if (Case >= 2)
        {
            uint32 PackedBytes = Case == 2 ? 128u : 7u;
            Write.SerializeIntPacked(PackedBytes);
        }
        Received.Tick = 7381;
        Received.Ball = {27, -731};
        FMemoryReader Read(Bytes);
        bool Complete = true;
        Received.NetSerialize(Read, nullptr, Complete);
        TestTrue(TEXT("Malformed or incomplete snapshot rejected atomically"), !Complete && Read.IsError() &&
            Received.Tick == 7381 && Received.Ball == FIntPoint(27, -731));
    }
    return true;
}
#endif
