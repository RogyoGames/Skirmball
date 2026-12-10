#pragma once
#include "CoreMinimal.h"

#if UE_SERVER && !UE_BUILD_SHIPPING
class FRefereeTiming
{
public:
    void Record(uint32 Before, uint32 After, double StartedAt);
    void RecordPacket(double StartedAt, int SamplesInPacket);
    void RecordCommands(double Seconds) { CommandSeconds += Seconds; }
    static double ThreadCpuSeconds();
    void RecordSimulation(double Wall, double Cpu) { SimulationSeconds += Wall; SimulationCpu += Cpu; }
    void RecordRig(double Wall, double Cpu, bool bSocket);
    void RecordSnapshot(double Seconds) { SnapshotSeconds += Seconds; }
private:
    static constexpr int Samples = 300;
    double Intervals[Samples] {};
    double RuleMaximum = 0;
    double ProcessingTotal = 0;
    double PacketSeconds = 0, CommandSeconds = 0, SimulationSeconds = 0, SnapshotSeconds = 0;
    double SimulationCpu = 0, RigWall = 0, RigCpu = 0, SocketCpu = 0;
    uint32 PoseSteps = 0, SocketRequests = 0;
    uint32 Packets = 0, WireSamples = 0;
    double Previous = 0;
    double PreviousThreadCpu = 0.;
    double PreviousSampleClock = 0.;
    struct FThreadUsage
    {
        double UserMs = 0., SystemMs = 0.;
        int64 VoluntarySwitches = 0, InvoluntarySwitches = 0, MinorFaults = 0, MajorFaults = 0;
    };
    static FThreadUsage ThreadUsage();
    FThreadUsage LastUsage;
    double First = 0;
    int Count = 0;
    uint32 InitialTick = 0;
    int Catchups = 0;
    int OverTwenty = 0;
};

class FRefereeWorkScope final
{
public:
    FRefereeWorkScope(FRefereeTiming* InTiming, bool bInSocket)
        : Timing(InTiming), bSocket(bInSocket)
    {
        if (Timing)
        {
            Start = FPlatformTime::Seconds();
            Cpu = FRefereeTiming::ThreadCpuSeconds();
        }
    }
    ~FRefereeWorkScope()
    {
        if (Timing) { Timing->RecordRig(FPlatformTime::Seconds() - Start, FRefereeTiming::ThreadCpuSeconds() - Cpu, bSocket); }
    }
private:
    FRefereeTiming* Timing;
    bool bSocket;
    double Start = 0, Cpu = 0;
};
#endif
