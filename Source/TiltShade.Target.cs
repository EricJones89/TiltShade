using UnrealBuildTool;

public class TiltShadeTarget : TargetRules
{
    public TiltShadeTarget(TargetInfo target) : base(target)
    {
        Type = TargetType.Game;
        DefaultBuildSettings = BuildSettingsVersion.V5;
        ExtraModuleNames.Add("TiltShade");
    }
}
