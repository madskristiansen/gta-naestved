using UnrealBuildTool;
public class DenmarkEditorTarget : TargetRules
{
	public DenmarkEditorTarget(TargetInfo Target) : base(Target) { Type = TargetType.Editor; DefaultBuildSettings = BuildSettingsVersion.Latest; IncludeOrderVersion = EngineIncludeOrderVersion.Latest; ExtraModuleNames.Add("Denmark"); }
}
