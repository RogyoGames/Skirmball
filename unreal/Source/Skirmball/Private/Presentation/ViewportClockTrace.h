#pragma once

#if PLATFORM_WINDOWS && !UE_SERVER && !UE_BUILD_SHIPPING
#include "CoreMinimal.h"

class FSlateRenderer;
class SWindow;

// Development measurement of the engine loop, the visible histogram and the native render handoff.
class FViewportClockTrace
{
public:
    ~FViewportClockTrace();
    void Start(const TSharedRef<SWindow>& Window, double Seconds);
    void Finish(const FString& Path);
    static void SampleHistogram(double SlateTime, double FrameTime);

private:
    struct FBuffer;
    void Unbind();
    TSharedPtr<FBuffer, ESPMode::ThreadSafe> Buffer;
    FSlateRenderer* Renderer = nullptr;
    FDelegateHandle BeginFrame, BeforePresent, HistogramTick;
};
#endif
