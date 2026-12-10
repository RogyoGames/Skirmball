#if SEEDED_SPORT_MATCH
using System.Numerics;
using System.Runtime.InteropServices;
using BigCrimeToon.Runtime.Gameplay.Skirmball;

internal sealed class DrawnChallengerReference : IDisposable
{
    // Mono maps this name to the drawing DLL sitting beside the approved player.
    private const string Library = "SkirmballApprovedDrawing";
    [DllImport(Library, CallingConvention = CallingConvention.Cdecl)]
    private static extern IntPtr IlsCreate(byte[] program, int side, float density);
    [DllImport(Library, CallingConvention = CallingConvention.Cdecl)]
    private static extern void IlsSubmit(IntPtr actor, float[] channels, int wait, IntPtr gait, float fraction);
    [DllImport(Library, CallingConvention = CallingConvention.Cdecl)]
    private static extern IntPtr IlsTake(IntPtr actor, [Out] float[] sockets);
    [DllImport(Library, CallingConvention = CallingConvention.Cdecl)]
    private static extern void IlsDestroy(IntPtr actor);

    private readonly IntPtr[] actors;
    private readonly float[] sockets = new float[9];

    public DrawnChallengerReference(string path, int seats)
    {
        actors = new IntPtr[seats];
        var program = File.ReadAllBytes(path);
        Array.Resize(ref program, program.Length + 1);
        try
        {
            for (int seat = 0; seat < seats; ++seat)
            {
                actors[seat] = IlsCreate(program, 173, 52);
                if (actors[seat] == IntPtr.Zero) throw new InvalidOperationException("Cannot create approved drawing");
            }
        }
        catch { Dispose(); throw; }
    }

    public void Complete(SportChallenger player, float[] channels)
    {
        var actor = actors[player.Id];
        IlsSubmit(actor, channels, 1, IntPtr.Zero, 1);
        if (IlsTake(actor, sockets) == IntPtr.Zero || sockets[7] != channels[0])
            throw new InvalidOperationException("Stale draw at " + channels[0]);
        player.SetCarryAnchor(new Vector2(sockets[0], sockets[1]), sockets[7]);
        player.SetDrawnBarrel((int)sockets[8], sockets[7], new Vector2(sockets[2], sockets[3]), new Vector2(sockets[4], sockets[5]));
    }

    public void Dispose()
    {
        for (int seat = 0; seat < actors.Length; ++seat)
        {
            if (actors[seat] != IntPtr.Zero) IlsDestroy(actors[seat]);
            actors[seat] = IntPtr.Zero;
        }
    }
}
#endif
