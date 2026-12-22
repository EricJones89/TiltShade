using UnrealBuildTool;

public class TiltShadeEditorTarget : TargetRules
{
    public TiltShadeEditorTarget(TargetInfo target) : base(target)
    {
        Type = TargetType.Editor;
        DefaultBuildSettings = BuildSettingsVersion.V8;
        IncludeOrderVersion = EngineIncludeOrderVersion.Unreal5_9;
        ExtraModuleNames.Add("TiltShade");
    }
}

