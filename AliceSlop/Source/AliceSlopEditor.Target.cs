using UnrealBuildTool;
public class AliceSlopEditorTarget : TargetRules
{
    public AliceSlopEditorTarget(TargetInfo Target) : base(Target)
    {
        Type = TargetType.Editor;
        DefaultBuildSettings = BuildSettingsVersion.Latest;
        IncludeOrderVersion = EngineIncludeOrderVersion.Latest;
        ExtraModuleNames.Add("AliceSlop");
    }
}
