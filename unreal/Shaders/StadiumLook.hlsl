// The material builder prepends Private/StadiumLighting.ush.
FStadiumLook Look;
float4 Lit;
if (Mode == 10)
{
    FSportSurface Surface;
    Lit = Surface.Sample(UV, Rect, Art, ArtSampler, Stage, Field, FieldSampler, Boundary, BoundarySampler,
        Circuits, CircuitsSampler, Fixtures, FixturesSampler);
}
else if (Mode == 9)
{
    // Four round-ended arcs. CueData contains the radius, stroke and enclosing width in metres.
    float2 quadrant = abs((UV - .5) * CueData.z);
    quadrant = float2(max(quadrant.x, quadrant.y), min(quadrant.x, quadrant.y));
    const float2 tip = float2(.92300, .38481);
    float distanceToArc = quadrant.y * tip.x > quadrant.x * tip.y
        ? length(quadrant - CueData.x * tip) : abs(length(quadrant) - CueData.x);
    float feather = max(fwidth(distanceToArc), .001) * .5;
    float rim = 1 - smoothstep(CueData.y * .77 - feather, CueData.y * .77 + feather, distanceToArc);
    float fill = 1 - smoothstep(CueData.y * .50 - feather, CueData.y * .50 + feather, distanceToArc);
    Lit = float4(lerp(float3(.133, .267, .282), TeamColor, fill), rim);
}
else if (Mode == 8)
{
    float2 fieldUV = Rect.xy + Parameters.SvPosition.xy * Rect.zw;
    float coverage = Texture2DSample(Boundary, BoundarySampler, fieldUV).a;
    // Unreal packs Canvas material triangle vertices as sRGB bytes. Textures arrive in linear space.
    Lit = Texture2DSample(Art, ArtSampler, UV) * float4(Look.Linear(InkRGB), InkAlpha * coverage);
}
else
{
    Lit = Look.Paint(UV,Art,ArtSampler,Stage,Field,FieldSampler,Boundary,BoundarySampler,Rect,CueData,TeamColor,Mode,CentreRadius,Parameters.SvPosition.xy);
}
// Canvas draws this material after scene output conversion. Encode linear illumination for the SDR viewport.
float3 Radiance = max(0, Lit.rgb);
float3 Encoded = lerp(12.92 * Radiance, 1.055 * pow(Radiance, 1.0 / 2.4) - 0.055, step(0.0031308, Radiance));
return float4(Encoded, Lit.a);
