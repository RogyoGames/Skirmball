#pragma once

// Timing of a single received pose, shared by the drawing DLL and the Development client.
struct FChallengerRasterSample
{
    float PoseSeconds = 0.f;
    float QueueMs = 0.f;
    float DrawMs = 0.f;
    float CopyMs = 0.f;
    float PublishMs = 0.f;
    float ThreadCpuMs = 0.f;
    unsigned long long ThreadCycles = 0;

    float WallMs() const { return QueueMs + DrawMs + CopyMs + PublishMs; }
};
