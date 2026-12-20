using UnrealBuildTool;

public class TiltShadeEditorTarget : TargetRules
{
    public TiltShadeEditorTarget(TargetInfo target) : base(target)
    {
        Type = TargetType.Editor;
        DefaultBuildSettings = BuildSettingsVersion.V5;
        ExtraModuleNames.Add("TiltShade");
    }
}
