#include "ReceptionDrawingTrace.h"

#if !UE_BUILD_SHIPPING && !UE_SERVER
#include "Misc/FileHelper.h"
#include "ChallengerDrawing.h"

void FReceptionDrawingTrace::Schedule(int Seat, const float* Channels, int Count, bool Reset)
{
    auto& Recent = Pending[Seat];
    if (Reset) { Recent.Reset(); }
    for (int I = 0; I < Count; ++I)
    {
        const int32 Index = Requests.Num();
        auto& Request = Requests.AddDefaulted_GetRef();
        Request.Seat = Seat;
        Request.Reset = Reset && I == 0;
        FMemory::Memcpy(Request.Channels, Channels + 32 * I, sizeof(Request.Channels));
        const auto* Pose = Request.Channels;
        if (Pose[15] && Pose[16] == 0.f && Pose[17] >= 0.f && Pose[17] < .1f)
        {
            Recent.Add(Index);
        }
    }
}

void FReceptionDrawingTrace::Observe(int Seat, float PaintedTime, const TArray<uint8>* Pixels, bool Down, bool Delivering, int32 PaintedInput)
{
    if (!Pixels) { return; }
    CheckBoundary(Seat, PaintedTime, *Pixels, Down, Delivering);
    auto& Recent = Pending[Seat];
    int32 Used = 0;
    while (Used < Recent.Num())
    {
        const int32 Index = Recent[Used];
        const auto& Request = Requests[Index];
        const float* Pose = Request.Channels;
        if (Pose[0] > PaintedTime) { break; }
        ++Used;
        if (Pose[0] != PaintedTime) { continue; }
        const int Kind = Pose[21] ? 1 : 0;
        const int Phase = FMath::Min(2, FMath::FloorToInt(Pose[17] * 30.f));
        if (!(CapturedPhases[Kind] & (1 << Phase)))
        {
            Exposures.Add({Index, PaintedInput, Seat, PaintedTime, *Pixels});
            CapturedPhases[Kind] |= 1 << Phase;
        }
    }
    if (Used) { Recent.RemoveAt(0, Used, EAllowShrinking::No); }
}

void FReceptionDrawingTrace::CheckBoundary(int Seat, float Time, const TArray<uint8>& Pixels, bool Down, bool Delivering)
{
    constexpr int Side = FChallengerDrawing::Side;
    auto& Boundary = Boundaries[Seat];
    if (Boundary.LastTime == Time || Pixels.Num() != Side * Side * 4) { return; }
    Boundary.LastTime = Time;
    ++Boundary.Uploads;
    const auto HasInk = [&](int X, int Y) { return Pixels[(Y * Side + X) * 4 + 3] >= 8; };
    int Count = 0;
    for (int I = 0; I < Side; ++I) { Count += HasInk(I, 0) + HasInk(I, Side - 1); }
    for (int I = 1; I < Side - 1; ++I) { Count += HasInk(0, I) + HasInk(Side - 1, I); }
    if (!Count) { return; }
    ++Boundary.Touching;
    if (!Down) { ++Boundary.LiveEdges; }
    else if (Delivering) { ++Boundary.DeliveryEdges; }
    else { ++Boundary.FallenEdges; }
    if (Count > Boundary.MaxEdgePixels)
    {
        Boundary.MaxEdgePixels = Count;
        Boundary.WorstTime = Time;
        Boundary.WorstPixels = Pixels;
    }
}

void FReceptionDrawingTrace::Save(const FString& Prefix) const
{
    static_assert(sizeof(FRequest) == 136);
    const auto Data = MakeArrayView(reinterpret_cast<const uint8*>(Requests.GetData()), Requests.Num() * int32(sizeof(FRequest)));
    if (!FFileHelper::SaveArrayToFile(Data, *(Prefix + TEXT("-drawing-inputs.bin"))))
    {
        UE_LOG(LogTemp, Error, TEXT("Cannot save the scheduled drawing inputs"));
    }
    FString Edges = TEXT("seat,distinct_uploads,touching_border,maximum_edge_pixels,worst_seconds,live_edges,fallen_edges,delivery_edges\n");
    for (int Seat = 0; Seat < UE_ARRAY_COUNT(Boundaries); ++Seat)
    {
        const auto& B = Boundaries[Seat];
        if (!B.Uploads) { continue; }
        Edges += FString::Printf(TEXT("%d,%d,%d,%d,%.9f,%d,%d,%d\n"), Seat, B.Uploads, B.Touching, B.MaxEdgePixels,
            B.WorstTime, B.LiveEdges, B.FallenEdges, B.DeliveryEdges);
        if (!B.WorstPixels.IsEmpty() && !FFileHelper::SaveArrayToFile(B.WorstPixels, *(Prefix + FString::Printf(TEXT("-edge-%d.rgba"), Seat))))
        {
            UE_LOG(LogTemp, Error, TEXT("Cannot save the border sample for seat %d"), Seat);
        }
    }
    if (!FFileHelper::SaveStringToFile(Edges, *(Prefix + TEXT("-drawing-edges.csv")), FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM))
    {
        UE_LOG(LogTemp, Error, TEXT("Cannot save the drawing border counts"));
    }
    FString Table = TEXT("image,request,seat,painted_seconds,executed_index\n");
    for (int I = 0; I < Exposures.Num(); ++I)
    {
        const auto& Exposure = Exposures[I];
        const FString Name = FString::Printf(TEXT("-reception-%d.rgba"), I);
        if (!FFileHelper::SaveArrayToFile(Exposure.Pixels, *(Prefix + Name)))
        {
            UE_LOG(LogTemp, Error, TEXT("Cannot save the uploaded reception texture %s"), *Name);
        }
        Table += FString::Printf(TEXT("%d,%d,%d,%.9f,%d\n"), I, Exposure.RequestIndex, Exposure.Seat, Exposure.Time, Exposure.PaintedInput);
    }
    if (!FFileHelper::SaveStringToFile(Table, *(Prefix + TEXT("-receptions.csv")), FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM))
    {
        UE_LOG(LogTemp, Error, TEXT("Cannot save the reception exposure times"));
    }
}
#endif
