using UnrealBuildTool;
public class DenmarkTarget : TargetRules
{
	public DenmarkTarget(TargetInfo Target) : base(Target) { Type = TargetType.Game; DefaultBuildSettings = BuildSettingsVersion.Latest; IncludeOrderVersion = EngineIncludeOrderVersion.Latest; ExtraModuleNames.Add("Denmark"); }
}
