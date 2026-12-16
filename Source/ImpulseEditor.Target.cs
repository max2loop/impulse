using UnrealBuildTool;
public class ImpulseEditorTarget : TargetRules
{
    public ImpulseEditorTarget(TargetInfo Target) : base(Target)
    {
        Type = TargetType.Editor;
        DefaultBuildSettings = BuildSettingsVersion.V8;
        IncludeOrderVersion = EngineIncludeOrderVersion.Unreal5_9;
        CppStandard = CppStandardVersion.Cpp20;
        ExtraModuleNames.Add("Impulse");
    }
}
