#include "RefereeTiming.h"

#if UE_SERVER && !UE_BUILD_SHIPPING
#include <algorithm>
#if PLATFORM_LINUX
#include <time.h>
#include <sys/resource.h>
#endif

namespace
{
double SampleClock()
{
#if PLATFORM_LINUX
    timespec Sample{};
    if (clock_gettime(CLOCK_MONOTONIC, &Sample) == 0) { return Sample.tv_sec + Sample.tv_nsec * 1e-9; }
#endif
    return 0.;
}
}

double FRefereeTiming::ThreadCpuSeconds()
{
#if PLATFORM_LINUX
    timespec Sample{};
    if (clock_gettime(CLOCK_THREAD_CPUTIME_ID, &Sample) == 0) { return Sample.tv_sec + Sample.tv_nsec * 1e-9; }
#endif
    return 0.;
}

FRefereeTiming::FThreadUsage FRefereeTiming::ThreadUsage()
{
#if PLATFORM_LINUX
    rusage Usage{};
    if (getrusage(RUSAGE_THREAD, &Usage) == 0)
    {
        const auto Milliseconds = [](const timeval& T) { return T.tv_sec * 1000. + T.tv_usec * .001; };
        return {Milliseconds(Usage.ru_utime), Milliseconds(Usage.ru_stime), Usage.ru_nvcsw, Usage.ru_nivcsw,
            Usage.ru_minflt, Usage.ru_majflt};
    }
#endif
    return {};
}

void FRefereeTiming::RecordRig(double Wall, double Cpu, bool bSocket)
{
    RigWall += Wall;
    RigCpu += Cpu;
    if (bSocket) { ++SocketRequests; SocketCpu += Cpu; }
    else { ++PoseSteps; }
}

void FRefereeTiming::RecordPacket(double StartedAt, int SamplesInPacket)
{
    PacketSeconds += FPlatformTime::Seconds() - StartedAt;
    ++Packets;
    WireSamples += SamplesInPacket;
}

void FRefereeTiming::Record(uint32 Before, uint32 After, double StartedAt)
{
    if (Previous == 0)
    {
        First = Previous = StartedAt;
        PreviousThreadCpu = ThreadCpuSeconds();
        LastUsage = ThreadUsage();
        PreviousSampleClock = SampleClock();
        InitialTick = After;
        return;
    }
    const double Interval = (StartedAt-Previous)*1000.;
    Intervals[Count++] = Interval;
    Previous = StartedAt;
    const double ProcessingMs = (FPlatformTime::Seconds() - StartedAt) * 1000.;
    ProcessingTotal += ProcessingMs;
    RuleMaximum = FMath::Max(RuleMaximum, ProcessingMs);
    const double ThreadCpu = ThreadCpuSeconds();
    const auto Usage = ThreadUsage();
    const double Now = SampleClock();
    if (Interval > 40. || ProcessingMs > 40.)
    {
        UE_LOG(LogTemp, Display, TEXT("Skirmball referee stall from=%u to=%u loop_ms=%.3f work_ms=%.3f thread_cpu_ms=%.3f user_ms=%.3f system_ms=%.3f voluntary=%lld involuntary=%lld minor_faults=%lld major_faults=%lld cpu_begin_mono=%.9f cpu_end_mono=%.9f"),
            Before, After, Interval, ProcessingMs, 1000. * (ThreadCpu - PreviousThreadCpu),
            Usage.UserMs - LastUsage.UserMs, Usage.SystemMs - LastUsage.SystemMs,
            (long long)(Usage.VoluntarySwitches - LastUsage.VoluntarySwitches), (long long)(Usage.InvoluntarySwitches - LastUsage.InvoluntarySwitches),
            (long long)(Usage.MinorFaults - LastUsage.MinorFaults), (long long)(Usage.MajorFaults - LastUsage.MajorFaults),
            PreviousSampleClock, Now);
    }
    LastUsage = Usage;
    PreviousSampleClock = Now;
    PreviousThreadCpu = ThreadCpu;
    Catchups += After-Before > 1;
    OverTwenty += Interval > 20.;
    if (Count != Samples) { return; }
    std::sort(Intervals,Intervals+Samples);
    UE_LOG(LogTemp,Display,TEXT("Skirmball referee timing tick=%u rate=%.3f frame_p50_ms=%.3f frame_p99_ms=%.3f frame_max_ms=%.3f over20=%d catchups=%d rules_max_ms=%.3f processing_per_tick_ms=%.4f"),
        After,(After-InitialTick)/(StartedAt-First),Intervals[Samples/2],Intervals[Samples*99/100],
        Intervals[Samples-1],OverTwenty,Catchups,RuleMaximum,ProcessingTotal / FMath::Max(1u, After - InitialTick));
    const double MsPerTick = 1000. / FMath::Max(1u, After - InitialTick);
    UE_LOG(LogTemp, Display, TEXT("Skirmball referee work tick=%u packets=%u wire_samples=%u queue_ms=%.5f consume_ms=%.5f simulation_ms=%.5f snapshot_ms=%.5f"),
        After, Packets, WireSamples, PacketSeconds * MsPerTick, CommandSeconds * MsPerTick,
        SimulationSeconds * MsPerTick, SnapshotSeconds * MsPerTick);
    UE_LOG(LogTemp, Display, TEXT("Skirmball referee projection tick=%u simulation_cpu_ms=%.5f rig_wall_ms=%.5f rig_cpu_ms=%.5f socket_cpu_ms=%.5f pose_steps=%u socket_requests=%u"),
        After, SimulationCpu * MsPerTick, RigWall * MsPerTick, RigCpu * MsPerTick, SocketCpu * MsPerTick, PoseSteps, SocketRequests);
    SimulationCpu = RigWall = RigCpu = SocketCpu = 0.;
    PoseSteps = SocketRequests = 0;
    PacketSeconds = CommandSeconds = SimulationSeconds = SnapshotSeconds = 0.;
    Packets = WireSamples = 0;
    First = StartedAt;
    InitialTick = After;
    Count = Catchups = OverTwenty = 0;
    RuleMaximum = ProcessingTotal = 0;
}
#endif
