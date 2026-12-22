using UnrealBuildTool;
public class NVDriveEditorTarget : TargetRules
{
    public NVDriveEditorTarget(TargetInfo Target): base(Target)
    {
        Type = TargetType.Editor;
        DefaultBuildSettings = BuildSettingsVersion.V5;
        IncludeOrderVersion = EngineIncludeOrderVersion.Unreal5_6;
        ExtraModuleNames.Add("NVDrive");
    }
}
