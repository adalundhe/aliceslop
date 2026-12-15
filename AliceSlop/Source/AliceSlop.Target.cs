using UnrealBuildTool;
public class AliceSlopTarget : TargetRules
{
    public AliceSlopTarget(TargetInfo Target) : base(Target)
    {
        Type = TargetType.Game;
        DefaultBuildSettings = BuildSettingsVersion.Latest;
        IncludeOrderVersion = EngineIncludeOrderVersion.Latest;
        ExtraModuleNames.Add("AliceSlop");
    }
}
