#if WITH_DEV_AUTOMATION_TESTS

#include "SportMatch.h"
#include "MatchRig.h"
#include "Misc/AutomationTest.h"
#include "Misc/SecureHash.h"

namespace
{
// Matches the approved exhibition trace in match, roster and ascending fleet ID order.
// Each record contains little-endian float32 channels with both zero signs represented as zero.
template <SIZE_T ChannelCount>
void TraceFields(FSHA1& Hash, const float (&Fields)[ChannelCount])
{
    uint8 Bytes[sizeof(Fields)];
    int Count = 0;
    for (const float Value : Fields)
    {
        const float Normalized = Value == 0.f ? 0.f : Value;
        uint32 Bits;
        FMemory::Memcpy(&Bits, &Normalized, sizeof(Bits));
        for (int Shift = 0; Shift < 32; Shift += 8) { Bytes[Count++] = static_cast<uint8>(Bits >> Shift); }
    }
    Hash.Update(Bytes, Count);
}

void TraceMatch(FSHA1& Hash, const Skirmball::FSportMatch& Match)
{
    const auto& Ball = Match.Ball();
    const auto& Fleet = Match.Fleet();
    TraceFields(Hash, {0, float(Match.Score(0)), float(Match.Score(1)), float(Ball.Carrier),
                       Ball.Position.X, Ball.Position.Y, float(Fleet.Count()), float(Match.NumShots())});
    for (int Seat = 0; Seat < Match.NumPlayers(); ++Seat)
    {
        const auto& P = Match.Player(Seat);
        TraceFields(Hash, {1, float(Seat), float(P.Health), P.Position.X, P.Position.Y,
                           P.Sight.X, P.Sight.Y, P.LastMove.X, P.LastMove.Y});
    }
    TArray<int, TInlineAllocator<16>> Order;
    for (int Index = 0; Index < Fleet.Count(); ++Index) { Order.Add(Index); }
    Order.Sort([&Fleet](int A, int B) { return Fleet.Unit(A).Id < Fleet.Unit(B).Id; });
    for (const int Index : Order)
    {
        const auto& Unit = Fleet.Unit(Index);
        TraceFields(Hash, {2, float(Unit.Id), float(Unit.Role), float(Unit.Health), Unit.Position.X,
                           Unit.Position.Y, Unit.Heading.X, Unit.Heading.Y, Unit.Age});
    }
}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSkirmballExhibitionRulesTest, "Skirmball.Reference.Exhibition",
    EAutomationTestFlags::ClientContext | EAutomationTestFlags::ServerContext | EAutomationTestFlags::ProductFilter)

bool FSkirmballExhibitionRulesTest::RunTest(const FString&)
{
    using namespace Skirmball;
    // Zero-based rule steps from the published result-team-colours player running on its own Mono runtime.
    constexpr int ReferenceSteps[] = {769, 2311, 10736, 12295, 14208, 18273, 21742, 24799, 28283, 32316, 40761};
    constexpr int ReferenceTeams[] = {0, 0, 1, 1, 1, 1, 0, 0, 0, 1, 1};
    auto Local = MakeUnique<FSportMatch>(4);
    auto Referee = MakeUnique<FSportMatch>(4);
    Local->ApplyPreparation(FMatchPreparation{});
    Referee->ApplyPreparation(FMatchPreparation{});
    FMatchRig LocalRig, RefereeRig;
    LocalRig.BeginRound(Local->NumPlayers());
    RefereeRig.BeginRound(Referee->NumPlayers());
    FSHA1 LocalHash, RefereeHash;
    int Goals = 0;
    int Step = 0;
    for (; Step < 72000 && !Local->IsFinished(); ++Step)
    {
        const int Home = Local->Score(0), Away = Local->Score(1);
        Local->StepLocal({}, 0, &LocalRig);
        TraceMatch(LocalHash, *Local);
        if (Home != Local->Score(0) || Away != Local->Score(1))
        {
            const int Team = Home == Local->Score(0) ? 1 : 0;
            AddInfo(FString::Printf(TEXT("Goal %d at step %d: %d-%d"), Goals + 1, Step, Local->Score(0), Local->Score(1)));
            if (Goals < UE_ARRAY_COUNT(ReferenceSteps))
            {
                TestEqual(FString::Printf(TEXT("Goal %d step"), Goals + 1), Step, ReferenceSteps[Goals]);
                TestEqual(FString::Printf(TEXT("Goal %d team"), Goals + 1), Team, ReferenceTeams[Goals]);
            }
            ++Goals;
        }
        if (Step % 2 == 1)
        {
            Referee->Step({}, 0, &RefereeRig);
            TraceMatch(RefereeHash, *Referee);
            if (Referee->Score(0) != Local->Score(0) || Referee->Score(1) != Local->Score(1) ||
                Referee->IsFinished() != Local->IsFinished())
            {
                AddError(FString::Printf(TEXT("60 Hz referee disagrees with local scoring at rule step %d"), Step));
                return false;
            }
        }
    }
    AddInfo(FString::Printf(TEXT("Exhibition ended at %d rule steps, %d referee ticks, score %d-%d"),
        Step, int(Referee->Tick()), Referee->Score(0), Referee->Score(1)));
    const FString LocalSignature = LocalHash.Finalize().ToString().ToLower();
    const FString RefereeSignature = RefereeHash.Finalize().ToString().ToLower();
    AddInfo(FString::Printf(TEXT("Exhibition state signatures: local %s, referee %s"), *LocalSignature, *RefereeSignature));
    TestEqual(TEXT("All 120 Hz match, Challenger and robot samples"), LocalSignature, FString(TEXT("63ff5f9c2e367bb8d000daee5199519509280209")));
    TestEqual(TEXT("All 60 Hz referee match, Challenger and robot samples"), RefereeSignature, FString(TEXT("95cf941b7a529fc8e167e146235c68a648d82e50")));
    TestEqual(TEXT("Rule steps through golden goal"), Step, 40762);
    TestEqual(TEXT("Number of goals"), Goals, int(UE_ARRAY_COUNT(ReferenceSteps)));
    TestEqual(TEXT("Home score"), Referee->Score(0), 5);
    TestEqual(TEXT("Away score"), Referee->Score(1), 6);
    return true;
}
#endif
