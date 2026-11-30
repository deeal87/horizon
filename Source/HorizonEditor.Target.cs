using UnrealBuildTool;

public class HorizonEditorTarget : TargetRules
{
	public HorizonEditorTarget(TargetInfo Target) : base(Target)
	{
		Type = TargetType.Editor;
		DefaultBuildSettings = BuildSettingsVersion.Latest;
		IncludeOrderVersion = EngineIncludeOrderVersion.Latest;
		ExtraModuleNames.AddRange(new[] { "HorizonPersistence", "Horizon" });
	}
}
