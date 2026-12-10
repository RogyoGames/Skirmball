#include "MatchFonts.h"
#include "Engine/Font.h"
#if !UE_SERVER
#include "CanvasItem.h"
#include "CanvasTypes.h"
#include "Engine/Canvas.h"
#include "Fonts/CompositeFont.h"
#include "Fonts/FontMeasure.h"
#include "Framework/Application/SlateApplication.h"
#include "Rendering/SlateRenderer.h"
#include "Misc/Paths.h"
#include "Misc/CommandLine.h"
#endif

bool UMatchFonts::ShouldCreateSubsystem(UObject* Outer) const
{
    return !IsRunningDedicatedServer() && Super::ShouldCreateSubsystem(Outer);
}

void UMatchFonts::Initialize(FSubsystemCollectionBase& Collection)
{
    Super::Initialize(Collection);
#if !UE_SERVER
    const TCHAR* Files[] = {TEXT("Barlow-SemiBold.ttf"), TEXT("BarlowCondensed-Bold.ttf"), TEXT("BarlowCondensed-ExtraBoldItalic.ttf")};
    const FString Root = FPaths::ProjectContentDir() / TEXT("StadiumMedia/Fonts");
    EFontHinting Hinting = EFontHinting::Default;
#if !UE_BUILD_SHIPPING
    FString Comparison;
    FParse::Value(FCommandLine::Get(), TEXT("SkirmballFontHint="), Comparison);
    if (Comparison == TEXT("light")) { Hinting = EFontHinting::AutoLight; }
    else if (Comparison == TEXT("auto")) { Hinting = EFontHinting::Auto; }
    else if (Comparison == TEXT("none")) { Hinting = EFontHinting::None; }
#endif
    for (int I = 0; I < UE_ARRAY_COUNT(Files); ++I)
    {
        UFont* Face = NewObject<UFont>(this);
        Face->FontCacheType = EFontCacheType::Runtime;
        Face->GetMutableInternalCompositeFont().DefaultTypeface.Fonts.Emplace(NAME_None, Root / Files[I],
            Hinting, EFontLoadingPolicy::LazyLoad);
        Faces[I] = Face;
    }
    auto& Symbols = Faces[static_cast<int>(EMatchFace::Body)]->GetMutableInternalCompositeFont().SubTypefaces.AddDefaulted_GetRef();
    Symbols.Typeface.Fonts.Emplace(NAME_None, FPaths::EngineContentDir() / TEXT("Slate/Fonts/DroidSansFallback.ttf"),
                                   EFontHinting::Default, EFontLoadingPolicy::LazyLoad);
    Symbols.CharacterRanges.Add(FInt32Range::Inclusive(0x2190, 0x2193));
    Symbols.CharacterRanges.Add(FInt32Range::Inclusive(0x25A1, 0x25A1));
    Symbols.CharacterRanges.Add(FInt32Range::Inclusive(0x25B3, 0x25B3));
#endif
}

#if !UE_SERVER
FSlateFontInfo UMatchFonts::Font(EMatchFace Face, float Pixels) const
{
    // Slate uses typographic points at 96 DPI. The layout and Unity reference specify pixels.
    return FSlateFontInfo(Faces[static_cast<int>(Face)].Get(), Pixels * .75f);
}
#endif

void UMatchFonts::Draw(UCanvas& Canvas, FStringView Text, FVector2D At, FVector2D Size, EMatchFace Face, float Pixels,
                       FLinearColor Color, EMatchTextAlign Align) const
{
#if !UE_SERVER
    if (Size.X <= 0 || Size.Y <= 0 || Text.IsEmpty()) { return; }
    const auto Typeface = Font(Face, Pixels);
    FCanvasTextStringViewItem Item(At + FVector2D(0, Size.Y * .5), Text, Typeface, Color);
    Item.bCentreY = true;
    if (Align == EMatchTextAlign::Centre)
    {
        Item.Position.X += Size.X * .5;
        Item.bCentreX = true;
    }
    else if (Align == EMatchTextAlign::Right)
    {
        const auto Measure = FSlateApplication::Get().GetRenderer()->GetFontMeasureService();
        Item.Position.X += Size.X - Measure->Measure(Text, Typeface).X;
    }
    // Canvas centres by an integer pixel offset. Snap the anchor as well so the atlas is sampled on its texel grid.
    const float Dpi = Canvas.Canvas->GetDPIScale();
    Item.Position.X = FMath::RoundToDouble(Item.Position.X * Dpi) / Dpi;
    Item.Position.Y = FMath::RoundToDouble(Item.Position.Y * Dpi) / Dpi;
    Canvas.DrawItem(Item);
#endif
}
