using UnrealBuildTool;

public class TiltShade : ModuleRules
{
    public TiltShade(ReadOnlyTargetRules target) : base(target)
    {
        PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;
        PublicDependencyModuleNames.AddRange(new[] {"Core", "CoreUObject", "Engine", "InputCore", "RenderCore", "RHI", "ApplicationCore"});
    }
}
