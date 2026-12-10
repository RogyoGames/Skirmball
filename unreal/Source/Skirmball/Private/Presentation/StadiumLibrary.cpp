#include "StadiumLibrary.h"
#include "HAL/PlatformProcess.h"
#include "Misc/Paths.h"
#if PLATFORM_WINDOWS && !UE_SERVER
#include "Windows/WindowsHWrapper.h"
#endif

FStadiumLibrary::~FStadiumLibrary()
{
    if (Handle) { FPlatformProcess::FreeDllHandle(Handle); }
}

bool FStadiumLibrary::Load(const TCHAR* Filename)
{
#if PLATFORM_WINDOWS && !UE_SERVER
    if (Handle) { return true; }
    const FString Packaged = FPaths::Combine(FPlatformProcess::BaseDir(), TEXT("SkirmballDrawing"), Filename);
    const FString Editor = FPaths::Combine(FPaths::ProjectDir(), TEXT("ThirdParty/ChallengerDrawing/Win64"), Filename);
    const FString Path = FPaths::ConvertRelativePathToFull(FPaths::FileExists(Packaged) ? Packaged : Editor);
    // UE 5.8 returns a borrowed GetModuleHandle for already-loaded DLLs on Windows.
    // LoadLibraryEx takes a reference for this owner even when another viewport loaded it first.
    Handle = ::LoadLibraryExW(*Path, nullptr, LOAD_LIBRARY_SEARCH_DLL_LOAD_DIR | LOAD_LIBRARY_SEARCH_DEFAULT_DIRS);
    if (!Handle) { UE_LOG(LogTemp, Error, TEXT("Cannot load stadium library %s (Windows error %u)"), *Path, ::GetLastError()); }
#endif
    return Handle != nullptr;
}

void* FStadiumLibrary::Export(const TCHAR* Name) const
{
    return Handle ? FPlatformProcess::GetDllExport(Handle, Name) : nullptr;
}
