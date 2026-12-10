#pragma once

// The Ubuntu geometry library uses the system C++ runtime. Exchange only fixed-layout C data with Unreal.
struct FGeometryProgramApi
{
    void* (*Create)(const char* Source, int Length);
    void (*Destroy)(void* Program);
    bool (*BeginRound)(void* Program, int Seats);
    float* (*Channels)(void* Program, int Seat);
    bool (*Advance)(void* Program, int Seat);
    bool (*Resolve)(void* Program, int Seat);
};

using FGetGeometryProgramApi = const FGeometryProgramApi* (*)();
