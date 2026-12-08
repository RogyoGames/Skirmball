// The scoreboard uses the same metres, circuit mask and 116 cue vectors as the authored stadium show.
struct FStadiumLook
{
    float3 Linear(float3 C) { return C*(C*(C*.305306011+.682171111)+.012522878); }
    float4 Cue(Texture2D Stage,int I) { return Stage.Load(int3(I,0,0)); }
    float Wave(float Radius,float D,float Width,float Gap,float Count)
    {
        float Behind=Radius-D;
        float Echo=clamp(round(Behind/max(.001,Gap)),0,Count-1);
        return saturate(1-abs(Behind-Echo*Gap)/max(.01,Width));
    }
    float Neon(Texture2D Stage,int Track,float Station)
    {
        float X=frac(Station)*64;
        int A=(int)X, B=(A+1)%64, Base=84+Track*16;
        return lerp(Cue(Stage,Base+A/4)[A%4],Cue(Stage,Base+B/4)[B%4],frac(X));
    }
    float4 Incident(Texture2D Stage,float2 P,float Court,int Circuit)
    {
        float Gain=0;
        float3 Spill=0;
        [unroll] for (int I=0; I<2; ++I)
        {
            float4 Head=Cue(Stage,14+I*2), Color=Cue(Stage,15+I*2);
            float2 Delta=(P-Head.xy)/max(Head.zw,.01);
            float Beam=saturate(1-dot(Delta,Delta));
            float2 Rig=I==0?float2(-43,-4):float2(43,4);
            float2 Axis=Head.xy-Rig;
            float Progress=dot(P-Rig,Axis)/max(.01,dot(Axis,Axis));
            float Haze=0;
            if (Progress>0 && Progress<1)
            {
                float Spread=distance(P,Rig+Axis*Progress)/max(.08,Head.w*Progress);
                Haze=.09*saturate(1-Spread*Spread)*sin(Progress*3.14159);
            }
            Spill+=Linear(Color.rgb)*Color.w*(Beam*Beam*.48+Haze);
        }
        int Count=clamp((int)Cue(Stage,18).z,0,16);
        [loop] for (int J=0; J<Count; ++J)
        {
            int Index=20+4*J;
            float4 Track=Cue(Stage,Index), Color=Cue(Stage,Index+1), Style=Cue(Stage,Index+2), Motion=Cue(Stage,Index+3);
            int Kind=(int)Track.x;
            float D=distance(Track.yz,P), Behind=Track.w-D;
            if (Kind==0 && (((int)Motion.z)&(1<<Circuit)))
            {
                float Pulse=Motion.y>0 ? .25+.75*pow(.5+.5*cos(Motion.x*6.283185/Motion.y),2) : Wave(Track.w,D,Style.x,Style.y,Style.z);
                Gain+=Color.w*Pulse;
            }
            if (Kind==1) Spill+=Court*Linear(Color.rgb)*Color.w*.44*smoothstep(-1,2,Behind);
            if (Kind==2) Spill+=(1-Court)*Linear(Color.rgb)*Color.w*.62*smoothstep(-1,3,Behind);
            if (Kind==3) Spill+=Linear(Color.rgb)*Color.w*.65*Wave(Track.w,D,Style.x,Style.y,Style.z)*lerp(1,Court,Motion.w);
        }
        return float4(Spill,Gain);
    }
    float4 Paint(float2 UV, Texture2D Art, SamplerState ArtSampler, Texture2D Stage, Texture2D Field,
        SamplerState FieldSampler, float4 Rect, float4 CueData, float3 TeamColor, float Mode, float2 ScreenPixels)
    {
        float4 Pixel=Texture2DSample(Art,ArtSampler,UV);
        float2 P=Rect.xy+(Mode==5 ? ScreenPixels : UV)*Rect.zw;
        if (Mode==2)
        {
            float Phase=CueData.x*54-distance(P,float2(CueData.y*32,0));
            float W=exp(-abs(Phase)*.24)+.5*exp(-abs(Phase-13)*.32);
            return float4(lerp(TeamColor,1,saturate(W*.8)),Pixel.a*saturate(Phase+2)*saturate((2.1-CueData.x)*3)*(.64+.36*W));
        }
        if (Mode>=3 && Mode<5)
        {
            float4 Lamp=Cue(Stage,15+2*(int)(Mode-3));
            return float4(lerp(Pixel.rgb,Linear(Lamp.rgb)*(.13+.9*Lamp.w),smoothstep(.55,.93,Pixel.r)),Pixel.a);
        }
        float4 Mask=Texture2DSampleLevel(Field,FieldSampler,(P+float2(50.6666667,41.6666667))/float2(101.3333333,83.3333333),0);
        int Circuit=min(13,(int)round(Mask.r*255));
        float4 Light=Incident(Stage,P,Mask.b,Circuit);
        float4 House=Cue(Stage,0);
        if (Mode==1)
        {
            return float4(Pixel.rgb*(lerp(float3(1,1,1),Linear(House.rgb)*(.75+.25*House.a),.24)+.38*Light.rgb),Pixel.a);
        }
        float4 Ambient=lerp(Cue(Stage,1),House,Mode==5 ? 0 : Mask.b);
        float3 Lit=Pixel.rgb*(.27+Ambient.w*.97)*lerp(float3(1,1,1),Linear(Ambient.rgb),.40);
        float4 Face=Cue(Stage,Circuit);
        float Gain=Face.w;
        if (Circuit==2) Gain*=Neon(Stage,0,Mask.a);
        if (Circuit==7) Gain*=Neon(Stage,1,atan2(P.y,P.x)/6.283185);
        Lit+=Pixel.rgb*Light.rgb+Light.rgb*.026;
        if (Mode!=5) Lit+=Linear(Face.rgb)*Mask.g*(Gain+Light.a)*(.1+.60*Cue(Stage,18).y);
        return float4(Lit,Pixel.a);
    }
};
FStadiumLook Look;
float4 Lit = Look.Paint(UV,Art,ArtSampler,Stage,Field,FieldSampler,Rect,CueData,TeamColor,Mode,Parameters.SvPosition.xy);
// Canvas draws this material after scene output conversion. Encode linear illumination for the SDR viewport.
float3 Radiance = max(0, Lit.rgb);
float3 Encoded = lerp(12.92 * Radiance, 1.055 * pow(Radiance, 1.0 / 2.4) - 0.055, step(0.0031308, Radiance));
return float4(Encoded, Lit.a);
