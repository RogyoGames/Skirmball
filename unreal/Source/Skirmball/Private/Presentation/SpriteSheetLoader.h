#pragma once
#include "CoreMinimal.h"

class UTexture2D;

namespace Skirmball
{
// Keep the original file order: animation clips index these arrays directly.
void LoadSpriteSheets(TConstArrayView<FString> Filenames, TArray<TObjectPtr<UTexture2D>>& Sheets);
}
