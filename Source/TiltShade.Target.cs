using UnrealBuildTool;

public class TiltShadeTarget : TargetRules
{
    public TiltShadeTarget(TargetInfo target) : base(target)
    {
        Type = TargetType.Game;
        DefaultBuildSettings = BuildSettingsVersion.Latest;
        IncludeOrderVersion = EngineIncludeOrderVersion.Latest;
        ExtraModuleNames.Add("TiltShade");
    }
}

