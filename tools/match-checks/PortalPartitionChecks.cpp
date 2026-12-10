#include "PortalPartition.h"
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <fstream>

using Skirmball::FPortalPartition;

int main(int Argc, char** Argv)
{
    FPortalPartition Layout;
    for (int I = 0; I < 240; ++I) { Layout.Update(true, true, true, 2.f, {-1, -1}, 1.f / 120); }
    if (std::abs(Layout.Field().Area - 1.28f) > .0001f || std::abs(Layout.Room(0).Area - .36f) > .0001f ||
        std::abs(Layout.Room(1).Area - .36f) > .0001f || Layout.Room(0).Centroid.X >= Layout.Field().Centroid.X ||
        Layout.Room(1).Centroid.X <= Layout.Field().Centroid.X) { return 1; }
    if (Argc == 1) { return 0; }
    std::ifstream Trace(Argv[1]);
    int Frame, Field, Home, Away, Samples = 0;
    float Aspect, Sign, Dt, MaxArea = 0.f, MaxCentroid = 0.f;
    while (Trace >> Frame >> Aspect >> Sign >> Dt >> Field >> Home >> Away)
    {
        if (!Frame) { Layout = {}; }
        Layout.Update(Field != 0, Home != 0, Away != 0, Aspect, {Sign, Sign}, Dt);
        for (int I = 0; I < 3; ++I)
        {
            float Area, X, Y;
            if (!(Trace >> Area >> X >> Y)) { return 2; }
            const auto& Cell = I ? Layout.Room(I - 1) : Layout.Field();
            MaxArea = std::max(MaxArea, std::abs(Area - Cell.Area) / Aspect);
            if (Area > 0.f && Cell.Count)
            {
                MaxCentroid = std::max(MaxCentroid, std::max(std::abs(X - Cell.Centroid.X), std::abs(Y - Cell.Centroid.Y)));
            }
        }
        ++Samples;
    }
    std::printf("{\"frames\":%d,\"maximumFractionalAreaDifference\":%.9g,\"maximumCentreDifferenceInViewHeights\":%.9g}\n",
                Samples, MaxArea, MaxCentroid);
    return Trace.eof() && Samples > 0 && MaxArea < .0003f && MaxCentroid < .001f ? 0 : 1;
}
