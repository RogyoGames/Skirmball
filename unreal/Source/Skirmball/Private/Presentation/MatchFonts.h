#pragma once

#include "Subsystems/GameInstanceSubsystem.h"
#include "MatchFonts.generated.h"

class UCanvas;
class UFont;
struct FSlateFontInfo;

enum class EMatchFace : uint8 { Body, Condensed, Display };
enum class EMatchTextAlign : uint8 { Left, Centre, Right };

UCLASS()
class UMatchFonts final : public UGameInstanceSubsystem
{
    GENERATED_BODY()
public:
    bool ShouldCreateSubsystem(UObject* Outer) const override;
    void Initialize(FSubsystemCollectionBase& Collection) override;
#if !UE_SERVER
    FSlateFontInfo Font(EMatchFace Face, float Pixels) const;
#endif
    void Draw(UCanvas& Canvas, FStringView Text, FVector2D At, FVector2D Size, EMatchFace Face, float Pixels,
              FLinearColor Color, EMatchTextAlign Align = EMatchTextAlign::Left) const;
private:
    UPROPERTY(Transient) TObjectPtr<UFont> Faces[3];
};
