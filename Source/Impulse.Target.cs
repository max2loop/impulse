using UnrealBuildTool;
public class ImpulseTarget : TargetRules
{
    public ImpulseTarget(TargetInfo Target) : base(Target)
    {
        Type = TargetType.Game;
        DefaultBuildSettings = BuildSettingsVersion.V8;
        IncludeOrderVersion = EngineIncludeOrderVersion.Unreal5_9;
        CppStandard = CppStandardVersion.Cpp20;
        ExtraModuleNames.Add("Impulse");
    }
}
