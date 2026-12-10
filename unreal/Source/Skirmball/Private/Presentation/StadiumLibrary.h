#pragma once

#include "CoreMinimal.h"

// Each presentation owner holds a counted reference until its native instances have been destroyed.
class FStadiumLibrary final
{
public:
    FStadiumLibrary() = default;
    ~FStadiumLibrary();
    FStadiumLibrary(const FStadiumLibrary&) = delete;
    FStadiumLibrary& operator=(const FStadiumLibrary&) = delete;
    bool Load(const TCHAR* Filename);
    void* Export(const TCHAR* Name) const;
private:
    void* Handle = nullptr;
};
