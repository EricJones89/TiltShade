using UnrealBuildTool;

public class TiltShadeTarget : TargetRules
{
    public TiltShadeTarget(TargetInfo target) : base(target)
    {
        Type = TargetType.Game;
        DefaultBuildSettings = BuildSettingsVersion.V5;
        IncludeOrderVersion = EngineIncludeOrderVersion.Unreal5_6;
        ExtraModuleNames.Add("TiltShade");
    }
}
