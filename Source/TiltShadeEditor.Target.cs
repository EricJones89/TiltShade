using UnrealBuildTool;

public class TiltShadeEditorTarget : TargetRules
{
    public TiltShadeEditorTarget(TargetInfo target) : base(target)
    {
        Type = TargetType.Editor;
        DefaultBuildSettings = BuildSettingsVersion.Latest;
        IncludeOrderVersion = EngineIncludeOrderVersion.Latest;
        ExtraModuleNames.Add("TiltShade");
    }
}

