using UnrealBuildTool;

public class HorizonTarget : TargetRules
{
	public HorizonTarget(TargetInfo Target) : base(Target)
	{
		Type = TargetType.Game;
		DefaultBuildSettings = BuildSettingsVersion.Latest;
		IncludeOrderVersion = EngineIncludeOrderVersion.Latest;
		ExtraModuleNames.AddRange(new[] { "HorizonPersistence", "Horizon" });
	}
}
